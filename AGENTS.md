# Progress Log

## Status
- ESP-IDF scaffolding is in place with module stubs and a basic main loop.
- NVS-backed config persistence is implemented with versioning and validation.
- Wi-Fi STA connect with bounded retries and RSSI lookup is implemented.
- MQTT connect with retries/backoff, LWT online status, and HA autodiscovery publishing is implemented.
- Provisioning mode now starts an AP and serves a basic config web form.
- Basic SCD4x I2C init/start/read path added with CRC checks (battery still stubbed).
- Battery measurement via ADC with divider scaling and voltage->percent conversion is added.
- Optional deep sleep after each publish cycle is wired into main loop.
- Factory reset GPIO support clears saved config on boot.

## Files Added
- `CMakeLists.txt`: top-level ESP-IDF project config.
- `main/CMakeLists.txt`: component registration and sources.
- `main/app_main.c`: entry point, NVS init, config check, placeholder measurement loop.
- `main/app_config.c` + `main/include/app_config.h`: config struct and stubbed NVS functions.
- `main/app_provisioning.c` + `main/include/app_provisioning.h`: provisioning stub.
- `main/app_wifi.c` + `main/include/app_wifi.h`: Wi-Fi stub.
- `main/app_mqtt.c` + `main/include/app_mqtt.h`: MQTT stub.
- `main/app_sensors.c` + `main/include/app_sensors.h`: sensor stub and measurement struct.
- `README.md`: quick start and structure overview.
- `.gitignore`: ESP-IDF build artifacts.

## Behavior Sketch
- `app_main` loads config; if invalid, enters provisioning mode.
- If valid, connects Wi-Fi and MQTT, publishes discovery, and enters a measurement loop.
- Measurement loop builds a JSON payload and publishes to MQTT (sensor read still stubbed).

## Gaps / Next Work
- Validate SCD4x timing/data-ready handling against actual sensor behavior.
- Add retry/backoff and optional deep sleep.
