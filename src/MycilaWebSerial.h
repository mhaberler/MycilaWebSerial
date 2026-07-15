// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Copyright (C) Mathieu Carbou
 */
#pragma once

#include <WebServer.h>
#include <PicoWebsocket.h>
#include <functional>
#include <list>
#include <string>

#ifndef WSL_CUSTOM_PAGE
  #include "MycilaWebSerialPage.h"
#endif

#define WSL_VERSION          "9.0.0"
#define WSL_VERSION_MAJOR    9
#define WSL_VERSION_MINOR    0
#define WSL_VERSION_REVISION 0

#ifndef WSL_MAX_WS_CLIENTS
  #define WSL_MAX_WS_CLIENTS 8
#endif

typedef std::function<void(uint8_t* data, size_t len)> WSLMessageHandler;
typedef std::function<void(const std::string& msg)> WSLStringMessageHandler;

class WebSerial : public Print {
  public:
    WebSerial() = default;
    void begin(WebServer& server, const char* urlHtmlPage = "/webserial", const char* urlWebSocket = "/webserialws");
    void handleClient();
#ifdef WSL_CUSTOM_PAGE
    bool setCustomHtmlPage(const uint8_t* ptr, size_t size, const char* encoding = nullptr);
    bool setCustomHtmlPage(const char* ptr, const char* encoding = nullptr);
#endif
    void setAuthentication(std::string username, std::string password);
    void onMessage(WSLMessageHandler recv);
    void onMessage(WSLStringMessageHandler recv);
    size_t write(uint8_t) override;
    size_t write(const uint8_t* buffer, size_t size) override;
    void send(const uint8_t* buffer, size_t size);
    size_t getConnectionCount() const {
      return _wsClients.size();
    }

    // A buffer (shared across cores) can be initialised with an initial capacity to be able to use any Print functions event those that are not buffered and would
    // create a performance impact for WS calls. The goal of this buffer is to be used with lines ending with '\n', like log messages.
    // The buffer size will eventually grow until a '\n' is found, then the message will be sent to the WS clients and a new buffer will be created.
    // Set initialCapacity to 0 to disable buffering.
    // Must be called before begin(): calling it after will erase the buffer and its content will be lost.
    // The buffer is not enabled by default.
    void setBuffer(size_t initialCapacity);

  private:
    class WsInterface : public PicoWebsocket::ServerInterface {
      public:
        WsInterface() {
          socket_timeout_ms = 5000;
        }
    };

    struct WsClient {
      NetworkClient tcp;
      PicoWebsocket::ServerClient ws;

      WsClient(NetworkClient client, WsInterface& iface)
        : tcp(std::move(client)), ws(tcp, iface) {}
    };

    void _handleHtmlPage();
    void _handleWebSocketUpgrade();
    void _send(const uint8_t* buffer, size_t size);
    static String _wsAcceptKey(const String& secWebSocketKey);

    WebServer* _server = nullptr;
    WsInterface _wsInterface;
    std::list<WsClient> _wsClients;
    WSLMessageHandler _recv = nullptr;
    WSLStringMessageHandler _recvString = nullptr;
    bool _authenticate = false;
    bool _configured = false;
    std::string _username;
    std::string _password;
    String _authHeader;
    String _wsPath;
    const char* _urlHtmlPage = nullptr;
    size_t _initialBufferCapacity = 0;
    std::string _buffer;
#ifdef WSL_CUSTOM_PAGE
    const uint8_t* _htmlPage = nullptr;
    size_t _htmlPageSize = 0;
    const char* _htmlPageEncoding = nullptr;
#else
    const uint8_t* _htmlPage = WEBSERIAL_HTML;
    size_t _htmlPageSize = WEBSERIAL_HTML_SIZE;
    const char* _htmlPageEncoding = "gzip";
#endif
};
