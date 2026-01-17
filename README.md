# CO2 Sensor (ESP-IDF)

Scaffolded ESP-IDF firmware for the CO2 sensor project.

## Quick Start
- Set target: `idf.py set-target esp32c6`
- Configure: `idf.py menuconfig`
- Build: `idf.py build`
- Flash/Monitor: `idf.py -p /dev/ttyUSB0 flash monitor`
  - Configure I2C pins under `CO2 Sensor` if needed.

## Structure
- `main/app_main.c`: entry point and high-level flow
- `main/app_config.*`: configuration storage stubs
- `main/app_provisioning.*`: provisioning flow stubs
- `main/app_wifi.*`: Wi-Fi connection stubs
- `main/app_mqtt.*`: MQTT client stubs
- `main/app_sensors.*`: sensor read stubs
