# Bachelor's thesis | Niko lausto

## Overview

- Title: TBD
- Plan: Creating an improved IoT over the air debugging system, through the use of software defined radios (SDR)
    - SDRs enable the analysis of what actually travels through the air, between the devices. This is helpful for identifying the source of the issue in case of corrupted packets. 
    - Available data without SDRs
        - What the source claims to have sent
        - What the receiver gets

    - With SDR
        - What travels over the air
        - This is helpful because it clearly distinguishes where the issue is between what is being programmatically sent, and received
            - Range of issues exist in between, e.g. sender hardware side, receiver hardware side, noise in the air

- Implementation
    - Homey Hub communicates with ESP32 over the air via BLE
    - (testbed) A debugger laptop with out-of-band (OOB) connections to each device, while the SDR reads the packets from the air between them
    - From this we should obtain
        - TX and RX version of the packet, as well as the over the air signals
        - metadata and timestamps