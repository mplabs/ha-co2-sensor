# Progress Log

## Status
- ESP-IDF scaffolding is in place with module stubs and a basic main loop.
- No functional implementations yet for provisioning, Wi-Fi, MQTT, NVS config, or sensors.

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
- Measurement loop builds a JSON payload and publishes to MQTT (no implementation yet).

## Gaps / Next Work
- Implement NVS-backed config persistence and factory reset.
- Build provisioning AP + web UI for Wi-Fi/MQTT settings.
- Implement Wi-Fi connection and RSSI retrieval.
- Implement MQTT client with LWT, online/offline, and HA autodiscovery payloads.
- Implement SCD40/41 I2C sensor reads and battery measurement.
- Add retry/backoff and optional deep sleep.
