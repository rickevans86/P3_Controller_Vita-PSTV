# P3Compat v1.2 standby/resume beta

Target: PlayStation TV, actual firmware 3.65 only. Experimental: v1.1 works after a cold boot but reconnection following standby was reported to fail. v1.2 is a separate binary, not a replacement for the existing installer payload.

## Changes

- Registers a kernel suspend/resume event callback and logs its registration result and event IDs.
- On resume notification `0x100000`, clears plugin-owned transient connection metadata (HCI handle mapping, pending serialization, session phase/epoch, request timing and context). Enrollment and the existing fail-closed latch survive standby.
- Defers cleanup until active tracked calls finish, including restoration of the scoped feature change. If unexpectedly busy, skips cleanup and logs the condition. Never resets native Bluetooth structures or sends controller commands.
- Logs observed HCI Reset command-complete events without issuing a reset.
- Increases the per-boot trace capacity to 2048 records. Preserves the v1.1 firmware, module and activation guards.

This is a hypothesis, not a confirmed standby fix. Actual callback ordering relative to SceBt resume is unknown and not hardware-verified. If callback registration fails, the original compatibility path remains available. No global Bluetooth security change is introduced. The existing v1.1 auto-admission limitations still apply.

## Manual test

1. On the PSTV, keep a working wired or genuine controller available. Back up `ur0:tai/config.txt` and `ur0:tai/P3Compat.txt`.
2. Transfer [P3Compat-v1.2.skprx](../downloads/beta/P3Compat-v1.2.skprx?raw=true) to `ur0:tai/`.
3. In the active taiHEN config, comment out the active v1.1/older P3Compat entry. Add `ur0:tai/P3Compat-v1.2.skprx` under its existing `*KERNEL` section. Never load both versions. Leave the enrollment config unchanged.
4. Reboot. Confirm both P3s and the genuine controller work wirelessly.
5. Put the PSTV in standby with the console's power button or menu. Wait 30 seconds; wake the console using its physical power button. Press PS on each wireless P3 in turn. Test buttons with the existing tester. Repeat twice, then test genuine DS3.
6. If a P3 does not reconnect, keep the console powered on, wait at least five seconds and copy `ur0:tai/P3Compat.log` via VitaShell using a working controller. Do not power off before collecting the log if possible. Note the LEDs and whether the genuine controller reconnects. Review the log for private MAC addresses before sharing publicly.
7. Roll back by commenting out v1.2, re-enabling v1.1 and rebooting. The installer still installs v1.1. Keep offline config backups in case plugin-bypass recovery is needed.

## Log fields

- `POWER_REGISTER`: ret is the registration result (negative = registration failure).
- `SYS_EVENT`: a = resume flag; b = event ID; c = tracking gate.
- `RESUME_RESET`: a = previously active sessions; b = cleared mappings; c = enrolled count; d = unexpected busy count; e = compatibility enabled; ret = 0 or -1 (skipped).
- `HCI_RESET`: a = status of observed HCI Reset command complete.

## Build and validation

```sh
export VITASDK=/path/to/vitasdk
make -C plugin-v1.2
python3 plugin-v1.2/tests/test.py
```

VitaSDK cross-build and host-mocked regression tests passed, including deferred cleanup during native feature restoration, multiple controllers, event filtering and preservation of the fail-closed latch. No physical standby/reconnect or wake-from-controller verification has been performed.
