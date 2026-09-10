# PIKU 2.1 Rev A — Stage 4 CPS Integration

This repository contains the Stage 4 CPS-integrated firmware of PIKU 2.1 Rev A.
It builds on the validated standalone PIKU 2.1 Rev A robot and prepares it to
operate as a Wi-Fi-first mobile agent within the IUB-IRCPS multi-node system
alongside CPS Node V1 and PIKU 2.0.1.

## Study this repository

- [Software explanation](SOFTWARE_EXPLANATION.md) — a beginner-friendly tour
  of the main firmware subsystems and behavior.
- [Software algorithms](SOFTWARE_ALGORITHMS.md) — step-by-step plain-language
  logic for startup, MANUAL, AUTO, safety, networking, and coordinator
  registration.
- [Architecture diagrams](ARCHITECTURE_DIAGRAM.md) — Mermaid maps of the code,
  runtime data flow, related repositories, full CPS platform, and roadmap.

## What this repository is

Stage 4 combines the physically validated Rev A robot behavior with the
communication contracts needed for cyber-physical-system integration:

- supervised MANUAL driving with command sequencing and a 750 ms movement lease
- autonomous obstacle detection, three-direction scanning, avoidance, and recovery
- environmental sensing and centralized safety interlocks
- an embedded browser dashboard and JSON telemetry
- primary 2.4 GHz Wi-Fi/HTTP control and communication
- permanent SoftAP recovery at http://192.168.4.1
- arbitrary router or phone-hotspot STA operation
- bounded, low-duty nRF24 as a secondary experimental M2M path

This repository records the research lead's physical PASS for PIKU 2.1 with the
final hardened CPS Node V1 coordinator on a shared phone hotspot. The related
PIKU V2.0.1 Stage 3 repository records the subsequent reported full three-node
functional validation. These are qualitative prototype results, not
instrumented latency or reliability measurements.

## Operating modes

1. **Standalone mobile robot:** PIKU boots and operates through its own SoftAP,
   optional STA address, and embedded dashboard. MANUAL, AUTO, sensing, STOP,
   and local safety remain independent of Node V1.
2. **Integrated CPS mobile agent:** while sharing Wi-Fi with CPS Node V1, PIKU
   registers its current endpoint, appears in `/cps`, publishes telemetry, and
   accepts direct browser-to-robot control from the coordinator dashboard.

CPS integration is additive. Node V1 is not required for PIKU 2.1 to boot or
operate.

## How this repo fits into the CPS platform

This repository is the **Stage 4 connected firmware for PIKU 2.1 Rev A**. The
[separate PIKU 2.1 Rev A Advanced Firmware repository](https://github.com/hhh-habib/PIKU-2.1-Rev-A-Advanced-Firmware)
preserves the standalone robot foundation. The
[CPS Node V1 Stage 4 repository](https://github.com/hhh-habib/CPS-Node-V1-Stage-4-Coordinator-Integration)
contains the fixed coordinator and `/cps` dashboard, while the
[PIKU V2.0.1 Stage 3 repository](https://github.com/hhh-habib/PIKU-V2.0.1-Stage-3-CPS-Integration)
contains the additional mobile CPS robot.

Each mobile robot remains directly usable. Shared Wi-Fi and Node V1 add peer
registration, common visibility, and centralized operator access without
moving local motor safety or autonomous navigation into the coordinator.

## Simplified research roadmap

```mermaid
flowchart LR
    A[PIKU V1] --> B[PIKU V2.0] --> C[PIKU V2.0.1]
    C --> D[PIKU 2.1 Rev A<br/>standalone]
    D --> E[PIKU 2.1 Rev A<br/>Stage 4 - this repo]
    C --> F[Multi-node CPS platform]
    E --> F
    G[CPS Node V1 Stage 4] --> F
    F -.-> H[Later research stages<br/>planned]
```

PIKU V1 and V2.0 are historical implemented stages. PIKU V2.0.1 and PIKU 2.1
are implemented mobile robots; this repository and CPS Node V1 provide their
connected integration path. The full three-node platform has a reported
functional prototype validation. Later localization, mapping, edge
intelligence, ROS 2, and advanced coordination remain planned research, not
features claimed here.

The standalone Rev A repository remains the frozen robot-behavior comparison
authority. This repository is its CPS-enabled evolution, not a replacement for
that historical baseline.

## Communication architecture

Primary — 2.4 GHz Wi-Fi/HTTP:

- browser dashboard
- normal telemetry
- MANUAL control
- CPS communication
- centralized Node V1 coordinator integration

Recovery — SoftAP:

- always-available local recovery/control path
- fixed address http://192.168.4.1

Secondary — nRF24:

- preserved experimental M2M secondary transport
- bounded polling and low-duty heartbeat scheduling
- not the primary normal control method
- no automatic Wi-Fi-to-nRF switching is claimed

Safety and STOP remain above every communication task. HTTP is serviced before
lower-priority radio, display, and background work.

## Hardware

- ESP32-S3 DevKitC-1 N16R8 target
- 16 MB flash and 8 MB octal PSRAM configuration
- L298N motor driver with four-wheel chassis
- SG90-class servo carrying an HC-SR04 ultrasonic sensor
- left and right reflective IR obstacle modules
- DHT22 temperature/humidity sensor
- MQ-2 qualitative combustible-gas/smoke sensor
- digital flame module using its comparator output
- MPU6050 accelerometer/gyroscope
- SH1106 SPI OLED
- nRF24L01 radio

No production buzzer is installed in this Stage 4 configuration.

## Authoritative pin mapping

| Function | GPIO |
| --- | ---: |
| MPU6050 I2C SDA / SCL | 1 / 2 |
| MQ-2 analog output | 4 |
| DHT22 data | 5 |
| Flame digital output, active HIGH | 6 |
| Left / right IR | 7 / 8 |
| HC-SR04 trigger / echo | 9 / 10 |
| SPI MOSI / SCK / MISO | 11 / 12 / 13 |
| nRF24 CE / CSN | 14 / 15 |
| OLED CS / DC / RESET | 17 / 47 / 48 |
| Shared motor enable PWM | 18 |
| Servo signal | 21 |
| Right motor IN1 / IN2 | 39 / 40 |
| Left motor IN1 / IN2 | 41 / 42 |

GPIO7 is LEFT IR and GPIO8 is RIGHT IR. An earlier apparent inversion was
caused by physically swapped wires; the wiring was corrected and both inputs
were retested successfully. The software mapping must not be reversed.

## Software architecture

- src/main.cpp owns startup, cooperative scheduling, mode transitions, command
  application, and telemetry coordination.
- SensorManager acquires and qualifies ultrasonic, IR, DHT22, MQ-2, and flame data.
- SafetyManager classifies hazards and blocks unsafe movement.
- MotorController and DriveCommandHandler own motor output and MANUAL dispatch.
- ServoScanner and NavigationManager implement directional scanning and AUTO recovery.
- ImuManager supplies acceleration, gyro motion, tilt, and short-term relative
  rotation assistance.
- WebDashboard, PriorityWebServer, and WebDashboardAssets implement SoftAP/STA,
  HTTP routes, telemetry, bounded parsing, and the embedded interface.
- RadioManager implements the compatible secondary nRF24 packet path.
- DashboardPublisher and DisplayManager synchronize browser, serial, and OLED state.

See the [software explanation](SOFTWARE_EXPLANATION.md),
[algorithm guide](SOFTWARE_ALGORITHMS.md), and
[architecture diagrams](ARCHITECTURE_DIAGRAM.md) for progressively deeper
study.

## MANUAL operation

MANUAL accepts forward, backward, left, right, STOP, and speed commands through
the dashboard/API. Directional requests remain subject to safety checks.
Commands carry increasing sequence numbers so an older delayed direction cannot
replace a newer command. Releasing a control sends STOP, and the 750 ms movement
lease stops the robot if command refreshes disappear.

## AUTO operation

AUTO uses independent IR and ultrasonic evidence, stops for obstacles, reverses
when required, and performs coherent 170° / 90° / 10° three-sample scanning.
It selects a safer path and performs a configured 35° relative turn using
short-term MPU6050 gyro assistance with a bounded timed fallback. It then
rechecks fresh obstacle evidence before advancing.

Blocked paths retry rather than creating a permanent ordinary-obstacle latch.
An eligible environmental hazard must remain clear continuously for two seconds
before a fresh scan and automatic AUTO resumption.

## CPS role

CPS is the robot's communication/integration role, not a third drive mode.
The local drive modes remain MANUAL and AUTO. Stage 4 exposes stable HTTP and
telemetry contracts so CPS Node V1 can coordinate this mobile agent with PIKU
2.0.1. The compatibility patch adds dynamic peer registration and bounded
coordinator-origin CORS. This repository records PIKU 2.1/Node V1 validation;
the later reported complete three-node validation is recorded in the related
PIKU V2.0.1 Stage 3 repository.

The related [CPS Node V1 Stage 4 Coordinator Integration](https://github.com/hhh-habib/CPS-Node-V1-Stage-4-Coordinator-Integration)
repository contains the fixed sensing node, coordinator, and `/cps` host. This
repository contains the autonomous PIKU 2.1 Stage 4 mobile CPS agent.

## Wi-Fi architecture and last-known-good policy

- No validated LKG: true WIFI_AP mode, SoftAP at 192.168.4.1, and no automatic
  IUB-IRCPS association attempts.
- Validated saved profile: SoftAP remains available while STA connects and is
  maintained cooperatively.
- Explicit IUB-IRCPS profile: legacy static STA address 192.168.10.22.
- Any other home/router/hotspot profile: normal DHCP.
- New credentials: RAM candidate, then saved as LKG only after continuous
  successful association for the confirmation interval.
- Failed candidate: restore the previous LKG, or return to AP-only when none exists.
- Forget Wi-Fi: erase saved STA state, cancel candidate/reconnect state, and
  remain AP-only after reboot.

The patched AP-only policy and phone-hotspot/DHCP operation were physically
retested successfully. The earlier periodic LIVE/STALE SoftAP regression was
not observed under the final AP-only policy.

When STA is connected, the service advertises piku21.local where client mDNS is
available. Direct IP access remains authoritative.

PIKU also registers `PIKU_2_1_REV_A` with Node V1 every eight seconds while STA
is connected. `IUB-IRCPS` uses the legacy coordinator at `192.168.10.1`.
Arbitrary routers/hotspots use bounded best-effort `node-v1.local` discovery,
with optional build-time `PIKU_COORDINATOR_IPV4` as the direct-IP fallback when
mDNS is unavailable. Registration runs in a low-priority core-0 task with
bounded discovery, connect, and response waits; failure does not alter Wi-Fi or
standalone operation.

## Dashboard and APIs

The embedded dashboard presents sensor, safety, navigation, Wi-Fi, radio, and
health telemetry while providing MANUAL/AUTO, movement, speed, alarm, and Wi-Fi
provisioning controls.

Core compatibility routes:

- GET /ping
- GET /data
- GET /mode?set=MANUAL or AUTO
- GET /cmd?move=FORWARD, BACKWARD, LEFT, RIGHT, or STOP with seq
- GET /speed?set=0..100

`/data`, `/ping`, `/mode`, `/speed`, and `/cmd` accept bounded CORS from the
legacy Node V1 origin, `node-v1.local`, or the exact Node V1 IP confirmed by a
successful registration. OPTIONS preflight is supported for those routes.
Control routes never emit an unrestricted wildcard origin.

Legacy aliases and additive diagnostic fields remain available.

## Environmental safety

MQ-2 output is relative/qualitative and is not a ppm measurement. The flame
input is prototype digital optical detection and is not certified fire
detection. Reflective IR response depends on surface, angle, distance, and
module adjustment; it is not guaranteed for every dark or black surface.

The MPU6050 is not a compass. It provides acceleration, gyro motion, tilt, and
short-term relative rotation assistance—not absolute heading or localization.

## Physical validation status

The research lead reported a final Stage 4 physical baseline PASS after
repeated/stress operation:

- boot, SoftAP, dashboard stability, and corrected AP-only Wi-Fi policy
- phone-hotspot STA and DHCP
- MANUAL movement, STOP, and speed control
- AUTO navigation and autonomous obstacle recovery
- left IR, right IR, and HC-SR04 obstacle behavior
- sensor and environmental-safety behavior

No numerical latency, RF range, battery-life, or turn-accuracy measurement was
produced. The research lead subsequently reported a physical PASS on the
`realme2pro` shared hotspot for Node V1 registration, `/cps` peer visibility,
telemetry, MANUAL/AUTO control, STOP, direct STA control, continued SoftAP
control, and standalone independence. See the
[Node V1 compatibility physical-validation record](docs/NODE_V1_COMPATIBILITY_PHYSICAL_VALIDATION.md)
and [the earlier Stage 4 physical-validation record](docs/STAGE4_FINAL_PHYSICAL_VALIDATION.md).
The related PIKU V2.0.1 Stage 3 record subsequently reports full three-node
functional validation. That later record remains qualitative and does not add
numerical latency, RF, accuracy, or reliability evidence.

## Limitations

This is a supervised research prototype, not production or certified safety
equipment. It has no SLAM, absolute localization, compass heading, or odometry.
Node V1 registration and dynamic CORS have a reported physical PASS on the
shared hotspot. nRF compatibility remains build/static verified and requires
separate final coordinator validation. Quantitative performance claims require
instrumented testing.

## Build and validation

From the repository root:

    pio run -t clean
    pio run
    python -m unittest discover -s tests -p test_*.py -v

The dependency versions and ESP32-S3 memory configuration are pinned in
platformio.ini. Building does not upload or erase the device.

## Repository structure

- include/ — interfaces, configuration, pin authority, and private runtime secret
- src/ — firmware implementation and embedded dashboard assets
- tests/ — repeatable static policy and compatibility checks
- docs/ — Stage 4 engineering and physical-validation records
- platformio.ini — reproducible PlatformIO environment
- SOFTWARE_EXPLANATION.md — accessible technical walkthrough
- SOFTWARE_ALGORITHMS.md — plain-language implemented algorithm guide
- ARCHITECTURE_DIAGRAM.md — internal, runtime, platform, repository, and roadmap diagrams

This private archival repository intentionally includes include/Secrets.h so an
authorized clone is runnable. Keep the repository private and review/rotate
credentials before any future visibility change.

## Author and research role

Md Habibur Rahman Habib

Research Assistant
First Author and Chief Robotics Engineer

PIKU is being developed as an Intelligent Robotics and Cyber-Physical Systems
research platform.
