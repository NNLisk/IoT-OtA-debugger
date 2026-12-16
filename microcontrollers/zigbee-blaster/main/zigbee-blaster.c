#include "esp_ieee802154.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ieee802154_tx";

void app_main(void) {
    // [len incl. FCS, then a broadcast Beacon Request; hardware appends the FCS]
    // uint8_t frame[] = {0x0A, 0x03, 0x08, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0, 0};

    

    uint8_t frame[128] = {0};
    frame[0] = 127;
    frame[1] = 0x03; // Frame Control (Beacon / MAC command style)
    frame[2] = 0x08;
    frame[3] = 0x00; // Sequence number
    frame[4] = 0xFF; // Broadcast PAN / address bytes
    frame[5] = 0xFF;
    frame[6] = 0xFF;
    frame[7] = 0xFF;
    frame[8] = 0x07; // Beacon Request command ID
    memset(&frame[9], 0xAA, 117);

    
    ESP_LOGI(TAG, "Initializing IEEE 802.15.4 radio...");
    esp_err_t err = esp_ieee802154_enable();
    ESP_LOGI(TAG, "esp_ieee802154_enable() -> %s", esp_err_to_name(err));

    uint8_t channel = 22;
    err = esp_ieee802154_set_channel(channel);   // 2405 MHz
    ESP_LOGI(TAG, "esp_ieee802154_set_channel(%u) -> %s", channel, esp_err_to_name(err));

    int8_t txpower = 5;
    err = esp_ieee802154_set_txpower(txpower);
    ESP_LOGI(TAG, "esp_ieee802154_set_txpower(%d dBm) -> %s", txpower, esp_err_to_name(err));

    uint32_t tx_count = 0;

    vTaskDelay(pdMS_TO_TICKS(5000));
    while (1) {
        tx_count++;
        frame[3] = (uint8_t)(tx_count & 0xFF);
        err = esp_ieee802154_transmit(frame, false);
        ESP_LOGI(TAG, "Tx #%lu: esp_ieee802154_transmit() -> %s (len=%u)",
                 (unsigned long)tx_count, esp_err_to_name(err), frame[0]);
        vTaskDelay(pdMS_TO_TICKS(17));
    }
}