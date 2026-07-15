/*
 * This example shows how to use WebSerial variant to send logging data to the browser.
 *
 * HTTP and WebSocket are both served on port 80 (/webserial and /webserialws).
 * Call webSerial.handleClient() from loop() to poll WebSocket clients.
 *
 * WiFi credentials come from platformio.ini via WIFI_SSID / WIFI_PASS build flags.
 * Set environment variables before building, for example:
 *   export WIFI_SSID='MyNetwork'
 *   export WIFI_PASSWORD='MyPassword'
 */
#include <Arduino.h>
#include <MycilaWebSerial.h>
#include <WebServer.h>
#include <WiFi.h>
#include "../WslExampleUtils.h"

#ifndef WIFI_SSID
  #error "WIFI_SSID is not defined. Set WIFI_SSID/WIFI_PASSWORD in the environment or platformio.ini."
#endif

#ifndef WIFI_PASS
  #error "WIFI_PASS is not defined. Set WIFI_SSID/WIFI_PASSWORD in the environment or platformio.ini."
#endif

WebServer server(80);
WebSerial webSerial;

static uint32_t last = millis();
static uint32_t count = 0;

static void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.printf("Connecting to %s", WIFI_SSID);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
    if (millis() - start > 30000) {
      Serial.println();
      Serial.println("WiFi connection timeout");
      return;
    }
  }

  Serial.println();
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void setup() {
  beginUsbSerialNonBlocking();

  connectWiFi();

#ifdef WSL_CUSTOM_PAGE
  const char* customHtmlPage = "Hello! This is a custom web page of webserial.";
  webSerial.setCustomHtmlPage(customHtmlPage);
#endif

  webSerial.onMessage([](const std::string& msg) { Serial.println(msg.c_str()); });
  webSerial.setBuffer(100);

  server.onNotFound([]() {
    server.sendHeader("Location", "/webserial", true);
    server.send(302, "text/plain", "");
  });

  server.begin();
  webSerial.begin(server);
}

void loop() {
  server.handleClient();
  webSerial.handleClient();

  if (millis() - last > 1000) {
    count++;

    webSerial.print(F("IP address: "));
    webSerial.println(WiFi.localIP());
    webSerial.printf("Uptime: %lums\n", millis());
    webSerial.printf("Free heap: %" PRIu32 "\n", ESP.getFreeHeap());

    webSerial.printf("\033[1mIteration:\033[22m %lu\n", count);
    Serial.printf("\033[1mIteration:\033[22m %lu\n", count);

    last = millis();
  }
}
