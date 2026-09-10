# Stage 4 SoftAP/STA Wi-Fi policy regression fix

## Subsequent physical validation

After the source/build mission recorded below, the research lead uploaded the
patched firmware and reported successful extensive testing of SoftAP-only
operation, dashboard stability, absence of the previous periodic LIVE/STALE
cycle, phone-hotspot STA operation, and DHCP. The corrected policy is therefore
part of the final physically validated Stage 4 baseline. See
[the final physical-validation record](STAGE4_FINAL_PHYSICAL_VALIDATION.md).

## Evidence boundary

The research lead reported that the current Stage 4 firmware was physically
uploaded and that boot, dashboard, motors, MANUAL, AUTO, left and right IR
after correcting their physical wiring, ultrasonic sensing, autonomous
obstacle recovery, and sensor/safety behavior passed.

The same test reproduced a communication regression: while a phone used the
PIKU SoftAP at 192.168.4.1, dashboard freshness repeatedly alternated
LIVE/STALE while local AUTO/navigation continued normally. After Forget Wi-Fi
was pressed with the stopped robot in MANUAL, the SoftAP dashboard became
stable and the robot remained operational. These are reported physical
observations, not instrumented latency measurements.

This record covers the source correction and static/build verification. The
patched firmware was not uploaded or physically tested in this mission.

## Confirmed source cause

Before this correction, tracked Stage 4 defaults selected IUB-IRCPS as the
compiled home profile. When no saved NVS SSID existed,
loadSavedStaCredentials() promoted that compiled profile to the active STA
profile. Boot therefore selected AP+STA and updateWiFi() made cooperative
association attempts at approximately 15-second intervals. The source path
directly matches the reported periodic SoftAP disturbance and its
disappearance after Forget Wi-Fi.

The read-only standalone Rev A comparison source instead has null compiled
home-profile defaults. No standalone file was modified.

## Corrected policy

- Boot trusts only an NVS profile carrying the explicit validated marker.
- With no validated LKG, Wi-Fi starts in AP-only mode and performs no compiled
  fallback association or periodic reconnect.
- Automatic reconnect is disabled in the Wi-Fi library; firmware schedules
  reconnect approximately every 15 seconds only for a validated LKG.
- An explicit connection is a RAM candidate. SoftAP remains active in AP+STA
  mode during the attempt.
- The candidate must remain associated continuously for 3 seconds before its
  SSID, password, and validation marker are written to NVS.
- Candidate authentication/no-AP failure, loss during confirmation, or the
  15-second candidate timeout cannot overwrite the prior LKG.
- A failed candidate immediately restores and attempts the prior LKG when one
  exists. Without an LKG, STA is shut down and AP-only operation resumes.
- Forget Wi-Fi removes SSID, password, and validation marker; cancels a scan
  or candidate; erases ESP32 STA state; and returns to AP-only. Because boot
  ignores compiled fallbacks, this survives reboot.
- Operator-requested scans temporarily use AP+STA and restore AP-only after
  results are consumed when no active profile exists.

IUB-IRCPS remains supported as an explicit candidate or saved LKG. Only that
exact SSID selects static 192.168.10.22. Every other SSID clears static
addressing and uses DHCP.

## Verification

- PlatformIO clean: PASS.
- PlatformIO build from clean: PASS for esp32-s3-n16r8.
- RAM: 53,844 / 327,680 bytes (16.4%).
- Flash: 1,014,577 / 6,553,600 bytes (15.5%).
- Compiler warnings: none.
- Fifteen repeatable static tests: PASS.
- Embedded dashboard JavaScript parse with Deno/V8: PASS.
- Dashboard duplicate-ID, binding-target, and inline-handler checks: PASS.
- All 23 preserved routes plus additive /wifi/reconnect: PASS.
- Eight Wi-Fi policy checks covering the seven requested scenarios: PASS.
- Movement/deadman/STOP invariant checks: PASS.
- nRF packet-layout and STOP-priority checks: PASS.
- Git whitespace validation: PASS.

No robot-intelligence, IR mapping, navigation, safety, motor, sensor, servo,
MPU turn, AUTO recovery, hazard-clear, or nRF implementation was changed by
this correction. src/main.cpp changed only at the Wi-Fi dashboard startup
call.

## Original physical-validation procedure

This procedure was pending when the patch was implemented. Its SoftAP-only,
phone-hotspot/DHCP, and general Stage 4 robot checks were subsequently reported
as passed; the final evidence boundary is recorded in
[the final physical-validation record](STAGE4_FINAL_PHYSICAL_VALIDATION.md). Use direct supervision, clear floor space,
an accessible power cutoff, and a stopped robot in MANUAL for any repetition.

### Test A - SoftAP-only

1. Upload the patched firmware.
2. Select MANUAL, STOP the robot, and press Forget Wi-Fi.
3. Reboot.
4. Connect the phone to the PIKU SoftAP and open 192.168.4.1.
5. Monitor for five minutes.
6. Confirm telemetry remains predominantly continuous LIVE and that no
   approximately 15-second disturbance occurs.
7. Confirm STA reports not configured and local robot operation remains
   available.

### Test B - home router or phone hotspot

1. Explicitly scan and connect to a 2.4 GHz non-legacy network.
2. Confirm SoftAP remains available throughout connection.
3. Confirm STA receives a DHCP address and dashboard/control remain stable.
4. Remain connected beyond the 3-second confirmation interval.

### Test C - saved-profile reboot

1. Reboot after Test B succeeds.
2. Confirm SoftAP starts and the validated LKG reconnects cooperatively.
3. Confirm the DHCP STA address and piku21.local where the client supports
   mDNS.

### Test D - bad candidate rollback

1. With the Test B LKG saved, submit a deliberately wrong password.
2. Confirm the candidate fails without replacing the LKG.
3. Confirm the previous LKG is restored and reconnects.
4. Repeat after Forget Wi-Fi and confirm the failed candidate returns to
   SoftAP-only.

### Test E - legacy IUB-IRCPS

1. Explicitly connect to IUB-IRCPS using the authorized local credential.
2. Confirm STA uses static 192.168.10.22 while SoftAP remains available.
3. Confirm Node V1 compatibility for ping, data, mode, movement/STOP with
   increasing sequences, and speed boundaries.
4. Reboot and confirm the now-validated legacy LKG reconnects.

Record communication continuity as an observation. Use timestamped
request-arrival and motor/application instrumentation before making any
quantitative latency claim.
