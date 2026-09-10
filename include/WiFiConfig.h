#ifndef WIFICONFIG_H
#define WIFICONFIG_H

#include <Arduino.h>

#ifndef PIKU_HOME_WIFI_SSID
#define PIKU_HOME_WIFI_SSID nullptr
#endif

#ifndef PIKU_HOME_WIFI_PASSWORD
#define PIKU_HOME_WIFI_PASSWORD nullptr
#endif

namespace WiFiConfig {
  static constexpr const char* HOSTNAME = "piku21";
  static constexpr const char* MDNS_HOSTNAME = "piku21.local";
  // This isolated lab profile receives its historical static address. Every
  // other provisioned network uses DHCP.
  static constexpr const char* COORDINATOR_SSID = "IUB-IRCPS";
  static constexpr uint8_t COORDINATOR_STA_IP[4] = {192, 168, 10, 22};
  static constexpr uint8_t COORDINATOR_GATEWAY[4] = {192, 168, 10, 1};
  static constexpr uint8_t COORDINATOR_SUBNET[4] = {255, 255, 255, 0};
  static constexpr const char* COORDINATOR_ORIGIN = "http://192.168.10.1";
  static constexpr unsigned long STA_CONNECT_TIMEOUT_MS = 15000;
  static constexpr unsigned long STA_STABILITY_CONFIRM_MS = 3000;
  // Retained for source compatibility only. Boot association is authorized
  // exclusively by a validated last-known-good profile stored in NVS.
  static constexpr const char* HOME_WIFI_SSID = PIKU_HOME_WIFI_SSID;
  static constexpr const char* HOME_WIFI_PASSWORD = PIKU_HOME_WIFI_PASSWORD;
}

#endif // WIFICONFIG_H
