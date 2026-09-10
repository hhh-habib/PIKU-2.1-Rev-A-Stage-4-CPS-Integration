# PIKU 2.1 Rev A Stage 4 — Architecture Diagrams

These diagrams summarize the implemented repository and its place in the wider
research platform. Solid lines show primary/direct relationships. Dashed lines
show fallback, secondary, or future relationships.

## A. Internal software architecture

`main.cpp` constructs the subsystem objects, owns startup and the cooperative
service loop, and applies mode transitions.

```mermaid
flowchart TD
    Main[main.cpp<br/>startup and cooperative scheduler]
    Sensors[SensorManager]
    Safety[SafetyManager]
    Navigation[NavigationManager]
    Motors[MotorController]
    Commands[DriveCommandHandler]
    Servo[ServoScanner]
    IMU[ImuManager]
    Web[WebDashboard]
    Server[PriorityWebServer]
    Assets[WebDashboardAssets]
    Registrar[CoordinatorRegistrar]
    Publisher[DashboardPublisher]
    Radio[RadioManager]
    Display[DisplayManager]
    Buzzer[BuzzerManager<br/>no production buzzer installed]
    WiFi[WiFiConfig<br/>network policy constants]

    Main --> Sensors
    Main --> Safety
    Main --> Navigation
    Main --> Commands
    Main --> Motors
    Main --> Web
    Main --> Publisher
    Main --> Radio
    Main --> Display
    Main --> Buzzer
    Sensors --> Safety
    Sensors --> Navigation
    IMU --> Navigation
    Servo --> Navigation
    Safety --> Navigation
    Commands --> Motors
    Navigation --> Motors
    Assets --> Web
    Server --> Web
    WiFi --> Web
    Registrar --> Web
    Publisher --> Web
    Publisher --> Display
```

The arrows show ownership or data use, not separate operating-system processes.
The coordinator registrar is the notable dedicated low-priority background
task; most robot work is cooperatively serviced.

## B. Runtime control and data flow

```mermaid
flowchart LR
    Physical[Physical environment] --> SensorHW[IR + HC-SR04 + MQ-2<br/>flame + DHT22 + MPU6050]
    SensorHW --> Snapshot[Qualified sensor and IMU state]
    Snapshot --> Safety[Safety classification<br/>and motion permission]
    Snapshot --> Auto[AUTO navigation state machine]

    Browser[Browser dashboard] -->|mode, speed, command, Wi-Fi| Web[WebDashboard]
    Web --> Handler[DriveCommandHandler]
    Handler --> Manual[MANUAL intended motion]
    Auto --> AutoMove[AUTO intended motion]

    Safety -->|override or STOP| Gate{Motion allowed}
    Manual --> Gate
    AutoMove --> Gate
    Gate -->|yes| Motors[MotorController]
    Gate -->|no| Stop[STOP motors]

    Snapshot --> Publisher[DashboardPublisher]
    Safety --> Publisher
    Auto --> Publisher
    Motors --> Publisher
    Publisher -->|JSON data| Web
    Web -->|live telemetry| Browser
    Publisher --> Display[DisplayManager]

    STA[Wi-Fi STA connected] --> Registrar[CoordinatorRegistrar]
    Registrar -->|periodic registration| Node[CPS Node V1]
    Node -.->|exact-origin browser access| Web
    Radio[RadioManager<br/>secondary nRF24] -.->|queued MANUAL command| Web
```

Safety does not merely change a dashboard label. Critical safety can stop the
motors and clear pending movement. STOP and mode changes also stop motion before
normal background work continues.

## C. Full CPS system architecture

```mermaid
flowchart TB
    Operator[Browser on phone or laptop]
    Network[Local hotspot or router<br/>Wi-Fi primary network]
    Node[CPS Node V1 Stage 4<br/>fixed sensing + coordinator + CPS dashboard]
    P21[PIKU 2.1 Rev A Stage 4<br/>advanced mobile CPS robot]
    P201[PIKU V2.0.1 Stage 3<br/>additional mobile CPS robot]

    Operator -->|open CPS or robot dashboard| Network
    Network <-->|Wi-Fi and HTTP| Node
    Network <-->|Wi-Fi and HTTP primary| P21
    Network <-->|Wi-Fi and HTTP primary| P201
    P21 -->|peer registration + telemetry endpoint| Node
    P201 -->|peer registration + telemetry endpoint| Node

    Operator -.->|direct SoftAP fallback<br/>192.168.4.1| P21
    Operator -.->|direct robot SoftAP fallback| P201
    Node <-.->|secondary nRF24<br/>no automatic failover claim| P21
```

Node V1 provides shared visibility and coordination, but both mobile robots
retain local control and safety. The latest PIKU V2.0.1 Stage 3 record reports
functional three-node validation on a shared hotspot. That is a qualitative
prototype result, not instrumented latency, RF, or reliability data.

## D. Repository relationship map

```mermaid
flowchart LR
    Standalone[PIKU 2.1 Rev A<br/>Advanced Firmware]
    ThisRepo[PIKU 2.1 Rev A<br/>Stage 4 CPS Integration]
    NodeRepo[CPS Node V1 Stage 4<br/>Coordinator Integration]
    P201Repo[PIKU V2.0.1 Stage 3<br/>CPS Integration]

    Standalone -->|robot-behavior foundation| ThisRepo
    ThisRepo <-->|registers with and controlled from| NodeRepo
    P201Repo <-->|registers with and controlled from| NodeRepo
    ThisRepo <-->|peer mobile agents| P201Repo
```

| Repository | What it represents |
| --- | --- |
| [PIKU 2.1 Rev A Advanced Firmware](https://github.com/hhh-habib/PIKU-2.1-Rev-A-Advanced-Firmware) | Frozen standalone PIKU 2.1 robot-behavior foundation. |
| [PIKU 2.1 Rev A Stage 4 CPS Integration](https://github.com/hhh-habib/PIKU-2.1-Rev-A-Stage-4-CPS-Integration) | This repository: PIKU 2.1 plus Stage 4 Wi-Fi-first CPS integration. |
| [CPS Node V1 Stage 4 Coordinator Integration](https://github.com/hhh-habib/CPS-Node-V1-Stage-4-Coordinator-Integration) | Fixed sensing node, peer coordinator, and centralized `/cps` dashboard. |
| [PIKU V2.0.1 Stage 3 CPS Integration](https://github.com/hhh-habib/PIKU-V2.0.1-Stage-3-CPS-Integration) | Additional mobile CPS robot and its Node V1 compatibility layer. |

## E. Roadmap diagram

The labels describe research state, not product maturity:

- **Implemented:** firmware or hardware stage exists.
- **Integrated:** the stage has reported functional integration evidence.
- **Planned:** later research direction; not a current capability claim.

```mermaid
flowchart LR
    V1[PIKU V1<br/>IMPLEMENTED - historical]
    V20[PIKU V2.0<br/>IMPLEMENTED - historical]
    V201[PIKU V2.0.1<br/>IMPLEMENTED]
    V21[PIKU 2.1 Rev A standalone<br/>IMPLEMENTED + reported validated]
    P21S4[PIKU 2.1 Rev A Stage 4<br/>IMPLEMENTED + INTEGRATED]
    Node[CPS Node V1 Stage 4<br/>IMPLEMENTED + INTEGRATED]
    Platform[Full multi-node CPS platform<br/>INTEGRATED - reported functional validation]
    Future[Later CPS and robotics stages<br/>PLANNED]

    V1 --> V20 --> V201 --> V21 --> P21S4
    V201 --> Platform
    P21S4 --> Platform
    Node --> Platform
    Platform -.-> Future
```

Later research may explore localization, mapping, edge intelligence, ROS 2, and
more advanced coordination. Those directions are not implemented by this
repository unless a later source and evidence record explicitly says so.
