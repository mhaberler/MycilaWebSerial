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

## Endpoints

| Service | Port | Default path |
|---------|------|--------------|
| Web UI | 80 (`WebServer`) | `/webserial` |
| WebSocket | 80 (same `WebServer`) | `/webserialws` |

Both paths are configurable in `begin(server, htmlPath, wsPath)`.

To add a logo, register a `/logo` handler on your `WebServer`.

## DataLogger example

The [`DataLogger`](examples/DataLogger/DataLogger.ino) example still targets **v8** (AsyncWebServer + MycilaESPConnect) and is not built in CI for v9.
