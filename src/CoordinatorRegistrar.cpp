#include "CoordinatorRegistrar.h"

#include <ESPmDNS.h>

#include "RobotConfig.h"
#include "WiFiConfig.h"

CoordinatorRegistrar::CoordinatorRegistrar()
  : _taskHandle(nullptr),
    _staConnected(false),
    _legacyNetwork(false),
    _mdnsAvailable(false),
    _lastAttemptMs(0),
    _activeCoordinatorAddress(0) {}

void CoordinatorRegistrar::begin() {
  if (_taskHandle != nullptr) return;

  // Failure to create this optional worker leaves the standalone robot intact.
  xTaskCreatePinnedToCore(taskEntry,
                          "node-register",
                          RobotConfig::COORDINATOR_TASK_STACK_BYTES,
                          this,
                          tskIDLE_PRIORITY + 1,
                          &_taskHandle,
                          0);
}

void CoordinatorRegistrar::updateNetworkState(bool staConnected,
                                               bool legacyNetwork,
                                               bool mdnsAvailable) {
  const bool networkChanged = _staConnected && staConnected &&
                              _legacyNetwork != legacyNetwork;
  _legacyNetwork = legacyNetwork;
  _mdnsAvailable = mdnsAvailable;
  _staConnected = staConnected;

  if (!staConnected || networkChanged) {
    portENTER_CRITICAL(&_stateMux);
    _activeCoordinatorAddress = 0;
    portEXIT_CRITICAL(&_stateMux);
    _lastAttemptMs = 0;
  }
}

IPAddress CoordinatorRegistrar::activeCoordinatorIp() const {
  portENTER_CRITICAL(&_stateMux);
  const uint32_t address = _activeCoordinatorAddress;
  portEXIT_CRITICAL(&_stateMux);
  return IPAddress(address);
}

void CoordinatorRegistrar::taskEntry(void* context) {
  static_cast<CoordinatorRegistrar*>(context)->taskLoop();
}

void CoordinatorRegistrar::taskLoop() {
  for (;;) {
    const unsigned long now = millis();
    if (_staConnected &&
        (_lastAttemptMs == 0 ||
         now - _lastAttemptMs >= RobotConfig::COORDINATOR_REGISTRATION_INTERVAL_MS)) {
      _lastAttemptMs = now == 0 ? 1 : now;
      const bool legacyNetwork = _legacyNetwork;
      const bool mdnsAvailable = _mdnsAvailable;
      const IPAddress coordinatorIp = resolveCoordinator(legacyNetwork, mdnsAvailable);

      const bool registered = isPrivateIpv4(coordinatorIp) &&
                              sendRegistration(coordinatorIp);
      if (_staConnected && registered) {
        portENTER_CRITICAL(&_stateMux);
        _activeCoordinatorAddress = static_cast<uint32_t>(coordinatorIp);
        portEXIT_CRITICAL(&_stateMux);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(RobotConfig::COORDINATOR_TASK_POLL_MS));
  }
}

IPAddress CoordinatorRegistrar::resolveCoordinator(bool legacyNetwork,
                                                    bool mdnsAvailable) const {
  if (legacyNetwork) {
    return IPAddress(WiFiConfig::COORDINATOR_GATEWAY[0],
                     WiFiConfig::COORDINATOR_GATEWAY[1],
                     WiFiConfig::COORDINATOR_GATEWAY[2],
                     WiFiConfig::COORDINATOR_GATEWAY[3]);
  }

  IPAddress configuredIp;
  if (configuredIp.fromString(WiFiConfig::COORDINATOR_IPV4) &&
      isPrivateIpv4(configuredIp)) {
    return configuredIp;
  }

  if (!mdnsAvailable) return IPAddress();
  return MDNS.queryHost(WiFiConfig::COORDINATOR_MDNS_HOST,
                        RobotConfig::COORDINATOR_MDNS_TIMEOUT_MS);
}

bool CoordinatorRegistrar::sendRegistration(const IPAddress& coordinatorIp) const {
  if (!_staConnected || WiFi.status() != WL_CONNECTED) return false;

  WiFiClient client;
  client.setNoDelay(true);
  if (!client.connect(coordinatorIp,
                      WiFiConfig::COORDINATOR_HTTP_PORT,
                      RobotConfig::COORDINATOR_CONNECT_TIMEOUT_MS)) {
    return false;
  }

  const String body = String("node_id=") + RobotConfig::NODE_ID +
                      "&schema_version=1.0" +
                      "&capabilities=wifi_http%2Ctelemetry%2Cmanual%2Cauto%2Cnrf24" +
                      "&uptime_ms=" + String(millis());
  client.print("POST ");
  client.print(WiFiConfig::COORDINATOR_REGISTRATION_PATH);
  client.println(" HTTP/1.1");
  client.print("Host: ");
  client.println(coordinatorIp.toString());
  client.println("Content-Type: application/x-www-form-urlencoded");
  client.println("Connection: close");
  client.print("Content-Length: ");
  client.println(body.length());
  client.println();
  client.print(body);

  char statusLine[32] = {};
  size_t length = 0;
  const unsigned long responseStartedMs = millis();
  bool lineComplete = false;
  while (millis() - responseStartedMs < RobotConfig::COORDINATOR_RESPONSE_TIMEOUT_MS &&
         (client.connected() || client.available())) {
    while (client.available() && length < sizeof(statusLine) - 1) {
      const char next = static_cast<char>(client.read());
      if (next == '\n') {
        lineComplete = true;
        break;
      }
      if (next != '\r') statusLine[length++] = next;
    }
    if (lineComplete || length == sizeof(statusLine) - 1) break;
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  client.stop();

  return String(statusLine).startsWith("HTTP/1.1 200") ||
         String(statusLine).startsWith("HTTP/1.0 200");
}

bool CoordinatorRegistrar::isPrivateIpv4(const IPAddress& ip) {
  if (ip[0] == 10) return true;
  if (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) return true;
  return ip[0] == 192 && ip[1] == 168;
}
