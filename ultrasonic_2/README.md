# Two ultrasonic sensors

PlatformIO / ESP-IDF for XIAO ESP32-S3. Open this directory in VS Code or run `pio run` here. No I2C, mux, LED or latency output.

| Sensor | TRIG | ECHO |
|---|---|---|
| 1 | D0 / GPIO1 | D1 / GPIO2 |
| 2 | D10 / GPIO9 | D9 / GPIO8 |

Power sensors from 5 V with common ground. Each ECHO requires its own verified 5 V to 3.3 V level shifter or voltage divider.

```sh
pio run
pio run -t upload --upload-port /dev/ttyACM0
pio device monitor --port /dev/ttyACM0
```

Replace the port if necessary. Exit monitor with Ctrl+C. Output: `DIST,0.350,0.620` (meters, sensor 1 then sensor 2). `-1.000` means invalid, not clear. Sensors are triggered sequentially. This is a blocking bench test, not motor-control or safety firmware. Native ESP-IDF configuration is retained separately; PlatformIO uses its environment-specific sdkconfig.
