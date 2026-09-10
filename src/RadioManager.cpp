#include "RadioManager.h"

#include <SPI.h>
#include "PinConfig.h"
#include "RobotConfig.h"

RadioManager::RadioManager()
    : radio_(PinConfig::NRF24_CE, PinConfig::NRF24_CSN, RobotConfig::NRF_SPI_SPEED_HZ) {
  snapshot_.channel = RobotConfig::NRF_CHANNEL;
  snapshot_.heartbeatIntervalMs = RobotConfig::NRF_OFFLINE_HEARTBEAT_INTERVAL_MS;
}

bool RadioManager::begin() {
  if (!RobotConfig::ENABLE_NRF24) {
    Serial.println("[Radio] DISABLED by RobotConfig");
    return false;
  }
  snapshot_.initialized = false;
  snapshot_.chipDetected = false;
  snapshot_.listening = false;
  commandPending_ = false;
  hasCommandSequence_ = false;
  hasNodeUptime_ = false;
  if (!radio_.begin(&SPI)) {
    Serial.println("[Radio] ERROR: nRF24 not detected; robot services will continue");
    return false;
  }
  snapshot_.chipDetected = radio_.isChipConnected();
  if (!snapshot_.chipDetected) {
    Serial.println("[Radio] ERROR: chip check failed; robot services will continue");
    return false;
  }

  radio_.setAddressWidth(5);
  radio_.setChannel(RobotConfig::NRF_CHANNEL);
  radio_.setDataRate(RF24_250KBPS);
  radio_.setPALevel(RF24_PA_LOW);
  radio_.setAutoAck(true);
  radio_.setCRCLength(RF24_CRC_16);
  radio_.setRetries(RobotConfig::NRF_RETRY_DELAY, RobotConfig::NRF_RETRY_COUNT);
  radio_.enableDynamicPayloads();
  radio_.openWritingPipe(RobotConfig::NRF_NODE_ADDRESS);
  radio_.openReadingPipe(1, RobotConfig::NRF_PIKU_ADDRESS);
  radio_.startListening();
  snapshot_.initialized = true;
  snapshot_.listening = true;
  Serial.println("[Radio] READY: protocol=1 payload=12 channel=76 rate=250KBPS PA=LOW");
  return true;
}

void RadioManager::update(uint8_t alarmMask, bool allowTransmit) {
  if (!snapshot_.initialized) return;
  const unsigned long now = millis();
  if (lastRxPollMs_ == 0 || now - lastRxPollMs_ >= RobotConfig::NRF_RX_POLL_INTERVAL_MS) {
    lastRxPollMs_ = now;
    pollReceive();
  }
  // Let the application apply an RX command before a potentially retrying TX.
  if (commandPending_) return;
  if (!allowTransmit) return;
  const unsigned long heartbeatInterval =
    (!snapshot_.peerEverSeen || snapshot_.consecutiveTxFailures > 0)
      ? RobotConfig::NRF_OFFLINE_HEARTBEAT_INTERVAL_MS
      : RobotConfig::NRF_HEARTBEAT_INTERVAL_MS;
  snapshot_.heartbeatIntervalMs = heartbeatInterval;
  if (lastHeartbeatMs_ == 0 || now - lastHeartbeatMs_ >= heartbeatInterval) {
    lastHeartbeatMs_ = now;
    sendHeartbeat(alarmMask);
  }
}

bool RadioManager::pollReceive() {
  uint8_t pipe = 0;
  uint8_t processed = 0;
  while (processed < 4 && radio_.available(&pipe)) {
    const uint8_t length = radio_.getDynamicPayloadSize();
    if (length != sizeof(RadioPacket)) {
      ++snapshot_.invalidPackets;
      radio_.flush_rx();
      break;
    }
    RadioPacket packet;
    radio_.read(&packet, sizeof(packet));
    ++processed;
    if (!validatePacket(packet)) {
      ++snapshot_.invalidPackets;
      continue;
    }
    ++snapshot_.rxPackets;
    snapshot_.lastRxMs = millis();
    snapshot_.lastPacketType = packet.packetType;
    snapshot_.lastSourceNode = packet.sourceNode;
    snapshot_.peerEverSeen = true;
    snapshot_.lastPeerSeenMs = snapshot_.lastRxMs;
    snapshot_.consecutiveTxFailures = 0;
    snapshot_.heartbeatIntervalMs = RobotConfig::NRF_HEARTBEAT_INTERVAL_MS;

    // Node uptime distinguishes a sender restart from ordinary sequence wrap.
    if (hasNodeUptime_ && lastNodeUptimeMs_ > packet.uptimeMs &&
        lastNodeUptimeMs_ - packet.uptimeMs > 10000UL) {
      hasCommandSequence_ = false;
    }
    lastNodeUptimeMs_ = packet.uptimeMs;
    hasNodeUptime_ = true;

    if (packet.packetType == static_cast<uint8_t>(RadioPacketType::Command)) {
      processCommand(packet);
    }
  }
  return commandPending_;
}

void RadioManager::sendHeartbeat(uint8_t alarmMask) {
  RadioPacket packet;
  packet.protocolVersion = RobotConfig::NRF_PROTOCOL_VERSION;
  packet.packetType = static_cast<uint8_t>(RadioPacketType::Heartbeat);
  packet.sourceNode = static_cast<uint8_t>(RadioNode::Piku21RevA);
  packet.sequence = ++sequence_;
  packet.payload0 = alarmMask;
  packet.uptimeMs = millis();

  radio_.stopListening();
  snapshot_.listening = false;
  ++snapshot_.txAttempts;
  const bool sent = radio_.write(&packet, sizeof(packet));
  snapshot_.lastTxMs = millis();
  if (sent) {
    ++snapshot_.txSuccess;
    snapshot_.lastTxSuccessMs = snapshot_.lastTxMs;
    snapshot_.peerEverSeen = true;
    snapshot_.lastPeerSeenMs = snapshot_.lastTxMs;
    snapshot_.consecutiveTxFailures = 0;
    snapshot_.heartbeatIntervalMs = RobotConfig::NRF_HEARTBEAT_INTERVAL_MS;
  } else {
    ++snapshot_.txFailure;
    ++snapshot_.consecutiveTxFailures;
    snapshot_.heartbeatIntervalMs = RobotConfig::NRF_OFFLINE_HEARTBEAT_INTERVAL_MS;
  }
  radio_.startListening();
  snapshot_.listening = true;
}

bool RadioManager::validatePacket(const RadioPacket& packet) const {
  if (packet.protocolVersion != RobotConfig::NRF_PROTOCOL_VERSION) return false;
  if (packet.sourceNode != static_cast<uint8_t>(RadioNode::NodeV1)) return false;
  return packet.packetType >= static_cast<uint8_t>(RadioPacketType::Heartbeat) &&
         packet.packetType <= static_cast<uint8_t>(RadioPacketType::Acknowledgement);
}

void RadioManager::processCommand(const RadioPacket& packet) {
  const RadioCommand command = static_cast<RadioCommand>(packet.payload0);
  if (command < RadioCommand::Stop || command > RadioCommand::Speed ||
      (packet.sequence == 0 && command != RadioCommand::Stop)) {
    ++snapshot_.invalidPackets;
    return;
  }

  const bool newSequence = packet.sequence != 0 && isNewCommandSequence(packet.sequence);
  if (!newSequence) {
    if (packet.sequence != 0) ++snapshot_.duplicateCommands;
    // STOP remains fail-safe even when repeated or delivered out of order.
    if (command != RadioCommand::Stop) return;
  } else {
    lastCommandSequence_ = packet.sequence;
    hasCommandSequence_ = true;
  }

  // Once STOP is present in this RX batch, do not let a later direction
  // overwrite it before the control layer gets a chance to act.
  if (commandPending_ && pendingCommand_.command == RadioCommand::Stop &&
      command != RadioCommand::Stop) {
    return;
  }

  const uint32_t receivedMs = millis();
  pendingCommand_.command = command;
  pendingCommand_.value = command == RadioCommand::Speed && packet.payload1 > 100
    ? 100
    : packet.payload1;
  pendingCommand_.sequence = packet.sequence;
  pendingCommand_.receivedMs = receivedMs;
  commandPending_ = true;

  ++snapshot_.commandPackets;
  snapshot_.hasLastCommand = true;
  snapshot_.lastCommand = static_cast<uint8_t>(command);
  snapshot_.lastCommandSequence = packet.sequence;
  snapshot_.lastCommandMs = receivedMs;
}

bool RadioManager::isNewCommandSequence(uint16_t sequence) const {
  if (!hasCommandSequence_) return true;
  return static_cast<int16_t>(sequence - lastCommandSequence_) > 0;
}

bool RadioManager::consumeCommand(RadioCommandEvent& event) {
  if (!commandPending_) return false;
  event = pendingCommand_;
  commandPending_ = false;
  return true;
}

void RadioManager::setRemoteControlActive(bool active) {
  snapshot_.remoteControlActive = active;
}

void RadioManager::noteRemoteFailsafe() {
  snapshot_.remoteControlActive = false;
  ++snapshot_.remoteFailsafeCount;
}

const char* RadioManager::commandName(RadioCommand command) {
  switch (command) {
    case RadioCommand::Stop: return "STOP";
    case RadioCommand::Forward: return "FORWARD";
    case RadioCommand::Backward: return "BACKWARD";
    case RadioCommand::Left: return "LEFT";
    case RadioCommand::Right: return "RIGHT";
    case RadioCommand::Speed: return "SPEED";
    case RadioCommand::None: return "NONE";
  }
  return "UNKNOWN";
}

const RadioSnapshot& RadioManager::snapshot() const { return snapshot_; }
const char* RadioManager::lastCommandName() const {
  return commandName(static_cast<RadioCommand>(snapshot_.lastCommand));
}
const char* RadioManager::hardwareStateName() const {
  if (!RobotConfig::ENABLE_NRF24) return "DISABLED";
  return snapshot_.initialized && snapshot_.chipDetected ? "READY" : "ERROR";
}
const char* RadioManager::peerStateName() const {
  if (!snapshot_.peerEverSeen) return "UNSEEN";
  return millis() - snapshot_.lastPeerSeenMs <= RobotConfig::NRF_PEER_STALE_MS ? "ONLINE" : "STALE";
}
const char* RadioManager::communicationStateName() const {
  if (!RobotConfig::ENABLE_NRF24) return "DISABLED";
  if (!snapshot_.initialized || !snapshot_.chipDetected) return "ERROR";
  if (!snapshot_.peerEverSeen ||
      millis() - snapshot_.lastPeerSeenMs > RobotConfig::NRF_PEER_STALE_MS) {
    return "PEER_UNSEEN";
  }
  return "PEER_SEEN";
}
const char* RadioManager::dataRateName() const { return "250KBPS"; }
const char* RadioManager::paLevelName() const { return "LOW"; }
