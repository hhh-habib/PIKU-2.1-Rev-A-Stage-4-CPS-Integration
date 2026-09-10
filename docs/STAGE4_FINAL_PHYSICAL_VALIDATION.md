# PIKU 2.1 Rev A Stage 4 — Final Physical Validation

## Final status

PIKU 2.1 Rev A Stage 4 physical baseline: PASS.

Evidence date: 2026-09-10.
Evidence source: physical upload and extensive repeated/stress testing reported
by the research lead.

This is functional research-prototype validation, not product certification or
instrumented performance characterization.

## Physically passed

- ESP32-S3 boot and continued repeated operation
- embedded dashboard operation and stability
- MANUAL forward, backward, left, right, STOP, and speed control
- AUTO navigation
- left IR obstacle behavior
- right IR obstacle behavior
- HC-SR04 ultrasonic obstacle behavior
- autonomous obstacle avoidance and recovery
- environmental sensors and safety responses
- standalone SoftAP operation at 192.168.4.1
- final SoftAP-only Wi-Fi policy
- phone-hotspot STA operation
- DHCP operation on the non-legacy hotspot
- repeated/stress operation of the tested robot functions

## IR wiring correction

The earlier apparent left/right inversion was not a software defect. The two
physical IR wires had been swapped after becoming disconnected. The wiring was
corrected and both sides were physically retested successfully.

- GPIO7 = LEFT IR
- GPIO8 = RIGHT IR

The firmware mapping is correct and was not changed.

## Wi-Fi regression closure

The earlier Stage 4 build automatically promoted the compiled IUB-IRCPS profile
when no saved profile existed. Its periodic STA attempts coincided with
repeated LIVE to STALE to LIVE transitions while the phone used SoftAP.

The final policy uses true AP-only operation when there is no validated LKG and
does not perform background IUB-IRCPS attempts. The patched firmware was
uploaded and the SoftAP was extensively tested. The previous periodic
LIVE/STALE behavior was not observed. Phone-hotspot association and DHCP also
passed physical testing while preserving the SoftAP recovery path.

These results are qualitative physical observations. No end-to-end latency
distribution or RF range was instrumented.

## Frozen Stage 4 boundary

The following are accepted as the final Stage 4 physical baseline:

- local MANUAL and AUTO robot operation
- obstacle sensing, avoidance, and recovery
- environmental sensing and safety behavior
- SoftAP recovery operation
- phone-hotspot/router-style STA and DHCP operation
- the corrected AP-only/LKG Wi-Fi policy

## Still pending

The following are deliberately not promoted to physically validated Stage 4
results:

- full hardened CPS Node V1 integration
- complete three-node shared-router operation with CPS Node V1, PIKU 2.0.1,
  and PIKU 2.1
- nRF control under the final coordinator firmware
- dynamic Node V1 peer registration and final CORS compatibility additions
- instrumented command latency, RF reliability/range, or battery-life claims

The next authorized phase should validate CPS Node V1 Stage 4 coordinator
operation against this frozen mobile-agent baseline.

## Research limitations

The MPU6050 supplies acceleration, angular velocity, tilt, and short-term
relative turn assistance; it is not a compass or localization system. MQ-2
output remains qualitative/relative and is not ppm. Flame sensing is prototype
digital optical detection. Reflective IR response is surface-dependent. There
is no SLAM, absolute localization, odometry, or production safety certification.
