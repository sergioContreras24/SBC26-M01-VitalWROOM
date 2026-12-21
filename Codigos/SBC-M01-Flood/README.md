ESP-IDF template app
====================

This is a template application to be used with [Espressif IoT Development Framework](https://github.com/espressif/esp-idf).

Please check [ESP-IDF docs](https://docs.espressif.com/projects/esp-idf/en/latest/get-started/index.html) for getting started instructions.

*Code in this repository is in the Public Domain (or CC0 licensed, at your option.)
Unless required by applicable law or agreed to in writing, this
software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
CONDITIONS OF ANY KIND, either express or implied.*


## ThingsBoard connection

This project uses MQTT at `mqtt://mqtt.eu.thingsboard.cloud:1883`. The broker
address is set in the project configuration under `VWRM_TB_BROKER_URI`.

A connection timeout occurs before the broker checks the device token. To
check whether the port is reachable, connect a Windows computer to the same
Wi-Fi network as the node and run this command in PowerShell.

```powershell
Test-NetConnection mqtt.eu.thingsboard.cloud -Port 1883
```

The node pauses Wi-Fi power saving during each MQTT connection attempt and
restores it after the broker accepts the connection. The serial monitor reports
the IPv4 address, gateway, Wi-Fi signal, channel, and MQTT error separately.
Pending sensor readings stay queued while the node retries the connection.
