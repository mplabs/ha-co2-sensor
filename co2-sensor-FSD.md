# Functional Specification Document (FSD)
## IoT CO₂ Sensor with MQTT and Home Assistant Autodiscovery

---

## 1. Purpose and Scope

This document defines the functional requirements for a battery-powered IoT CO₂ sensor device based on a **Sensirion SCD40/SCD41** sensor module and an **ESP32-C6 (Seeed Studio XIAO ESP32C6)** microcontroller.

The device measures indoor air quality parameters and publishes them via MQTT. It is designed for seamless, zero-configuration integration with Home Assistant by strictly adhering to Home Assistant MQTT autodiscovery requirements.

This FSD specifies externally observable behavior, configuration workflows, MQTT interfaces, data formats, and operational states. Hardware schematics, firmware architecture, OTA updates, and implementation details are explicitly out of scope.

---

## 2. System Overview

The system consists of a standalone sensor node that:

- Measures CO₂ concentration and relative humidity.
- Monitors and reports battery state of charge and/or voltage.
- Connects to a user-provided Wi-Fi network.
- Publishes telemetry and status via MQTT.
- Automatically registers entities in Home Assistant using MQTT autodiscovery.
- Supports battery-optimized operation, including optional deep sleep cycles.

---

## 3. Functional Requirements

### 3.1 Sensor Measurements

The device SHALL periodically measure and report the following parameters:

| Parameter | Description | Unit |
|---------|-------------|------|
| CO₂ concentration | Ambient carbon dioxide level | ppm |
| Relative humidity | Ambient relative humidity | % |
| Battery state | Battery charge level | % |
| Battery voltage | Battery voltage | V |

Measurement intervals SHALL be configurable at firmware level. Default intervals SHALL balance responsiveness with battery life.

---

## 4. MQTT Interface Specification

All MQTT topics and payloads SHALL conform to Home Assistant MQTT autodiscovery conventions.

### 4.1 Identifiers and Naming

- `discovery_prefix`: `homeassistant`
- `node_id`: Stable, unique per device (e.g. ESP32 MAC without separators)
- `device_id`: Same as `node_id`
- `base_topic`: `iot/co2/<node_id>`

Example:
```
iot/co2/esp32c6_a1b2c3d4e5f6
```

---

### 4.2 Availability Handling

- Availability topic:  
  ```
  <base_topic>/status
  ```
- Payloads:
  - `online`
  - `offline`
- MQTT Last Will and Testament (LWT) SHALL publish `offline`.
- `online` SHALL be published on successful MQTT connection.
- Availability topic SHOULD be retained.

---

### 4.3 Runtime State Publishing

#### 4.3.1 State Topic

```
<base_topic>/state
```

- Payload type: JSON
- Retained: NO (time-series data)
- Publish interval: aligned with sensor measurement cycle

#### 4.3.2 State Payload Schema

```json
{
  "co2_ppm": 742,
  "humidity_rh": 41.2,
  "battery_pct": 87,
  "battery_v": 3.97,
  "rssi_dbm": -61
}
```

Required fields:
- `co2_ppm`
- `humidity_rh`

Optional fields:
- `battery_pct`
- `battery_v`
- Additional diagnostic fields (ignored by Home Assistant unless configured)

---

### 4.4 Home Assistant MQTT Autodiscovery

The device SHALL publish retained autodiscovery configuration messages for the following sensor entities:

| Entity | Object ID |
|------|----------|
| CO₂ | `co2` |
| Humidity | `humidity` |
| Battery percentage | `battery` |
| Battery voltage | `battery_voltage` |

#### 4.4.1 Discovery Topics

```
homeassistant/sensor/<node_id>/co2/config
homeassistant/sensor/<node_id>/humidity/config
homeassistant/sensor/<node_id>/battery/config
homeassistant/sensor/<node_id>/battery_voltage/config
```

#### 4.4.2 Discovery Payload Requirements

Each discovery payload SHALL:

- Reference `<base_topic>/state` as `state_topic`
- Use `value_template` to extract values from JSON
- Include:
  - `device_class`
  - `state_class: measurement`
  - `unit_of_measurement`
  - `availability_topic`
- Include a consistent `device` object so all entities group under one device
- Be published with `retain=true`

Discovery messages SHALL be (re)published on every successful MQTT connection. Republishing unchanged retained configs SHALL be considered safe.

---

## 5. Device Configuration and Provisioning

### 5.1 Provisioning Mode

Upon first boot, factory reset, or absence of valid configuration, the device SHALL enter provisioning mode.

In provisioning mode:
- The device SHALL operate as a Wi-Fi Access Point.
- The device SHALL host a local web interface.

---

### 5.2 Configuration Web Interface

The web interface SHALL allow configuration of:

#### Wi-Fi
- SSID
- Password

#### MQTT
- Broker hostname or IP
- Port
- Username (optional)
- Password (optional)

Configuration data SHALL be validated and stored in non-volatile memory.

---

### 5.3 Transition to Operational Mode

After valid configuration:
- The device SHALL reboot or transition automatically.
- The device SHALL connect to Wi-Fi, then MQTT.
- Provisioning services SHALL be disabled during normal operation.

---

## 6. Power and Battery Management

- The device SHALL measure and report battery state.
- Battery metrics SHALL be exposed via MQTT and Home Assistant entities.
- The device SHOULD minimize power usage through:
  - Reduced publish frequency
  - Optional deep sleep cycles
- Battery data MAY be published less frequently than environmental data.

---

## 7. Error Handling and Recovery

- Wi-Fi and MQTT connections SHALL use bounded retry with backoff.
- Persistent failure MAY trigger a return to provisioning mode.
- A factory reset mechanism SHOULD be available to force provisioning mode.

---

## 8. State Machine

The device SHALL implement the following operational state machine:

```mermaid
stateDiagram-v2
  [*] --> Boot

  Boot --> LoadConfig : power_on
  LoadConfig --> Provisioning : no_valid_config
  LoadConfig --> ConnectWiFi : config_present

  Provisioning --> StartAP
  StartAP --> CaptivePortal
  CaptivePortal --> WaitForCredentials
  WaitForCredentials --> ValidateCredentials
  ValidateCredentials --> SaveConfig : valid
  ValidateCredentials --> WaitForCredentials : invalid

  SaveConfig --> Reboot
  Reboot --> Boot

  ConnectWiFi --> WiFiConnected : success
  ConnectWiFi --> WiFiRetry : fail
  WiFiRetry --> ConnectWiFi
  WiFiRetry --> Provisioning : retry_limit

  WiFiConnected --> ConnectMQTT
  ConnectMQTT --> MQTTConnected : success
  ConnectMQTT --> MQTTRetry : fail
  MQTTRetry --> ConnectMQTT
  MQTTRetry --> Provisioning : retry_limit

  MQTTConnected --> PublishDiscovery
  PublishDiscovery --> Operational

  Operational --> Measure
  Measure --> PublishState
  PublishState --> Operational

  Operational --> Sleep
  Sleep --> Wake
  Wake --> ConnectWiFi

  Operational --> Provisioning : factory_reset
  Operational --> [*] : power_off
```

---

## 9. Non-Functional Requirements

### Reliability
- Configuration SHALL persist across reboots.
- Device SHALL recover automatically after power loss.

### Security
- Credentials SHALL not be exposed during normal operation.
- Provisioning interfaces SHALL be disabled outside provisioning mode.

### Interoperability
- MQTT payloads SHALL be JSON-encoded UTF-8.
- Home Assistant SHALL require no manual configuration.

---

## 10. Out of Scope

- OTA updates
- Firmware upgrade mechanisms
- Cloud integrations
- Multi-broker support

---

End of document.
