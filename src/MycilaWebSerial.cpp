// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Copyright (C) Mathieu Carbou
 */
#include "MycilaWebSerial.h"
#include <assert.h>
#include <base64.h>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#if defined(ESP32)
  #include <mbedtls/sha1.h>
#endif

String WebSerial::_wsAcceptKey(const String& secWebSocketKey) {
#if defined(ESP32)
  uint8_t hash[20];
  const String challenge = secWebSocketKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
  mbedtls_sha1_context ctx;
  mbedtls_sha1_init(&ctx);
  mbedtls_sha1_starts(&ctx);
  mbedtls_sha1_update(&ctx, reinterpret_cast<const unsigned char*>(challenge.c_str()), challenge.length());
  mbedtls_sha1_finish(&ctx, hash);
  mbedtls_sha1_free(&ctx);
  return base64::encode(hash, 20);
#else
  return String();
#endif
}

void WebSerial::setAuthentication(std::string username, std::string password) {
  _username = std::move(username);
  _password = std::move(password);
  _authenticate = !_username.empty() && !_password.empty();
  if (_authenticate) {
    const String credentials = String(_username.c_str()) + ":" + String(_password.c_str());
    _authHeader = "Basic " + base64::encode(credentials);
  } else {
    _authHeader = "";
  }
}

void WebSerial::begin(WebServer& server, const char* urlHtmlPage, const char* urlWebSocket) {
  if (urlWebSocket == nullptr) {
    return;
  }

  _server = &server;
  _urlHtmlPage = urlHtmlPage;
  _wsPath = urlWebSocket;

  _server->collectAllHeaders();

  if (urlHtmlPage != nullptr && _htmlPage != nullptr) {
    _server->on(urlHtmlPage, HTTP_GET, [this]() { _handleHtmlPage(); });
  }

  _server->on(_wsPath.c_str(), HTTP_GET, [this]() { _handleWebSocketUpgrade(); });

  _configured = true;
  log_i("WebSerial: HTTP %s, WebSocket %s on port 80", urlHtmlPage ? urlHtmlPage : "(none)", urlWebSocket);
}

void WebSerial::_handleHtmlPage() {
  if (_authenticate && !_server->authenticate(_username.c_str(), _password.c_str())) {
    _server->requestAuthentication();
    return;
  }

  _server->sendHeader(F("Cache-Control"), F("no-cache, no-store, must-revalidate"));
  if (_htmlPageEncoding != nullptr) {
    _server->sendHeader(F("Content-Encoding"), _htmlPageEncoding);
  }
  _server->send_P(200, PSTR("text/html"), reinterpret_cast<PGM_P>(_htmlPage), _htmlPageSize);
}

void WebSerial::_handleWebSocketUpgrade() {
  if (_authenticate) {
    const String authorization = _server->header("Authorization");
    if (authorization != _authHeader) {
      _server->send(401, "text/plain", "Unauthorized");
      return;
    }
  }

  String upgrade = _server->header("Upgrade");
  String connection = _server->header("Connection");
  const String wsKey = _server->header("Sec-WebSocket-Key");

  upgrade.toLowerCase();
  connection.toLowerCase();

  if (upgrade != "websocket" || connection.indexOf("upgrade") < 0 || wsKey.length() != 24) {
    _server->send(400, "text/plain", "Bad Request");
    return;
  }

  if (_wsClients.size() >= WSL_MAX_WS_CLIENTS) {
    _server->send(503, "text/plain", "Too Many Connections");
    return;
  }

  NetworkClient client = _server->client();
  client.printf(
    "HTTP/1.1 101 Switching Protocols\r\n"
    "Upgrade: websocket\r\n"
    "Connection: Upgrade\r\n"
    "Sec-WebSocket-Accept: %s\r\n\r\n",
    _wsAcceptKey(wsKey).c_str());
  client.setSSE(true);

  _wsClients.emplace_front(std::move(client), _wsInterface);
  log_i("WebSerial: WebSocket client connected (%u)", static_cast<unsigned>(_wsClients.size()));
}

void WebSerial::handleClient() {
  if (!_configured) {
    return;
  }

  // Poll clients — same structure as PicoWebsocket multi_client example.
  uint8_t buffer[128];
  std::vector<std::string> inbound;

  for (auto it = _wsClients.begin(); it != _wsClients.end();) {
    WsClient& websocket = *it;

    if (!websocket.ws.connected()) {
      log_i("WebSerial: WebSocket client disconnected");
      it = _wsClients.erase(it);
      continue;
    }

    if (websocket.ws.available()) {
      const int bytesRead = websocket.ws.read(buffer, sizeof(buffer));
      if (bytesRead <= 0) {
        ++it;
        continue;
      }

      if (bytesRead == 4 && memcmp(buffer, "ping", 4) == 0) {
        websocket.ws.write(reinterpret_cast<const uint8_t*>("pong"), 4, true, false);
      } else if (_recv) {
        inbound.emplace_back(reinterpret_cast<char*>(buffer), static_cast<size_t>(bytesRead));
      }
    }

    ++it;
  }

  // Dispatch after polling so onMessage handlers can safely write back to WebSerial.
  for (const auto& msg : inbound) {
    _recv(reinterpret_cast<uint8_t*>(const_cast<char*>(msg.data())), msg.size());
  }
}

#ifdef WSL_CUSTOM_PAGE
bool WebSerial::setCustomHtmlPage(const uint8_t* ptr, size_t size, const char* encoding) {
  if (ptr == nullptr) {
    return false;
  }

  _htmlPage = ptr;
  _htmlPageSize = size;
  _htmlPageEncoding = encoding;

  return true;
}

bool WebSerial::setCustomHtmlPage(const char* ptr, const char* encoding) {
  if (ptr == nullptr) {
    return false;
  }

  return setCustomHtmlPage(reinterpret_cast<const uint8_t*>(ptr), strlen(ptr), encoding);
}
#endif

void WebSerial::onMessage(WSLMessageHandler recv) {
  _recv = std::move(recv);
}

void WebSerial::onMessage(WSLStringMessageHandler callback) {
  _recvString = std::move(callback);
  _recv = [this](uint8_t* data, size_t len) {
    if (data && len && _recvString) {
      std::string msg;
      msg.reserve(len);
      msg.append(reinterpret_cast<char*>(data), len);
      _recvString(msg);
    }
  };
}

size_t WebSerial::write(uint8_t m) {
  if (!_configured) {
    return 0;
  }

  if (!_initialBufferCapacity) {
    log_e("Non-buffered write is not supported: use webSerial.setBuffer(size_t)");
    assert(false);
    return 0;
  }

  write(&m, 1);
  return 1;
}

size_t WebSerial::write(const uint8_t* buffer, size_t size) {
  if (!_configured || size == 0) {
    return 0;
  }

  if (!_initialBufferCapacity) {
    size = buffer[size - 1] == '\n' ? size - 1 : size;
    _send(buffer, size);
    return size;
  }

  size_t start = 0;
  for (size_t end = 0; end < size; end++) {
    if (buffer[end] == '\n') {
      if (end > start) {
        _buffer.append(reinterpret_cast<const char*>(buffer + start), end - start);
      }
      _send(reinterpret_cast<const uint8_t*>(_buffer.c_str()), _buffer.length());
      start = end + 1;
    }
  }
  if (size > start) {
    _buffer.append(reinterpret_cast<const char*>(buffer + start), size - start);
  }
  return size;
}

void WebSerial::send(const uint8_t* buffer, size_t size) {
  _send(buffer, size);
}

void WebSerial::_send(const uint8_t* buffer, size_t size) {
  if (!_configured || size == 0 || _wsClients.empty()) {
    return;
  }

  for (auto& websocket : _wsClients) {
    if (websocket.ws.connected()) {
      websocket.ws.write(buffer, size, true, false);
    }
  }

  if (_initialBufferCapacity) {
    if (_buffer.length() > _initialBufferCapacity) {
      setBuffer(_initialBufferCapacity);
    } else {
      _buffer.clear();
    }
  }
}

void WebSerial::setBuffer(size_t initialCapacity) {
  assert(initialCapacity <= UINT16_MAX);
  _initialBufferCapacity = initialCapacity;
  _buffer = std::string();
  _buffer.reserve(initialCapacity);
}
