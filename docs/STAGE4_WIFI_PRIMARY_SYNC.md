# Stage 4 frozen Rev A synchronization and Wi-Fi-first hardening

## Evidence boundary

This record covers source implementation and static/build verification only. No firmware was uploaded, no flash was erased, and no Stage 4 physical test was performed. The standalone evidence attached to frozen tag `v2.1-revA-final` remains baseline-qualified standalone evidence; it is not Stage 4 validation and is not instrumented latency measurement.

## Baselines

- Stage 4 pre-change baseline commit: `9af6f34`
- Working branch: `stage4-wifi-primary-sync`
- Frozen comparison source: `v2.1-revA-final`
- Frozen commit: `8f6f2dc9a9aa507493003fda701efd953d3b13cd`
- Secret handling: the pre-existing operational `include/Secrets.h` was not opened, copied, printed, or added to the new baseline history.

## Implemented / build verified

The final frozen shared implementations were selectively synchronized for sensor acquisition, safety classification, IMU freshness, navigation, dashboard publishing, HTTP service limits, control scheduling, and browser behavior. Stage 4-specific HTTP compatibility and nRF remote control were retained and merged.

The definitive `pio run -t clean` followed by `pio run` completed for
`esp32-s3-n16r8` with no compiler warnings:

- RAM: 53,804 / 327,680 bytes (16.4%)
- Flash: 1,013,525 / 6,553,600 bytes (15.5%)

Additional verification passed:

- embedded JavaScript syntax parsing with the installed Deno runtime
- dashboard duplicate-ID, literal binding-target, and inline-handler checks
- all 23 baseline routes preserved; `/wifi/reconnect` is additive
- all 112 baseline JSON keys preserved; current telemetry adds diagnostics
- pin authority and duplicate-allocation check across 25 pin constants
- nRF packet size/offset compile-time assertions
- `git diff --check`
- normalized frozen-module equivalence and intentional-delta review

## Pin authority

| Function | GPIO |
| --- | ---: |
| MPU6050 SDA / SCL | 1 / 2 |
| MQ-2 AO | 4 |
| DHT22 | 5 |
| Flame DO, active HIGH | 6 |
| Left / right IR | 7 / 8 |
| HC-SR04 TRIG / ECHO | 9 / 10 |
| Servo | 21 |
| Motor PWM, tied ENA/ENB | 18 |
| Right motor IN1 / IN2 | 39 / 40 |
| Left motor IN1 / IN2 | 41 / 42 |

The flame module is documented at 3.3 V with AO disconnected.

## Preserved HTTP compatibility

The exact Stage 4 control surface remains:

- `/ping`
- `/data`
- `/mode?set=MANUAL|AUTO`
- `/cmd?move=FORWARD|BACKWARD|LEFT|RIGHT|STOP&seq=<n>`
- `/speed?set=0..100`

Command sequences remain monotonically checked, stale directions remain rejected, and STOP remains fail-safe. The coordinator origin remains allowed. Direct-IP access and legacy aliases remain available. Existing JSON fields remain and communication/health fields are additive.

## Wi-Fi behavior

SoftAP stays active at `192.168.4.1`. STA reconnect is periodic/cooperative. A candidate credential is persisted only after successful association, protecting last-known-good NVS data from a failed candidate.

The exact legacy coordinator SSID alone selects static `192.168.10.22`. All other SSIDs explicitly reset the STA network configuration to DHCP. The successful legacy boot fallback remains available without documenting its private credential value here.

The logical node remains PIKU 2.1 Rev A. STA mDNS advertises `piku21.local`; direct IP remains authoritative when mDNS is unavailable.

Provisioning routes require MANUAL, motor STOP, and no non-STOP pending command. SoftAP remains active throughout.

## nRF24 behavior

Protocol version 1, 12-byte packed packet offsets, RF addresses, channel 76, 250 kbps, CRC16, auto-ACK, PA LOW, command opcodes, sequence/restart handling, and 750 ms movement lease remain compatible.

Old timing:

- heartbeat every 750 ms
- retry tuple delay 5 / count 8
- no distinct missing-peer heartbeat backoff

New timing:

- peer-seen heartbeat every 5,000 ms
- peer-unseen or failed-TX heartbeat every 30,000 ms
- bounded RX polling every 10 ms rather than every service pass
- retry tuple delay 5 / count 3
- last success, consecutive failures, current heartbeat interval, and peer state exposed in telemetry

HTTP is handled first. nRF work is skipped on an HTTP-active pass. RX polling is limited to a 10 ms cadence, each poll processes at most four packets, and commands are applied before a due TX. Periodic TX is permitted only on stopped MANUAL background passes. There are no application retry loops.

RF24 retry delay setting 5 represents a configured 1,500 µs automatic-retry delay. The old count 8 allowed up to eight automatic retries after the first transmission; the new count 3 allows up to three. That changes the configured inter-retry-delay budget from up to 12,000 µs to 4,500 µs, excluding packet airtime and acknowledgement handling.

## Scheduling and STOP protection

The HTTP server runs at the start of each service pass. Accepted STOP is synchronously applied inside the handler callback before the response is formatted. Mode changes synchronously stop and cancel navigation. Control-active passes use only control-critical sensors and defer IMU, OLED/serial publication, and nRF TX. Dashboard fetches have browser cancellation/timeouts and do not overlap.

## Physical validation pending

### A. Standalone/fallback

1. Elevate the chassis and provide an accessible power cutoff.
2. Connect to the PIKU SoftAP and verify `http://192.168.4.1`.
3. Exercise press/hold/release and rapid direction changes; verify 750 ms deadman and immediate STOP.
4. Verify Manual forward 25 cm stop and 30 cm clear hysteresis.
5. Exercise AUTO ordinary-obstacle reverse, 170°/90°/10° scan, safe-side selection, approximately 35° spin, post-spin re-evaluation, and blocked retry.
6. Trigger LEFT IR, RIGHT IR, and BOTH IR independently and together with HC-SR04 evidence.
7. Verify flame active-HIGH persistence, MQ-2 qualitative response, DHT22 reporting, and ultrasonic no-echo/fault/stale indications.
8. Trigger and clear an AUTO environmental hazard; verify alarm/stopped state, uninterrupted two-second clear window, timer reset on recurrence, fresh scan, and automatic resume.
9. Exercise the conservative stuck-recovery path without a known IR/SR04 obstacle.

### B. Shared router / phone hotspot

1. While stopped in MANUAL, provision an arbitrary 2.4 GHz network.
2. Verify SoftAP remains available and the STA receives a DHCP address rather than `.22`.
3. Open the dashboard at the assigned STA IP and at `http://piku21.local` where the client supports mDNS.
4. Verify SSID, IP, hostname, RSSI, reconnect count, AP channel, and AP clients in telemetry.
5. Reboot and verify reconnection to the saved successful network.
6. Submit deliberately invalid credentials; verify the attempt fails without replacing the last-known-good NVS network, then reboot and confirm recovery.
7. Remove and restore the router; verify non-blocking reconnect and uninterrupted SoftAP control.

### C. Legacy CPS compatibility

1. Reconnect to the IUB-IRCPS coordinator network and verify static `192.168.10.22`.
2. From Node V1, verify `/ping`, `/data`, both mode values, every movement including STOP with increasing sequences, and speed 0/100 boundaries.
3. Send duplicate/stale direction sequences and verify rejection; send stale/zero-sequence nRF STOP and verify fail-safe acceptance under the radio contract.
4. Verify the existing unified `/cps` dashboard still renders and controls PIKU 2.1 without renamed fields.

### D. nRF24

1. With the peer present, verify packet layout/address compatibility, command opcodes, sequence restart handling, and the 5 s peer-seen heartbeat.
2. Remove the peer and verify the 30 s backoff after failure, bounded failure counts, and continued Wi-Fi/SoftAP responsiveness.
3. Drive through Wi-Fi while monitoring the radio and verify periodic TX is deferred during motion.
4. Exercise the 750 ms nRF movement lease and confirm failsafe STOP.

### E. Responsiveness and measurement

1. Exercise rapid Manual commands separately through SoftAP, STA direct IP, and Node V1.
2. Issue STOP during AUTO forward, reverse, scan, spin, settle, and environmental recovery.
3. Run telemetry polling while moving and verify commands remain functional.
4. Instrument end-to-end request arrival, motor duty change, service-loop gaps, and nRF TX windows if quantitative latency claims are desired.

Record physical observations separately from instrumented timing measurements. Do not claim Stage 4 physical success until these tests are completed.
