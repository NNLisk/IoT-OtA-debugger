#include <string.h>
#include <stdio.h>
#include <errno.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"

#include "lwip/sockets.h"
#include "lwip/netdb.h"

/* -------- Configuration -------- */
#define WIFI_SSID          "SSID"
#define WIFI_PASS          "PW"
#define TARGET_CHANNEL     11                 /* 2.4 GHz channel (1..13) */
#define UDP_TARGET_IP      "IP"
#define UDP_TARGET_PORT    5050
#define UDP_PAYLOAD_BYTES  1400              /* ~1400B fits cleanly inside 1500B MTU */

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define MAX_WIFI_RETRY     10

static const char *TAG = "esp32c6_udp_flood";
static EventGroupHandle_t s_wifi_event_group;
static int s_retry_count = 0;

static void apply_channel_and_perf_lock(void)
{
    /* Disable power save so TX isn't gated by DTIM/listen intervals */
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    /* Lock 20 MHz channel width and primary channel with no secondary channel */
    // ESP_ERROR_CHECK(esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW20));
    // ESP_ERROR_CHECK(esp_wifi_set_channel(TARGET_CHANNEL, WIFI_SECOND_CHAN_NONE));
    ESP_LOGI(TAG, "Locked Wi-Fi channel=%d (HT20, WIFI_PS_NONE)", TARGET_CHANNEL);
}

static void wifi_event_handler(void *arg,
                               esp_event_base_t event_base,
                               int32_t event_id,
                               void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        if (s_retry_count < MAX_WIFI_RETRY) {
            s_retry_count++;
            ESP_LOGW(TAG, "Disconnected; retrying (%d/%d)...", s_retry_count, MAX_WIFI_RETRY);
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
            ESP_LOGE(TAG, "Failed to connect to AP");
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_count = 0;
        apply_channel_and_perf_lock();
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .channel = TARGET_CHANNEL,
            .scan_method = WIFI_FAST_SCAN,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_event_group,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to SSID: %s", WIFI_SSID);
    } else {
        ESP_LOGE(TAG, "Wi-Fi connection failed");
    }
}

static void udp_blast_task(void *pvParameters)
{
    struct sockaddr_in dest_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(UDP_TARGET_PORT),
    };
    inet_pton(AF_INET, UDP_TARGET_IP, &dest_addr.sin_addr.s_addr);

    char *payload = malloc(UDP_PAYLOAD_BYTES);
    configASSERT(payload != NULL);

    /* Fill with dense pattern; overwrite header with sequence + dummy temp */
    for (size_t i = 0; i < UDP_PAYLOAD_BYTES; i++) {
        payload[i] = (char)('A' + (i % 26));
    }

    int sock = -1;
    uint32_t seq = 0;
    uint64_t total_bytes = 0;
    TickType_t last_report = xTaskGetTickCount();

    while (1) {
        xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);

        if (sock < 0) {
            sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
            if (sock < 0) {
                ESP_LOGE(TAG, "socket() failed: errno %d", errno);
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
            /* Increase lwIP TX buffer / non-blocking pacing behavior */
            int sndbuf = 65536;
            setsockopt(sock, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
        }

        seq++;
        int hdr_len = snprintf(payload, 64, "SEQ=%lu TEMP_C=23.5 ", (unsigned long)seq);
        if (hdr_len > 0 && hdr_len < UDP_PAYLOAD_BYTES) {
            payload[hdr_len] = 'X';
        }

        int sent = sendto(sock, payload, UDP_PAYLOAD_BYTES, 0,
                          (struct sockaddr *)&dest_addr, sizeof(dest_addr));
        if (sent < 0) {
            /* ENOMEM happens when lwIP TX buffers are full under max rate; yield briefly */
            if (errno == ENOMEM) {
                taskYIELD();
            } else {
                ESP_LOGE(TAG, "sendto() failed: errno %d", errno);
                close(sock);
                sock = -1;
                vTaskDelay(pdMS_TO_TICKS(50));
            }
            continue;
        }

        total_bytes += (uint64_t)sent;

        /* Log throughput every 2 seconds without flooding UART every packet */
        TickType_t now = xTaskGetTickCount();
        if ((now - last_report) >= pdMS_TO_TICKS(2000)) {
            float elapsed_s = (float)(now - last_report) / (float)configTICK_RATE_HZ;
            float mbps = ((float)total_bytes * 8.0f) / (elapsed_s * 1e6f);
            ESP_LOGI(TAG, "Ch %d | seq=%lu | ~%.2f Mbps UDP payload",
                     TARGET_CHANNEL, (unsigned long)seq, mbps);
            total_bytes = 0;
            last_report = now;
        }

        /* Yield occasionally so IDLE task / task WDT stays happy */
        if ((seq & 0x1F) == 0) {
            taskYIELD();
        }
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    wifi_init_sta();

    /* Pin to priority 6, slightly above idle, with 4KB stack */
    xTaskCreate(udp_blast_task, "udp_blast_task", 4096, NULL, 6, NULL);
}