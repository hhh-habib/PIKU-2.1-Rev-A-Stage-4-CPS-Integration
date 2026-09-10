# PIKU 2.1 Rev A Stage 4 — Software Algorithms

## What this file is

This is a plain-language algorithm guide to the firmware implemented in this
repository. It explains how the Stage 4 PIKU 2.1 Rev A robot starts, senses,
moves, protects itself, serves its dashboard, joins Wi-Fi, and registers with
CPS Node V1. It is a study guide, not a replacement for the source code or the
validation records.

## Current role in the research platform

- **PIKU 2.1 Rev A Stage 4** is the advanced mobile CPS robot implemented by
  this repository.
- **CPS Node V1 Stage 4** is the fixed sensing, control, and coordinator node.
- **PIKU V2.0.1 Stage 3** is an additional mobile CPS robot with its own
  integration firmware.
- **This repository** contains only the Stage 4 connected firmware for PIKU
  2.1 Rev A. The frozen standalone firmware is in a separate advanced-firmware
  repository.

Each robot keeps local sensing, safety, MANUAL control, AUTO navigation, and a
direct dashboard. The coordinator adds shared visibility and control; it does
not become the robot's motor controller.

## Algorithm 1: Boot / startup sequence

The startup order puts the robot into a safe state before communication begins.

1. Start serial diagnostics and print the firmware identity.
2. Initialize `MotorController` first. Set direction pins inactive, set PWM
   duty to zero, and record the motor state as `STOP`.
3. Initialize the buzzer abstraction, sensors, and `SafetyManager`. This
   configuration has no production buzzer, so safety does not depend on sound.
4. Center the ultrasonic servo, wait cooperatively for it to settle, and detach
   it.
5. Start I2C and initialize the MPU6050 through `ImuManager`.
6. Start SPI, initialize the OLED through `DisplayManager`, and initialize the
   secondary nRF24 path through `RadioManager`.
7. Fill the initial dashboard model: MANUAL, PIVOT turns, default speed,
   safe/clear status, and stopped motors.
8. Start `WebDashboard`. Its HTTP server and SoftAP always start. If a
   validated last-known-good (LKG) STA profile exists, STA association also
   starts; otherwise boot stays AP-only.
9. Start the optional low-priority `CoordinatorRegistrar` worker. Sensor,
   safety, control, radio, display, and telemetry work remains cooperatively
   scheduled by the main service loop.
10. Publish initial state and remain stopped in MANUAL until a valid command.

Networking can take time or fail, but the motors have already been initialized
to `STOP`.

## Algorithm 2: Manual control logic

MANUAL accepts `FORWARD`, `BACKWARD`, `LEFT`, `RIGHT`, and `STOP`, plus a
speed percentage. LEFT and RIGHT use the selected PIVOT or SPIN turn style.

1. Dashboard commands carry increasing sequence numbers. Firmware rejects an
   older delayed movement command after a newer command is accepted.
2. `STOP` has priority. It is applied in the command callback and checked
   again before slower sensor, display, telemetry, or radio work.
3. Before movement, control-critical sensors and safety state are refreshed.
4. Critical gas, flame, or temperature blocks non-STOP motion. Close or
   faulted front ultrasonic evidence, or both IR zones, blocks forward motion.
   A single side IR zone informs avoidance but does not block every direction.
5. `DriveCommandHandler` maps an accepted direction to `MotorController`.
6. A held dashboard direction must be refreshed. If refresh stops for 750 ms,
   the MANUAL deadman lease expires and the robot stops.
7. A remote nRF movement command has its own 750 ms lease.

The operator can point the ultrasonic head left, front, or right while stopped.
Before later driving, firmware recenters it and obtains fresh front evidence.

## Algorithm 3: Autonomous navigation logic

AUTO mode is a cooperative state machine, not one long blocking routine.

1. Center the sensor head, allow it to settle, and request a fresh front range.
2. If the path is clear, move forward in bounded steps while continuing to
   service HTTP, safety, sensors, and STOP.
3. Give confirmed IR zones priority. Left IR evidence prefers a right escape;
   right IR evidence prefers a left escape; both IR zones use the conservative
   recovery path.
4. For an obstacle, stop, reverse when the recovery state requires it, and
   settle before scanning.
5. Scan the robot's left, front, and right views at physical servo positions
   170°, 90°, and 10°. Collect three ultrasonic readings per direction and
   classify the samples instead of trusting one isolated echo.
6. Select an eligible clearer side. IR evidence influences the preferred
   direction; otherwise the aggregated side clearances are compared.
7. Perform a configured 35° relative spin. MPU6050 gyro integration assists
   the turn when healthy; a bounded timed fallback and hard timeout prevent an
   unlimited spin.
8. Stop, settle, and obtain fresh obstacle evidence before moving forward.
9. If no route is safe, remain stopped for a bounded retry interval and scan
   again instead of permanently latching an ordinary obstacle.

The navigation manager also has conservative stuck suspicion based on forward
time, IMU stillness, and stable front-distance evidence. Safety and an operator
STOP can interrupt every AUTO phase.

## Algorithm 4: Sensor and hazard logic

`SensorManager` builds a qualified snapshot; `SafetyManager` turns that
snapshot into warnings and motion permissions.

- **IR obstacle sensors:** independent left and right low-body zones are
  debounced. They guide AUTO avoidance. Both confirmed zones block MANUAL
  forward motion.
- **HC-SR04 ultrasonic:** provides front range and left/front/right scan data.
  Valid distance, clear-no-echo, sensor-fault, and stale are separate states.
  Close front readings warn or block; faulted/stale front evidence is handled
  conservatively.
- **MQ-2 gas/smoke sensor:** readings are filtered, warmed up, and classified as
  relative low, elevated, or high values. They are not ppm measurements.
- **Flame input:** the digital optical input uses persistence filtering. It is
  prototype detection, not certified fire detection.
- **DHT22:** temperature and humidity include validity and age information.
  Temperature can raise warning and critical states; humidity is telemetry and
  does not independently stop the robot.

Warnings are published to the dashboard and OLED. Elevated gas, temperature
warning, ultrasonic problems, and near obstacles produce caution/hazard
indication. Confirmed high gas, flame, or critical temperature produces a
critical safety stop. Gas and flame can enter AUTO recovery after remaining
clear continuously for two seconds and completing a fresh scan. Critical
temperature requires explicit mode re-arming after it clears.

## Algorithm 5: Dashboard and telemetry logic

`WebDashboard` serves HTML, CSS, JavaScript, API routes, and control requests
directly from the ESP32. It is the main operator interface whether the browser
uses the robot SoftAP or its STA address.

The service loop builds telemetry from sensors, safety, navigation, motors,
Wi-Fi, nRF24, IMU, display, memory, reset reason, and control timing. Normal
publication is limited to approximately one update every 250 ms, with immediate
updates for important state changes.

The browser polls `/data` without overlapping requests. It labels recent data
`LIVE`, data older than its freshness threshold `STALE`, and extended request
failure `OFFLINE`. These labels describe dashboard freshness; they are not a
measured network-latency result.

The page shows mode, speed, motor state, sensor values and ages, safety reason,
alarms/warnings, AUTO decisions, Wi-Fi state, and radio health. It also provides
mode, movement, speed, sensor-head, alarm, and Wi-Fi controls.

## Algorithm 6: Wi-Fi / networking logic

The robot keeps direct standalone access even when no external network exists.

1. Start the SoftAP and dashboard at `http://192.168.4.1` on every boot.
2. If no validated LKG STA profile exists, use true AP-only mode. Firmware does
   not automatically try an unvalidated compiled profile.
3. If an LKG profile exists, keep SoftAP active and attempt STA association.
4. Treat submitted credentials as a RAM candidate. Save them as the LKG only
   after a continuous successful connection for the confirmation period.
5. If the candidate fails, restore the earlier LKG. If none exists, return to
   AP-only mode.
6. `Forget Wi-Fi` removes saved credentials and their validation flag, cancels
   STA/reconnect state, and returns to AP-only. Provisioning changes are allowed
   only while stopped in MANUAL.
7. The explicit `IUB-IRCPS` profile uses historical static address
   `192.168.10.22` with coordinator/gateway `192.168.10.1`.
8. Every other router or phone hotspot uses DHCP.

When STA is connected, the robot advertises `piku21.local` when mDNS is
available. Direct IP access remains authoritative.

## Algorithm 7: Node V1 coordinator registration logic

While STA is connected, `CoordinatorRegistrar` attempts registration every
eight seconds in a low-priority task on ESP32 core 0. It uses bounded discovery,
TCP-connect, and HTTP-response waits so coordinator failure does not own the
robot control loop.

Coordinator discovery uses these implemented paths:

- on `IUB-IRCPS`, use fixed coordinator address `192.168.10.1`;
- on other networks, use an optional build-time private IPv4 address when one
  is configured;
- otherwise, resolve `node-v1.local` with bounded mDNS lookup.

The robot posts its stable node identity, schema version, capabilities, and
uptime to Node V1's peer-registration endpoint. This lets the coordinator learn
the endpoint and show robot identity/health in the `/cps` interface.

For coordinator browser access, API CORS is bounded to exact known origins: the
legacy Node V1 origin, `node-v1.local`, or the exact private IP confirmed by a
successful registration. Control routes do not use a wildcard origin. Failure
to discover or register does not change SoftAP, MANUAL, AUTO, safety, or direct
dashboard control.

## Algorithm 8: nRF coexistence / secondary link concept

Wi-Fi/HTTP is the primary dashboard, telemetry, control, and CPS path in this
workflow. `RadioManager` preserves a compatible, low-duty nRF24 secondary path
with bounded polling, heartbeat scheduling, sequencing, STOP, and its own
movement lease.

Radio work is deferred around higher-priority HTTP and active-driving work. The
firmware can accept defined nRF commands in MANUAL, but it does **not** implement
or claim automatic Wi-Fi-to-nRF failover. Final nRF operation with the
coordinator remains a separate physical-validation boundary.

## Algorithm 9: Failsafe / recovery behavior

- `STOP` is applied ahead of normal work.
- Mode changes stop the motors before entering the new mode.
- Lost MANUAL or nRF movement refresh stops the robot after 750 ms.
- Critical environmental safety overrides movement in either drive mode.
- Front obstacle or invalid-range evidence blocks unsafe forward motion.
- AUTO interruptions stop, settle, re-scan, and revalidate before resuming.
- A missing coordinator leaves the local dashboard and robot logic usable.
- Failed Wi-Fi provisioning restores an LKG or returns to SoftAP-only access.

The robot therefore remains independently controllable through its own SoftAP;
Node V1 improves coordination but is not required for local operation.

## Simplified pseudocode

### Startup

```text
start serial
initialize motors -> STOP
initialize sensors and safety
center servo; initialize IMU, display, and secondary radio
start SoftAP and HTTP dashboard
if validated LKG exists: begin STA connection
start optional coordinator-registration worker
set MANUAL + STOP
repeat service loop
```

### MANUAL mode

```text
service STOP first
refresh control sensors and safety
if movement lease expired: STOP
if critical safety blocks command: STOP
if FORWARD evidence is unsafe or invalid: STOP
otherwise apply FORWARD / BACKWARD / LEFT / RIGHT / STOP
publish applied state and continue safety checks
```

### AUTO mode

```text
if operator STOP or critical hazard: STOP
else center and sample front
if clear: move forward in bounded steps
if obstacle: STOP -> optional reverse -> scan left/front/right
choose an eligible path
if path exists: bounded relative turn -> STOP -> revalidate front
else: wait stopped -> retry scan
```

### Coordinator registration

```text
while STA is connected, every 8 seconds:
    if IUB-IRCPS: coordinator = 192.168.10.1
    else if private fallback is configured: coordinator = fallback
    else: coordinator = bounded lookup of node-v1.local
    if a private coordinator address is found:
        POST robot identity and capabilities
        if HTTP 200: remember exact coordinator IP for bounded CORS
on any failure: leave standalone robot operation unchanged
```

## Implemented vs planned

| Implemented now in this repository | Planned / later research direction |
| --- | --- |
| Local MANUAL and AUTO drive modes | More advanced multi-agent task allocation |
| STOP priority and 750 ms movement leases | Automatic transport switching or seamless nRF failover |
| IR, ultrasonic, DHT22, MQ-2, flame, and IMU processing | SLAM, maps, absolute localization, and odometry |
| Local safety interlocks and bounded AUTO recovery | Autonomous swarm behavior |
| Dashboard, JSON telemetry, SoftAP, STA, LKG, static lab IP, and DHCP | Cloud control or cloud telemetry services |
| Periodic Node V1 registration and exact-origin CORS | Production/certified fire, gas, or life-safety operation |
| Preserved low-duty nRF24 secondary protocol | Instrumented latency, RF-range, battery-life, reliability, and turn-accuracy claims |

This repository has reported qualitative physical validation for its documented
standalone and Node V1/PIKU 2.1 workflows. The related PIKU V2.0.1 Stage 3
repository records later reported full three-node functional validation.
Neither record is an instrumented performance measurement.

## Final summary

This firmware keeps PIKU 2.1 independently usable while adding bounded CPS
connectivity. It starts stopped, senses its surroundings, supports supervised
MANUAL driving and local AUTO avoidance, applies safety before motion, serves a
direct dashboard, joins validated Wi-Fi networks, and registers with Node V1
without making the coordinator a requirement for robot operation.
