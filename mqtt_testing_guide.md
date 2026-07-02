# MQTT Testing Payloads Guide (ESSL V1.0.6 Protocol)

This guide contains all standard testing payloads and topics for testing the modified ESP32 Access Control Board using MQTT Explorer.

**Active Device UUID (MAC Address)**: `30eda0e187c8`

---

## 1. Downlink Commands (Server -> Device)

### Query Configuration (`getConfig`)
Queries the device's system, network, MQTT, and door configurations.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/getConfig`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": ""
}
```

### Modify Configuration (`setConfig`)
Changes specific door strike delays, network settings, or MQTT configurations.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/setConfig`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": {
    "doorInfo": {
      "openTime1": 5000
    }
  }
}
```

### Remote Control / Unlock Door (`control`)
Remotely unlocks the door strike or triggers a system reboot.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/control`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": {
    "command": 1
  }
}
```
* **Command IDs**:
  * `0`: Reboot Device
  * `1`: Remote Unlock

### Add User / Permission (`insertPermission`)
Registers a new RFID card or biometric template user.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/insertPermission`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": [
    {
      "id": "10028",
      "type": 1,
      "code": "88776655",
      "extra": {
        "name": "Alice Smith"
      }
    }
  ]
}
```
* **Credential Types**:
  * `1`: RFID Card (`code` is card number)
  * `2`: Fingerprint (base64 encoded template in `code`)

### Query Whitelist (`getPermission`)
Retrieves the list of all registered whitelist users on the device.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/getPermission`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": ""
}
```

### Delete User (`delPermission`)
Removes a specific user ID from the device's authorization list.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/delPermission`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": [
    "10028"
  ]
}
```

### Clear All Permissions (`clearPermission`)
Deletes all registered users and clears biometric templates from the sensor.
* **Topic**: `access_device/v1/cmd/30eda0e187c8/clearPermission`
* **Payload**:
```json
{
  "serialNo": "123456",
  "uuid": "30eda0e187c8",
  "data": ""
}
```

---

## 2. Uplink Events (Device -> Server)

To monitor these, subscribe to the wildcard topic: `access_device/v1/event/#`

### Connection Event (`connect`)
Published automatically by the device upon successful connection/reconnection to the MQTT broker.
* **Topic**: `access_device/v1/event/connect`
* **Output Payload Format**:
```json
{
  "serialNo": "7b8a32d1",
  "uuid": "30eda0e187c8",
  "time": 1701061767,
  "sign": "",
  "data": {
    "sysVersion": "1.0.6",
    "appVersion": "3.1.0",
    "createTime": 1701061767,
    "btMac": "30eda0e187c8",
    "Mac": "30eda0e187c8",
    "clientId": "30eda0e187c8",
    "name": "CC104",
    "type": 1,
    "ssid": "Senzr_1",
    "pwd": "",
    "dhcp": 1,
    "ip": "192.168.1.100",
    "gateway": "192.168.1.1",
    "dns": "8.8.8.8",
    "subnetMask": "255.255.255.0",
    "netMac": "30eda0e187c8"
  }
}
```

### Access Log Event (`access`)
Published automatically when someone swipes an RFID card or scans a finger.
* **Topic**: `access_device/v1/event/access`
* **Output Payload Format**:
```json
{
  "serialNo": "a2b3c4d5",
  "uuid": "30eda0e187c8",
  "time": 1701061800,
  "sign": "",
  "data": [
    {
      "id": "10023",
      "code": "2977571",
      "type": 1,
      "time": 1701061800,
      "result": 1,
      "index": "01",
      "extra": {
        "devName": "CC104",
        "deviceId": "30eda0e187c8",
        "deviceUuid": "30eda0e187c8",
        "deviceVersion": "3.1.0"
      }
    }
  ]
}
```

### Alarm Event (`alarm`)
Published automatically during alert conditions.
* **Topic**: `access_device/v1/event/alarm`
* **Output Payload Format**:
```json
{
  "serialNo": "e5f6a7b8",
  "uuid": "30eda0e187c8",
  "time": 1701061950,
  "sign": "",
  "data": {
    "uuid": "30eda0e187c8",
    "name": "GeneralAlarm",
    "model": "CC104",
    "type": 1,
    "value": "DoorOpenedTooLong"
  }
}
```
