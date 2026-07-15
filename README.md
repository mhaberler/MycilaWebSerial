# MycilaWebSerial

[![Latest Release](https://img.shields.io/github/release/mathieucarbou/MycilaWebSerial.svg)](https://GitHub.com/mathieucarbou/MycilaWebSerial/releases/)
[![PlatformIO Registry](https://badges.registry.platformio.org/packages/mathieucarbou/MycilaWebSerial.svg)](https://registry.platformio.org/libraries/mathieucarbou/MycilaWebSerial)

[![GPLv3 license](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0.txt)
[![Contributor Covenant](https://img.shields.io/badge/Contributor%20Covenant-2.1-4baaaa.svg)](code_of_conduct.md)

[![Build](https://github.com/mathieucarbou/MycilaWebSerial/actions/workflows/ci.yml/badge.svg)](https://github.com/mathieucarbou/MycilaWebSerial/actions/workflows/ci.yml)
[![GitHub latest commit](https://badgen.net/github/last-commit/mathieucarbou/MycilaWebSerial)](https://GitHub.com/mathieucarbou/MycilaWebSerial/commit/)

MycilaWebSerial is a Serial Monitor for ESP32 that can be accessed remotely via a web browser. The webpage is stored in program memory of the microcontroller.

This library is based on the UI from [asjdf/WebSerialLite](https://github.com/asjdf/WebSerialLite) (GPL v3).

## Changes (v9)

Breaking changes from v8:

- Replaced [ESPAsyncWebServer](https://github.com/ESP32Async/ESPAsyncWebServer) / AsyncTCP with stock Arduino `WebServer` + [PicoWebsocket](https://github.com/mlesniew/PicoWebsocket)
- **ESP32 only** (ESP8266 support removed)
- `begin(WebServer& server, ...)` replaces `begin(AsyncWebServer* server, ...)`
- `webSerial.handleClient()` must be called from `loop()` to poll WebSocket clients
- `makeBuffer()` / `send(AsyncWebSocketMessageBuffer*)` replaced by `send(const uint8_t*, size_t)`
- HTTP page and WebSocket both use port **80** on your `WebServer` (`/webserial` and `/webserialws`)

## Preview

![Preview](https://s2.loli.net/2022/08/27/U9mnFjI7frNGltO.png)

[DemoVideo](https://www.bilibili.com/video/BV1Jt4y1E7kj)

## Features

- WebSocket serial console on `/webserialws` (same port as the web UI)
- Realtime logging to one or more browser tabs
- Command input with history (up/down arrow keys, stored in local storage)
- Lightweight gzipped UI (<3k)
- Optional browser-side timestamp and ANSI stripping (UI toggles)
- Custom page support with `WSL_CUSTOM_PAGE`

## Dependencies

- ESP32 Arduino core [`WebServer`](https://github.com/espressif/arduino-esp32/tree/master/libraries/WebServer) (included with the platform)
- [PicoWebsocket](https://github.com/mlesniew/PicoWebsocket) (WebSocket framing)

## Usage

```c++
#include <WebServer.h>
#include <MycilaWebSerial.h>

WebServer server(80);
WebSerial webSerial;

void setup() {
  // Connect WiFi first, then start the HTTP server, then register WebSerial routes.
  server.begin();
  webSerial.onMessage([](const std::string& msg) { Serial.println(msg.c_str()); });
  webSerial.begin(server);
}

void loop() {
  server.handleClient();      // HTTP + WebSocket upgrade on /webserialws
  webSerial.handleClient();   // Poll connected WebSocket clients
  webSerial.print("hello\n");
}
```

Open `http://<device-ip>/webserial` in a browser.

### Line buffering

Required for `print(c)`, `printf`, etc. Call **before** `begin()`:

```c++
webSerial.setBuffer(100);
webSerial.begin(server);
```

### High-throughput output

```c++
webSerial.send(reinterpret_cast<const uint8_t*>(data), len);
```

### Optional lazy initialization

```c++
WebSerial* webSerial = nullptr;

void setup() {
  if (shouldEnableWebSerial) {
    webSerial = new WebSerial();
    server.begin();
    webSerial->begin(server);
  }
}

void loop() {
  server.handleClient();
  if (webSerial) {
    webSerial->handleClient();
    webSerial->print("hello\n");
  }
}
```

## PlatformIO example (WiFi station)

The [`Logging`](examples/Logging/Logging.cpp) example connects as a WiFi station. Credentials are passed via build flags in [`platformio.ini`](platformio.ini):

```ini
build_flags =
  -DWIFI_SSID=\"${sysenv.WIFI_SSID}\"
  -DWIFI_PASS=\"${sysenv.WIFI_PASSWORD}\"
```

Build and upload:

```bash
export WIFI_SSID='MyNetwork'
export WIFI_PASSWORD='MyPassword'
pio run -e arduino-3 -t upload
```

On ESP32 boards with USB-CDC as `Serial` (e.g. ESP32-C6 DevKit), call `Serial.setTxTimeoutMs(0)` after `Serial.begin()` so setup and logging do not block when no USB terminal is connected. The examples use [`beginUsbSerialNonBlocking()`](examples/WslExampleUtils.h) for this.

## MycilaLogger integration

[`WebSerial`](src/MycilaWebSerial.h) extends Arduino `Print`, so [MycilaLogger](https://github.com/mathieucarbou/MycilaLogger) can forward structured logs to Serial, WebSerial, or both:

```c++
#include <MycilaLogger.h>
#include <MycilaWebSerial.h>

Mycila::Logger logger;
WebSerial webSerial;

void setup() {
  webSerial.setBuffer(256);  // required before begin()
  server.begin();
  webSerial.begin(server);

  logger.forwardTo(&Serial);
  logger.forwardTo(&webSerial);  // omit either line for single output
  logger.info("APP", "hello");
}
```

Switch outputs at runtime via `logger.getOutputs().clear()` then re-register sinks.

### Logger example

The [`Logger`](examples/Logger/Logger.cpp) example is the full MycilaLogger + WebSerial integration demo. It connects over WiFi, redirects Arduino core logs into MycilaLogger, emits a periodic structured heartbeat, and accepts runtime commands from the WebSerial terminal or USB Serial monitor.

| Command | Action |
|---------|--------|
| `log serial` | Log to USB Serial only |
| `log webserial` | Log to WebSerial only |
| `log both` | Log to Serial and WebSerial (default) |
| `level` | Show current MycilaLogger level |
| `level none` | Suppress MycilaLogger output |
| `level error` | Errors only |
| `level warn` | Warnings and above |
| `level info` | Info and above |
| `level debug` | Debug and above (default at boot) |
| `level verbose` | All MycilaLogger levels |
| `help` | List commands |

`level` adjusts MycilaLogger filtering only (`logger.setLevel()`). Arduino core logs redirected via `redirectArduinoLogs()` are not filtered by this command.

Build and upload the Logger example:

```bash
export WIFI_SSID='MyNetwork'
export WIFI_PASSWORD='MyPassword'
pio run -e logger -t upload
```

Set `src_dir = examples/Logger` in [`platformio.ini`](platformio.ini) or pass `PLATFORMIO_SRC_DIR=examples/Logger` for one-off builds.

## Examples

| Example | Description |
|---------|-------------|
| [`Logging`](examples/Logging/Logging.cpp) | Raw `WebSerial` print/printf demo |
| [`Logger`](examples/Logger/Logger.cpp) | MycilaLogger + WebSerial with runtime sink and level control |
| [`HighPerf`](examples/HighPerf/HighPerf.ino) | High-throughput `send()` benchmark |
| [`DataLogger`](examples/DataLogger/DataLogger.ino) | v8 only (AsyncWebServer), not in CI |

## Endpoints

| Service | Port | Default path |
|---------|------|--------------|
| Web UI | 80 (`WebServer`) | `/webserial` |
| WebSocket | 80 (same `WebServer`) | `/webserialws` |

Both paths are configurable in `begin(server, htmlPath, wsPath)`.

To add a logo, register a `/logo` handler on your `WebServer`.
