/*
 * This example shows how to use WebSerial variant to send data to the browser when timing, speed and latency are important.
 *
 * HTTP is served on port 80, WebSocket on port 81 (WSL_WS_PORT).
 * Call webSerial.handleClient() from loop() to poll WebSocket clients.
 */
#include <Arduino.h>
#include <MycilaWebSerial.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WString.h>

WebServer server(80);
WebSerial webSerial;

static uint32_t last = millis();
static uint32_t count = 0;

void setup() {
  Serial.begin(115200);

  WiFi.softAP("WSLDemo");
  Serial.print("IP Address: ");
  Serial.println(WiFi.softAPIP().toString());

  webSerial.onMessage([](const std::string& msg) { Serial.println(msg.c_str()); });
  webSerial.begin(server);

  server.onNotFound([]() {
    server.sendHeader("Location", "/webserial", true);
    server.send(302, "text/plain", "");
  });
  server.begin();
}

void loop() {
  server.handleClient();
  webSerial.handleClient();

  if (millis() - last > 50) {
    count++;

    size_t max = random(25, 265);
    std::string buffer;
    buffer.reserve(max);
    buffer += std::to_string(count);
    buffer += " ";
    for (int i = 0; i < max; i++)
      buffer += 'a' + rand() % 26;

    webSerial.send(reinterpret_cast<const uint8_t*>(buffer.c_str()), buffer.length());

    last = millis();
  }
}
