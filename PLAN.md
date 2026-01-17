# Implementation Plan

## Goals
- Build firmware for ESP32-C6 (Seeed XIAO ESP32C6) that meets the FSD requirements for SCD40/41 sensing, MQTT publishing, and Home Assistant autodiscovery.
- Provide a provisioning flow for Wi-Fi and MQTT credentials via AP + web UI.
- Ensure stable, battery-aware operation with clear state transitions and recovery.

## Assumptions
- Firmware stack: ESP-IDF or Arduino-ESP32; final selection can be made during setup.
- MQTT broker and Home Assistant are reachable on the same LAN.
- SCD40/41 is connected via I2C; battery voltage measurement uses an ADC divider.

## Milestones and Tasks

### 1) Project Setup and Dependencies
- Choose firmware framework (ESP-IDF vs Arduino-ESP32) and lock versions.
- Add dependencies:
  - SCD40/41 driver library.
  - MQTT client library.
  - Wi-Fi manager or custom AP + captive portal.
  - JSON serialization library.
- Establish build, flash, and log workflow.

### 2) Data Model and Configuration Storage
- Define a config struct in NVS/Preferences with:
  - Wi-Fi SSID/password.
  - MQTT host/port/user/pass.
  - Device identifiers: node_id/device_id from MAC.
  - Optional: measurement interval, sleep flag.
- Create config validation rules (non-empty SSID, valid port).
- Add factory reset trigger (GPIO button or long-press) to clear config.

### 3) Provisioning Mode (AP + Web UI)
- Boot logic:
  - If no valid config, enter provisioning mode.
- Start AP and web server:
  - Serve config UI for Wi-Fi + MQTT credentials.
  - Validate inputs; persist to NVS.
- After successful save, reboot or transition to operational mode.
- Ensure provisioning services are disabled in normal operation.

### 4) Connectivity State Machine
- Implement the state machine from the FSD:
  - Boot -> LoadConfig -> Provisioning or ConnectWiFi.
  - ConnectWiFi with bounded retry + backoff.
  - ConnectMQTT with bounded retry + backoff.
  - On retry exhaustion, fallback to provisioning.
- Configure MQTT LWT to publish `offline` on `<base_topic>/status`.
- On successful MQTT connect, publish `online` and discovery configs.

### 5) Sensor and Battery Measurement
- Initialize I2C and SCD40/41.
- Implement measurement loop:
  - Read CO2 ppm and humidity (%RH).
  - Read battery voltage and compute battery % if available.
  - Read RSSI from Wi-Fi.
- Gate battery measurement frequency if needed for power savings.

### 6) MQTT Topics, Payloads, and Autodiscovery
- Compute topics:
  - `base_topic = iot/co2/<node_id>`
  - `state_topic = <base_topic>/state`
  - `availability_topic = <base_topic>/status`
- Publish JSON payload to `state_topic` (not retained).
- Publish retained autodiscovery configs on:
  - `homeassistant/sensor/<node_id>/co2/config`
  - `homeassistant/sensor/<node_id>/humidity/config`
  - `homeassistant/sensor/<node_id>/battery/config`
  - `homeassistant/sensor/<node_id>/battery_voltage/config`
- Ensure each config includes:
  - `state_topic`, `availability_topic`, `value_template`, `device_class`,
    `unit_of_measurement`, `state_class: measurement`, and `device` object.

### 7) Power Management
- Implement optional deep sleep cycle with configurable interval.
- Ensure wake path re-enters Wi-Fi/MQTT flow and republishes discovery.
- Balance measurement and publish frequency with battery life.

### 8) Error Handling and Recovery
- Add bounded retry logic and backoff for Wi-Fi/MQTT failures.
- Detect sensor errors and retry initialization.
- Trigger provisioning if config is invalid or connectivity retries exhaust.

### 9) Validation and Testing
- Local tests:
  - Verify provisioning flow, config persistence, and reboot into operational mode.
  - Confirm MQTT LWT offline/online behavior.
  - Validate autodiscovery with Home Assistant.
  - Check payload schema and units for all sensors.
- Field tests:
  - Battery drain profiling and deep sleep behavior.
  - Wi-Fi/MQTT failure recovery paths.

## Deliverables
- Firmware source code and build instructions.
- Default configuration values (measurement interval, retry limits).
- Example MQTT payloads and autodiscovery configs for verification.

## Risks and Open Questions
- Final framework choice (ESP-IDF vs Arduino-ESP32) impacts libraries and structure.
- Battery % computation depends on battery chemistry and voltage curve calibration.
- Captive portal UX may vary across mobile devices.
