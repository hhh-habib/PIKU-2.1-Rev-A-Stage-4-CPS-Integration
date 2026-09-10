#pragma once

#include <RF24.h>
#include "RadioTypes.h"

class RadioManager {
 public:
  RadioManager();
  bool begin();
  void update(uint8_t alarmMask, bool allowTransmit = true);
  bool consumeCommand(RadioCommandEvent& event);
  void setRemoteControlActive(bool active);
  void noteRemoteFailsafe();
  const RadioSnapshot& snapshot() const;
  const char* lastCommandName() const;
  const char* hardwareStateName() const;
  const char* peerStateName() const;
  const char* communicationStateName() const;
  const char* dataRateName() const;
  const char* paLevelName() const;

 private:
  RF24 radio_;
  RadioSnapshot snapshot_;
  uint16_t sequence_ = 0;
  unsigned long lastHeartbeatMs_ = 0;
  unsigned long lastRxPollMs_ = 0;
  RadioCommandEvent pendingCommand_;
  bool commandPending_ = false;
  bool hasCommandSequence_ = false;
  uint16_t lastCommandSequence_ = 0;
  bool hasNodeUptime_ = false;
  uint32_t lastNodeUptimeMs_ = 0;

  bool pollReceive();
  void sendHeartbeat(uint8_t alarmMask);
  bool validatePacket(const RadioPacket& packet) const;
  void processCommand(const RadioPacket& packet);
  bool isNewCommandSequence(uint16_t sequence) const;
  static const char* commandName(RadioCommand command);
};
