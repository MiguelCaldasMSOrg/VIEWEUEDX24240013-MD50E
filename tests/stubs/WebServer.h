#pragma once

#include <functional>
#include <map>
#include <utility>
#include "Arduino.h"
#include "WiFi.h"

enum HTTPMethod {
  HTTP_GET,
  HTTP_POST
};

struct FakeResponse {
  // 0 means that nothing was sent.
  int code = 0;
  std::string body;
  std::map<std::string, std::string> headers;
};

struct NetworkClient {
  IPAddress remote;
  IPAddress local;

  IPAddress remoteIP() const {
    return remote;
  }

  IPAddress localIP() const {
    return local;
  }
};

class WebServer;

class Middleware {
public:
  using Callback = std::function<bool()>;
  using Function = std::function<bool(WebServer &, Callback)>;
};

inline WebServer *fakeWebServer = nullptr;

class WebServer {
public:
  bool running = false;
  FakeResponse response;

  explicit WebServer(int) {
    fakeWebServer = this;
  }

  void addMiddleware(Middleware::Function function) {
    middleware_ = function;
  }

  void on(const char *uri, HTTPMethod method, std::function<void()> handler) {
    handlers_[{method, uri}] = handler;
  }

  void onNotFound(std::function<void()> handler) {
    notFound_ = handler;
  }

  void begin() {
    running = true;
  }

  void stop() {
    running = false;
  }

  NetworkClient &client() {
    return client_;
  }

  // Delivered by the next handleClient() call, like a request from the network, from one address to one of the board's.
  void request(HTTPMethod method, const std::string &uri, const std::map<std::string, std::string> &arguments, const IPAddress &from, const IPAddress &to) {
    method_ = method;
    uri_ = uri;
    arguments_ = arguments;
    client_ = {from, to};
    pending_ = true;
  }

  void handleClient() {
    if (!running || !pending_) {
      return;
    }
    pending_ = false;
    response = {};
    Middleware::Callback serve = [this]() {
      auto handler = handlers_.find({method_, uri_});
      if (handler != handlers_.end()) {
        handler->second();
      } else {
        notFound_();
      }
      return true;
    };
    if (middleware_) {
      middleware_(*this, serve);
    } else {
      serve();
    }
  }

  String arg(const char *name) {
    return String(arguments_[name]);
  }

  void sendHeader(const char *name, const String &value) {
    headers_[name] = value;
  }

  void send(int code, const char *, const String &body) {
    response.code = code;
    response.body = body;
    response.headers = headers_;
    headers_.clear();
  }

private:
  std::map<std::pair<HTTPMethod, std::string>, std::function<void()>> handlers_;
  std::function<void()> notFound_;
  Middleware::Function middleware_;
  NetworkClient client_;
  std::map<std::string, std::string> arguments_;
  std::map<std::string, std::string> headers_;
  HTTPMethod method_ = HTTP_GET;
  std::string uri_;
  bool pending_ = false;
};
