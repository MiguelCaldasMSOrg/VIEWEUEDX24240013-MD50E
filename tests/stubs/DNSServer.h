#pragma once

#include "WiFi.h"

struct FakeDns {
  bool running = false;
  std::string domain;
  std::string address;
};

inline FakeDns fakeDns;

class DNSServer {
public:
  bool start(uint16_t, const char *domain, const IPAddress &address) {
    fakeDns = {true, domain, address.toString()};
    return true;
  }

  void stop() {
    fakeDns.running = false;
  }
};
