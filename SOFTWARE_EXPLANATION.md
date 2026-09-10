# PIKU 2.1 Rev A Stage 4 — Software Explanation

## What Stage 4 means

PIKU 2.1 Rev A is a mobile research robot. The standalone firmware established
the robot's sensing, safety, MANUAL driving, and autonomous-navigation behavior.
Stage 4 keeps that robot intelligence and adds the communication architecture
needed for PIKU to operate as a mobile agent in a larger cyber-physical system.

The normal communication path is Wi-Fi/HTTP. A browser can open the robot's
dashboard directly, and a future finalized CPS Node V1 coordinator can use the
same API and telemetry. The nRF24 radio is retained as a secondary experimental
machine-to-machine path; it does not have equal priority with Wi-Fi.

## How main.cpp coordinates the robot

src/main.cpp creates the major subsystem objects, initializes hardware in a
safe order, and runs the cooperative service loop. Motors are initialized
stopped. Each loop gives urgent work—especially HTTP, STOP, and safety—priority
over display refreshes, serial diagnostics, and low-duty radio traffic.

The main loop does not replace the subsystem classes. It connects them:

1. WebDashboard receives commands and serves current telemetry.
2. SensorManager updates physical observations.
3. SafetyManager converts those observations into motion permissions and hazards.
4. MANUAL logic or NavigationManager chooses the intended movement.
5. MotorController applies only a permitted movement.
6. DashboardPublisher and DisplayManager publish the resulting state.
7. RadioManager performs bounded secondary communication when scheduling permits.

## Sensor flow

SensorManager acquires a coherent snapshot containing:

- HC-SR04 distance and validity state
- left and right reflective IR obstacle inputs
- DHT22 temperature and humidity with age/error information
- filtered MQ-2 relative gas/smoke response
- digital flame-module state with persistence filtering

ImuManager separately supplies MPU6050 acceleration, angular velocity, tilt,
sample age, and short-term relative rotation information.

The MPU6050 is not a compass and does not provide absolute heading or
localization. MQ-2 values are qualitative/relative rather than ppm. The flame
module is prototype optical detection, and reflective IR behavior depends on
the target surface and module adjustment.

## Safety flow

SafetyManager receives the current sensor snapshot and classifies safe,
caution, warning, near-obstacle, and critical conditions. A critical condition
can stop and block movement independently of the dashboard presentation.

Safety truth remains separate from sound or display state. This Stage 4
configuration has no production buzzer installed, but hazard classification,
motor blocking, dashboard warnings, and OLED status remain active.

## MANUAL control

MANUAL mode accepts forward, backward, left, right, STOP, and speed commands.
The dashboard assigns increasing sequence numbers. Firmware rejects an older
delayed direction after a newer command, while STOP remains fail-safe.

A held movement must be refreshed. If communication disappears for 750 ms, the
movement lease expires and the motors stop. Forward motion is also checked
against current IR, ultrasonic, and central safety state.

The operator can point the sensor head left, front, or right while stopped.
The firmware recenters and obtains fresh front evidence before resuming a
preserved forward request.

## AUTO navigation

AUTO mode repeatedly evaluates current obstacle evidence. When the path is
clear, the robot advances in bounded cooperative steps. When blocked, it stops,
reverses when appropriate, settles, and scans:

- 170 degrees for the robot's left
- 90 degrees for front
- 10 degrees for the robot's right

Each direction uses three samples so a route decision is not based on a single
isolated distance. LEFT IR evidence prefers a right escape, RIGHT IR prefers a
left escape, and both IR inputs trigger a more conservative reverse/scan path.
IR and ultrasonic evidence remain independent.

After selecting a path, the robot performs a configured 35-degree relative
spin. MPU6050 gyro integration assists this short turn; a bounded timed fallback
prevents an IMU problem from creating an unlimited spin. Fresh IR and
ultrasonic evidence is checked after the turn.

If every route remains blocked, AUTO waits and rescans rather than latching an
ordinary obstacle forever. Conservative stuck suspicion combines forward time,
IMU stillness, and stable front geometry.

For an eligible environmental hazard, the robot stays stopped until the
condition has remained clear continuously for two seconds. It then performs a
fresh scan before resuming AUTO. A recurring hazard resets the clear interval.

## CPS role

Stage 4 does not add a third drive mode named CPS. MANUAL and AUTO are still the
only local drive modes. CPS describes how the robot exposes control, telemetry,
identity, health, and secondary-radio compatibility to the larger research
system.

Wi-Fi HTTP is intended for normal dashboard use, telemetry, MANUAL commands,
and future centralized coordination. Full final CPS Node V1 integration,
dynamic peer registration/CORS additions, complete shared-router three-node
operation, and final coordinator-to-robot nRF validation remain future work.

## Wi-Fi, SoftAP, and STA

SoftAP is the independent recovery/control path at:

    http://192.168.4.1

If no validated last-known-good network exists, the ESP32 uses true AP-only
mode. It does not repeatedly try the compiled IUB-IRCPS profile in the
background.

When the operator explicitly submits a network or phone-hotspot network, those
credentials are only a candidate in RAM. SoftAP stays available while STA
connects. The candidate must remain successfully associated for the short
confirmation interval before it is saved as the new LKG.

If a candidate fails, the previous LKG is restored. If none exists, the ESP32
returns to AP-only. Forget Wi-Fi removes the saved profile and reconnect state,
and AP-only behavior survives reboot.

The explicit legacy IUB-IRCPS profile keeps static address 192.168.10.22.
Every other network uses DHCP. A connected STA advertises piku21.local when the
client supports mDNS, but direct IP access remains available.

## Dashboard and HTTP

WebDashboard serves compiled HTML, CSS, and JavaScript from the ESP32. The page
shows sensors, navigation, safety, Wi-Fi, radio, memory, and communication
health. It also provides mode, movement, speed, alarm, sensor-head, and Wi-Fi
provisioning controls.

PriorityWebServer places limits on parsing and client time. TCP no-delay,
non-overlapping telemetry requests, command coalescing, sequence handling, and
STOP priority keep the control path predictable without claiming measured
latency.

Important API routes include /ping, /data, /mode, /cmd, and /speed. Existing
legacy aliases are retained for compatibility.

## Secondary nRF24 communication

RadioManager preserves the 12-byte protocol-version-1 packet format, addresses,
channel 76, 250 kbps rate, CRC, acknowledgement behavior, sequence rules,
command opcodes, STOP behavior, and 750 ms remote movement lease.

The radio is deliberately low duty:

- bounded receive polling
- five-second heartbeat after a peer is seen
- thirty-second unseen/failure backoff
- reduced hardware retry count
- periodic transmission deferred during motion, AUTO, or active HTTP control

nRF24 is secondary and experimental. Its final physical operation with the
completed CPS Node V1 coordinator is not claimed by this repository.

## Project structure

- include/ contains interfaces, configuration constants, pin authority, and
  the private SoftAP credential header.
- src/ contains the firmware implementation and embedded dashboard assets.
- tests/ contains repeatable static Wi-Fi, dashboard, route, STOP, and radio checks.
- docs/ contains engineering history and physical-validation boundaries.
- platformio.ini defines the ESP32-S3 N16R8 build and pinned dependencies.
- README.md is the concise GitHub-facing project overview.

## Building

Install PlatformIO and run from the repository root:

    pio run -t clean
    pio run

Run the static checks with:

    python -m unittest discover -s tests -p test_*.py -v

A successful build verifies source and dependency compatibility. It does not by
itself prove physical behavior or quantitative latency.

## In simple words

Stage 4 is the embedded brain of PIKU 2.1 plus its CPS communication layer. It
lets the robot sense, stop safely, drive under supervision, navigate around
obstacles, expose a browser dashboard, recover through its own SoftAP, join a
router or hotspot, and participate in future multi-node coordination over
Wi-Fi while keeping nRF24 as a secondary research channel.

## Author

Md Habibur Rahman Habib

Research Assistant
First Author and Chief Robotics Engineer

PIKU is being developed as an Intelligent Robotics and Cyber-Physical Systems
research platform.
