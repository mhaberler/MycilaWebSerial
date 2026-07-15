/*
 * MycilaLogger + WebSerial example.
 *
 * Structured logs go to Serial, WebSerial, or both — switch at runtime via:
 *   log serial
 *   log webserial
 *   log both
 *
 * Filter MycilaLogger verbosity at runtime via:
 *   level
 *   level none|error|warn|info|debug|verbose
 *
 * Commands work from the WebSerial terminal or USB Serial monitor.
 *
 * WiFi credentials come from platformio.ini via WIFI_SSID / WIFI_PASS build flags.
 */
#include <Arduino.h>
#include <MycilaLogger.h>
#include <MycilaWebSerial.h>
#include <WebServer.h>
#include <WiFi.h>
#include "WslExampleUtils.h"

#ifndef WIFI_SSID
  #error "WIFI_SSID is not defined. Set WIFI_SSID/WIFI_PASSWORD in the environment or platformio.ini."
#endif

#ifndef WIFI_PASS
  #error "WIFI_PASS is not defined. Set WIFI_SSID/WIFI_PASSWORD in the environment or platformio.ini."
#endif

static constexpr const char* TAG = "LOGGER";

WebServer server(80);
WebSerial webSerial;
Mycila::Logger logger;

enum class LogOutput : uint8_t {
  Serial,
  WebSerial,
  Both,
};

static LogOutput logOutput = LogOutput::Both;
static uint32_t last = millis();
static uint32_t count = 0;
static String serialLine;
static String pendingWsCommand;
static bool wsCommandPending = false;

static void ackTo(const char* source, const char* msg) {
  if (strcmp(source, "webserial") == 0)
    webSerial.println(msg);
  else
    Serial.println(msg);
}

static void ackBoth(const char* msg) {
  Serial.println(msg);
  webSerial.println(msg);
}

static String normalizeCommand(const char* raw) {
  String cmd(raw);
  cmd.trim();
  cmd.toLowerCase();
  return cmd;
}

static void logReceivedCommand(const char* source, const char* raw) {
  char buf[160];
  snprintf(buf, sizeof(buf), "[LOGGER] %s received: '%s' (normalized: '%s')",
           source, raw, normalizeCommand(raw).c_str());
  ackTo(source, buf);
}

static const char* logOutputName(LogOutput mode) {
  switch (mode) {
    case LogOutput::Serial:
      return "serial";
    case LogOutput::WebSerial:
      return "webserial";
    case LogOutput::Both:
      return "both";
  }
  return "unknown";
}

static void setLogOutput(LogOutput mode) {
  logOutput = mode;
  logger.getOutputs().clear();
  if (mode == LogOutput::Serial || mode == LogOutput::Both)
    logger.forwardTo(&Serial);
  if (mode == LogOutput::WebSerial || mode == LogOutput::Both)
    logger.forwardTo(&webSerial);
}

struct LogLevelEntry {
  const char* name;
  uint8_t level;
};

static constexpr LogLevelEntry kLogLevels[] = {
  {"none", ARDUHAL_LOG_LEVEL_NONE},
  {"error", ARDUHAL_LOG_LEVEL_ERROR},
  {"warn", ARDUHAL_LOG_LEVEL_WARN},
  {"info", ARDUHAL_LOG_LEVEL_INFO},
  {"debug", ARDUHAL_LOG_LEVEL_DEBUG},
  {"verbose", ARDUHAL_LOG_LEVEL_VERBOSE},
};

static const char* logLevelName(uint8_t level) {
  for (const LogLevelEntry& entry : kLogLevels) {
    if (entry.level == level)
      return entry.name;
  }
  return "unknown";
}

static bool parseLogLevel(const char* name, uint8_t* out) {
  for (const LogLevelEntry& entry : kLogLevels) {
    if (strcmp(name, entry.name) == 0) {
      *out = entry.level;
      return true;
    }
  }
  return false;
}

static void printHelp(const char* source) {
  ackTo(source, "[LOGGER] Commands:");
  ackTo(source, "  log serial | log webserial | log both");
  ackTo(source, "  level | level none|error|warn|info|debug|verbose");
}

static void handleLogCommand(const char* raw, const char* source) {
  logReceivedCommand(source, raw);

  const String cmd = normalizeCommand(raw);
  if (cmd == "log serial") {
    setLogOutput(LogOutput::Serial);
  } else if (cmd == "log webserial") {
    setLogOutput(LogOutput::WebSerial);
  } else if (cmd == "log both") {
    setLogOutput(LogOutput::Both);
  } else if (cmd == "level") {
    char buf[64];
    snprintf(buf, sizeof(buf), "[LOGGER] Log level is %s", logLevelName(logger.getLevel()));
    ackTo(source, buf);
    return;
  } else if (cmd.startsWith("level ")) {
    const char* name = cmd.c_str() + 6;
    uint8_t level = 0;
    if (!parseLogLevel(name, &level)) {
      ackTo(source, "[LOGGER] Unknown level. Use: none | error | warn | info | debug | verbose");
      return;
    }
    logger.setLevel(level);
    char buf[64];
    snprintf(buf, sizeof(buf), "[LOGGER] Log level set to %s", logLevelName(level));
    ackTo(source, buf);
    return;
  } else if (cmd == "help" || cmd == "log help") {
    printHelp(source);
    return;
  } else {
    printHelp(source);
    ackTo(source, "[LOGGER] Unknown command.");
    return;
  }

  char buf[64];
  snprintf(buf, sizeof(buf), "[LOGGER] Log output set to %s", logOutputName(logOutput));
  ackTo(source, buf);
}

static void pollSerialInput() {
  while (Serial.available()) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      serialLine.trim();
      if (!serialLine.isEmpty())
        handleLogCommand(serialLine.c_str(), "serial");
      serialLine = "";
    } else {
      serialLine += c;
      if (serialLine.length() > 120)
        serialLine.remove(0, serialLine.length() - 120);
    }
  }
}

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

  logger.setLevel(ARDUHAL_LOG_LEVEL_DEBUG);
  logger.redirectArduinoLogs();

  webSerial.onMessage([](const std::string& msg) {
    pendingWsCommand = msg.c_str();
    wsCommandPending = true;
  });
  webSerial.setBuffer(MYCILA_LOGGER_BUFFER_SIZE);

  server.onNotFound([]() {
    server.sendHeader("Location", "/webserial", true);
    server.send(302, "text/plain", "");
  });

  server.begin();
  webSerial.begin(server);

  setLogOutput(LogOutput::Both);
  logger.info(TAG, "Ready. Type help for commands.");
  logger.info(TAG, "Open http://%s/webserial", WiFi.localIP().toString().c_str());
}

void loop() {
  server.handleClient();
  webSerial.handleClient();

  if (wsCommandPending) {
    wsCommandPending = false;
    const String cmd = pendingWsCommand;
    pendingWsCommand = "";
    handleLogCommand(cmd.c_str(), "webserial");
  }

  pollSerialInput();

  if (millis() - last > 1000) {
    count++;
    logger.info(TAG, "Iteration %lu | uptime %lums | free heap %" PRIu32,
                count, millis(), ESP.getFreeHeap());
    last = millis();
  }
}
