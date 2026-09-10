# Stage 4A nRF24 remote movement receiver

> Historical record: this documents the pre-Wi-Fi-first Stage 4A baseline and its
> build. The packet/command contract remains preserved, but current heartbeat and
> retry scheduling is superseded by [STAGE4_WIFI_PRIMARY_SYNC.md](STAGE4_WIFI_PRIMARY_SYNC.md).

## Scope and evidence boundary

This Stage 4A integration extends the existing nRF24 protocol and the proven Manual command path. It does not change the radio addresses or RF settings, Wi-Fi behavior, sensor thresholds, navigation mechanics, motor pins, or PWM calibration. Verification is by static code-path review and a clean PlatformIO build only. No firmware was uploaded and no physical radio or motion test is claimed.

## Preserved radio configuration

- CE GPIO14, CSN GPIO15, SCK GPIO12, MOSI GPIO11, MISO GPIO13
- channel 76, 250 kbps, CRC16, auto ACK, retries 5/8, `RF24_PA_LOW`
- five-byte Node address `NV101` and PIKU address `P21RA`
- dynamic payloads with the existing fixed 12-byte application packet
- protocol version 1

PIKU writes heartbeat packets to `NV101` and listens for Node V1 packets on `P21RA` (reading pipe 1). Each heartbeat transmission still calls `stopListening()`, performs the existing bounded write, and immediately calls `startListening()` afterward. If a command is received, application handling is allowed to run before a due heartbeat TX so STOP and movement intake are not delayed by the TX retry window.

## Twelve-byte packet layout

All multi-byte integer fields use little-endian byte order, matching the ESP32 packed structure.

| Offset | Size | Field | Command packet use |
| ---: | ---: | --- | --- |
| 0 | 1 | `protocolVersion` | `1` |
| 1 | 1 | `packetType` | `3` (`Command`) |
| 2 | 1 | `sourceNode` | `1` (`NodeV1`) |
| 3 | 1 | `flags` | `0` for Stage 4A |
| 4 | 2 | `sequence` | Monotonically increasing nonzero `uint16_t` |
| 6 | 1 | `payload0` | command opcode |
| 7 | 1 | `payload1` | SPEED percentage; otherwise `0` |
| 8 | 4 | `uptimeMs` | Node V1 sender uptime in milliseconds |

The heartbeat layout is byte-for-byte preserved: type is `1`, source is `2`, byte 6 remains the environmental alarm mask, byte 7 remains zero, and bytes 8-11 remain PIKU uptime. Alarm-mask bits remain flame `0x01`, high-risk gas `0x02`, and critical temperature `0x04`.

### Command opcodes

| Opcode | Command | `payload1` |
| ---: | --- | --- |
| 1 | STOP | `0` |
| 2 | FORWARD | `0` |
| 3 | BACKWARD | `0` |
| 4 | LEFT | `0` |
| 5 | RIGHT | `0` |
| 6 | SPEED | requested user percentage `0..100`; receiver clamps larger bytes to `100` |

## Ordering, mode, and safety behavior

Non-STOP command packets require a nonzero sequence newer than the last accepted command sequence. Comparison is wrap-safe over the normal half-range of `uint16_t`. Duplicate and stale non-STOP packets are counted and rejected, so they do not renew the movement lease. A sender uptime retreat greater than 10 seconds is treated as a Node restart and rearms sequence acceptance. STOP remains accepted even if duplicate, stale, or sequence zero, and a queued STOP cannot be overwritten by a later direction in the same receive batch.

FORWARD, BACKWARD, LEFT, and RIGHT are accepted for execution only while PIKU is already in MANUAL. They never change the current mode. SPEED is likewise ignored in AUTO so it cannot alter an active autonomous run. STOP is accepted in MANUAL or AUTO; in AUTO it stops the motors immediately and then enters the existing `NavigationManager` operator-stop latch.

In MANUAL, radio directions enter the same pending-command slot used by the dashboard. Existing recenter-before-drive handling, command freshness checks, `SafetyManager` blocking, Manual forward ultrasonic/IR guards, turn-mode selection, `DriveCommandHandler`, and `MotorController` therefore remain authoritative. `RadioManager` never writes motor pins.

## Remote movement lease

Each newly sequenced FORWARD, BACKWARD, LEFT, or RIGHT packet starts or renews a 750 ms remote movement lease. SPEED, heartbeat, status, acknowledgement, invalid packets, and duplicate direction packets do not renew it. On expiry, firmware clears the pending command, stops through `MotorController`, records `RADIO_FAILSAFE_STOP`, and increments the radio failsafe counter. The check is cooperative and uses rollover-safe `millis()` subtraction without delay.

A fresh dashboard movement or STOP command takes ownership from the radio lease and continues under the pre-existing 750 ms dashboard deadman. Switching mode or entering a critical safety stop also clears remote-control activity.

## Diagnostics

The existing `/data` response now includes these fields inside `radio` without changing dashboard layout:

- `invalid_packets`
- `command_packets`
- `duplicate_commands`
- `last_command`
- `last_command_sequence`
- `last_command_age_ms`
- `remote_control_active`
- `remote_failsafe_count`

Existing radio hardware, peer, TX/RX count, and TX/RX age fields remain present.

## CPS Node V1 sender contract

Node V1 must preserve the RF configuration and addresses above, enable dynamic payloads, send exactly 12 bytes to `P21RA`, and identify itself with `sourceNode=1`. Each non-STOP command must carry a newer nonzero 16-bit sequence and current Node uptime. A held movement should be refreshed comfortably inside 750 ms; 250 ms is the recommended cadence. Every refresh must use a new sequence. SPEED uses its own sequence but does not refresh movement, so a held direction still needs direction packets after a speed change. Send STOP on release and on controller-side error or shutdown; repeating STOP is safe.

## Build verification

On 2026-09-08, `pio run --target clean` completed successfully and was followed by a full `pio run` for `esp32-s3-n16r8`.

- Result: PASS; no compiler warnings were emitted.
- RAM: 52,228 / 327,680 bytes (15.9%).
- Flash: 973,045 / 6,553,600 bytes (14.8%).
- Build-only integration: no upload or physical validation was performed.

The clean action reported a post-success PlatformIO telemetry-cache permission traceback outside the project. The clean target itself returned exit code 0, and the subsequent from-clean compilation and link completed successfully.
