#ifndef COORDINATORREGISTRAR_H
#define COORDINATORREGISTRAR_H

#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Periodically registers this robot with CPS Node V1 without owning the
// control loop. All DNS and TCP waits run in a low-priority task on core 0.
class CoordinatorRegistrar {
public:
  CoordinatorRegistrar();

  void begin();
  void updateNetworkState(bool staConnected, bool legacyNetwork, bool mdnsAvailable);
  IPAddress activeCoordinatorIp() const;

private:
  static void taskEntry(void* context);
  void taskLoop();
  IPAddress resolveCoordinator(bool legacyNetwork, bool mdnsAvailable) const;
  bool sendRegistration(const IPAddress& coordinatorIp) const;
  static bool isPrivateIpv4(const IPAddress& ip);

  TaskHandle_t _taskHandle;
  volatile bool _staConnected;
  volatile bool _legacyNetwork;
  volatile bool _mdnsAvailable;
  volatile unsigned long _lastAttemptMs;
  mutable portMUX_TYPE _stateMux = portMUX_INITIALIZER_UNLOCKED;
  uint32_t _activeCoordinatorAddress;
};

#endif // COORDINATORREGISTRAR_H
