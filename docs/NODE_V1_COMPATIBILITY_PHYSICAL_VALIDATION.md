# PIKU 2.1 REV A STAGE 4 — NODE V1 COMPATIBILITY PHYSICAL PASS

Status: **REPORTED PHYSICAL PASS** supplied by the research lead on 2026-09-11.

## Network

`realme2pro` shared hotspot.

## Architecture tested

```text
realme2pro
|-- CPS Node V1
|-- PIKU 2.1 Rev A Stage 4
`-- phone/laptop client
```

Node V1 operated as the fixed sensing/coordinator node and `/cps` host. PIKU
2.1 operated as an autonomous mobile CPS agent while retaining its independent
SoftAP, STA access, dashboard, MANUAL/AUTO operation, and local safety behavior.

## Reported validated behavior

- standalone SoftAP access at `192.168.4.1` and the embedded PIKU dashboard;
- MANUAL, AUTO, STOP, sensors, and obstacle indications;
- PIKU STA association and DHCP on the shared hotspot;
- direct control through the PIKU STA address;
- Node V1 association to the same hotspot and access through its STA address;
- periodic PIKU registration and ONLINE visibility in Node V1 `/cps`;
- `/cps` telemetry, MANUAL control, AUTO selection, and STOP;
- independent control through both PIKU SoftAP and STA paths;
- no Node V1 dependency for PIKU boot or normal robot operation; and
- no abnormal reboot or crash observed during the reported session.

The research lead described `/cps` control as highly responsive. This is a
qualitative observation, not an instrumented latency measurement.

## Evidence boundary

This record does not establish instrumented latency, formal RF range, automatic
Wi-Fi/nRF failover, PIKU 2.0.1 integration, or complete three-node validation.
The nRF implementation was preserved but was not promoted to a new physical RF
validation claim by this session.
