# CO2 Sensor (ESP-IDF)

Battery-powered CO2 and humidity sensor firmware targeting the Seeed Studio XIAO ESP32C6 with a Sensirion SCD40/41. The device publishes MQTT telemetry and Home Assistant autodiscovery payloads, and provides an AP-based provisioning UI for Wi-Fi and MQTT credentials.

## Features (Current)
- Wi-Fi STA connection with retry and RSSI reporting.
- MQTT client with LWT online/offline status and HA autodiscovery.
- AP + web UI provisioning for Wi-Fi/MQTT configuration.
- SCD4x I2C measurement path for CO2 and humidity.
- NVS-backed configuration storage.
- Optional deep sleep between publish cycles (firmware config).

## Requirements
- ESP-IDF v5.x (recommended).
- USB connection to the ESP32-C6.

## Install and Build
1) Set up ESP-IDF and activate your environment.
2) Configure the target and options:
```sh
idf.py set-target esp32c6
idf.py menuconfig
```
3) Build and flash:
```sh
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

## Configuration
Open `menuconfig` and set the hardware parameters under `CO2 Sensor`:
- I2C port and SDA/SCL pins for the SCD40/41.
- I2C frequency (default 100kHz).
- Battery ADC channel/attenuation and divider ratio if battery reporting is enabled.
- Factory reset GPIO (hold active level at boot to clear config).

Battery settings:
- Divider ratio is `num/den` to map ADC voltage to battery voltage.
- Attenuation uses the enum value from `adc_atten_t` (0 = 0 dB, 1 = 2.5 dB, 2 = 6 dB, 3 = 11 dB).

## Provisioning Flow
- If no valid config exists, the device starts an AP named `CO2-<MAC>`.
- Browse to `http://192.168.4.1/` and enter Wi-Fi/MQTT credentials.
- The device saves config and reboots into operational mode.

## Structure
- `main/app_main.c`: entry point and high-level flow.
- `main/app_config.*`: NVS config load/save and validation.
- `main/app_provisioning.*`: AP + web UI provisioning.
- `main/app_wifi.*`: Wi-Fi connection and RSSI.
- `main/app_mqtt.*`: MQTT connect, LWT, autodiscovery, publish.
- `main/app_sensors.*`: SCD4x read path and battery hooks.
