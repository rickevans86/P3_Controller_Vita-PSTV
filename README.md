# P3Compat — aftermarket PS3 controllers for PlayStation TV

P3Compat is a taiHEN kernel plugin for modded PlayStation TV (PSTV) systems running firmware **3.65**. It helps selected aftermarket P3 / PS3-style controllers that work over USB but fail to connect or activate over Bluetooth. These controllers often present themselves as a Sony DualShock 3 (USB VID `054C`, PID `0268`) but require different Bluetooth setup behavior.

**Current version: v1.1 beta.** The project owner confirmed wireless operation of two aftermarket P3 controllers and one genuine DualShock 3, including reconnection following a console reboot. Compatibility with every clone, other firmware versions and handheld PS Vita has not been verified.

## Applications

| P3Compat Installer | P3Compat Controller Tester |
| :---: | :---: |
| ![P3 lettering with green connection symbol](installer/sce_sys/icon0.png) | ![Controller outline with blue input waveform](controller-test/sce_sys/icon0.png) |
| [Download Installer VPK](downloads/P3Compat-Installer-v1.1.vpk?raw=true) | [Download Controller Tester VPK](downloads/P3Compat-ControllerTest-v1.1.vpk?raw=true) |

## Downloads

The two VPKs include revised custom LiveArea icons (app metadata version 01.12): P3 lettering with a green connection symbol for the installer, and a controller outline with a blue input waveform for the tester. Their title IDs are unchanged for in-place updates; the kernel plugin remains v1.1.

| File | Purpose |
| --- | --- |
| [P3Compat-Installer-v1.1.vpk](downloads/P3Compat-Installer-v1.1.vpk?raw=true) | Easy installation and disable utility |
| [P3Compat-v1.1.skprx](downloads/P3Compat-v1.1.skprx?raw=true) | Kernel plugin for manual installation |
| [P3Compat.txt](downloads/P3Compat.txt?raw=true) | Automatic detection configuration |
| [P3Compat-ControllerTest-v1.1.vpk](downloads/P3Compat-ControllerTest-v1.1.vpk?raw=true) | Optional controller input tester |

## VitaShell installation troubleshooting (0xFFFFFFFF)

VitaShell reports this as a generic installation failure. The original downloads have been verified against the GitHub blobs and their archive and icon formats checked, but the cause on physical hardware is not yet confirmed.

Experimental compatibility packages retain the same application executables and icons, use conventional four-letter/five-digit title IDs (`PCIN00001`, `PCTE00001`), new app metadata version `01.13`, and an uncompressed ZIP container. Try the controller tester first:

- [P3Compat-ControllerTest-v1.1-compat.vpk](downloads/compat/P3Compat-ControllerTest-v1.1-compat.vpk?raw=true) — 64,418 bytes
- [P3Compat-Installer-v1.1-compat.vpk](downloads/compat/P3Compat-Installer-v1.1-compat.vpk?raw=true) — 74,784 bytes
- [Compatibility package checksums](downloads/compat/SHA256SUMS.txt)

These are diagnostic builds, not a confirmed fix. Because the app IDs differ, they may create separate bubbles. Do not run the installer or change any kernel configuration just to test VPK installation. If they fail, check transferred file sizes, try the original [no-icon installer](https://github.com/rickevans86/P3_Controller_Vita-PSTV/raw/c46bb0569882c5429c432f08229e6fd7d8573c1c/downloads/P3Compat-Installer-v1.1.vpk) and [no-icon tester](https://github.com/rickevans86/P3_Controller_Vita-PSTV/raw/c46bb0569882c5429c432f08229e6fd7d8573c1c/downloads/P3Compat-ControllerTest-v1.1.vpk), and report the stage at which VitaShell displays the error. The kernel plugin is unchanged.

## Compatibility

| Device / feature | Status |
| --- | --- |
| PSTV firmware 3.65 | Hardware tested |
| Genuine DS3 | Existing operation confirmed with plugin |
| Matching aftermarket P3 controllers | Two controllers tested successfully |
| Multiple matching P3 controllers and reboot reconnect | Reported working |
| Other clone chipsets | Not verified |
| Handheld PS Vita / other firmware versions | Not supported or tested by this build |
| PS5, Xbox, Switch Pro and 8BitDo | Separate universal-controller project; not supported by P3Compat v1.1 |

The plugin uses a bounded compatibility workaround for matching Bluetooth Classic HID devices. Automatic mode selects candidates with Bluetooth device class `0x2504`; later activation requires the expected VID/PID, descriptor and remote capability fingerprint. It does not globally disable Bluetooth authentication or change stored link keys. However, **automatic matching is not authentication**: a nearby device may spoof the identifiers. Use automatic mode only in a controlled environment; manual enrollment is more restrictive but is not a replacement for cryptographic identity verification.

## Easy installation (recommended for new PSTV systems)

1. Make sure your PS TV is modded, runs actual firmware 3.65, has taiHEN and VitaShell installed, and has Unsafe Homebrew enabled. Keep a working wired or genuine controller available.
2. Back up `ur0:tai/config.txt` to your PC.
3. Download the installer VPK above, transfer it to the PSTV, open it in VitaShell and accept the extended-permissions prompt.
4. Launch **P3Compat Installer** from LiveArea. Press **Cross**, read the warning, then press **Cross** again to confirm.
5. Exit with **Circle** and manually reboot after a success message.
6. Pair the aftermarket controller over USB if needed, unplug the cable, and press the PS button. Repeat for any other owned controllers.

The installer copies the unchanged v1.1 binary to `ur0:tai/`, creates an automatic-mode configuration if none exists, preserves an existing pairing config, comments out old P3Compat kernel entries and creates a numbered backup of taiHEN's config. It deliberately refuses to edit a device with competing `ur0:tai/config.txt` and `ux0:tai/config.txt` files, or with only a ux0 config. Resolve that configuration manually first rather than deleting files blindly. The installer was compiled and host-tested, but has not yet been tested on a physical PSTV.

## Manual installation

1. Back up `ur0:tai/config.txt` and any existing `P3Compat.txt`.
2. Copy the plugin and selected configuration file to `ur0:tai/`.
3. Disable any older P3Compat entries and add this line to the existing `*KERNEL` section of the active taiHEN config (do not replace the rest of the file):

   ```text
   ur0:tai/P3Compat-v1.1.skprx
   ```

4. Reboot and test USB pairing followed by wireless connection.

Avoid loading competing controller plugins until compatibility between them has been verified.

### Configuration

The supplied `P3Compat.txt` opts into automatic detection:

```ini
mode=auto
```

For a more restrictive configuration, select manual mode and enter your own verified controller Bluetooth addresses, one per line:

```ini
mode=manual
# Replace the example with your controller's actual Bluetooth address.
02:00:00:00:00:01
```

The example address is fictional. The configuration must be saved as plain text at `ur0:tai/P3Compat.txt`. Reboot after changes. Manual mode is the parser default when no mode is specified. Up to eight candidates can be tracked per boot; the console's available controller ports still limit simultaneous connections. Auto admission is transient and is not a promise of compatibility with arbitrary devices.

## Controller test app

Install the optional test VPK via VitaShell. It shows digital button presses, per-port progress, analog stick values and pressure channels exposed by the OS. It does not change pairing or firmware. Hold Select + Start to reset the selected port's test progress. PS returns to the system home screen. The app does not currently test motion sensors or rumble; its host tests pass but device testing is still required.

## Disable and recover

- In the installer, press **Square**, then **Cross** to confirm, and reboot. This comments out active P3Compat entries while retaining the plugin and pairing config.
- For a manual install, comment out the plugin entry in the active config and reboot.
- Removing the installer bubble alone does not disable the kernel plugin.
- Backups are named `ur0:tai/config.p3compat.NNN.bak`. If an installation reports that a restore is required or sync is uncertain, do not reboot until you have verified or restored `config.txt` from the backup. Keep an offline backup; there is a short rename window while applying a change.
- If the plugin causes a boot issue, use the normal plugin-bypass recovery procedure for your taiHEN setup and restore the backed-up config with VitaShell.

## Development and diagnostics

Source directories:

- `plugin/` — kernel source, exports and host regression tests.
- `installer/` — installer source, exact v1.1 payload, tests and detailed instructions.
- `controller-test/` — standalone controller test app and tests.
- `downloads/` — prebuilt binaries and example config; [SHA-256 checksums](downloads/SHA256SUMS.txt).

Build using [VitaSDK](https://vitasdk.org), including taiHEN kernel stubs and module utilities.

```sh
export VITASDK=/path/to/vitasdk
make -C plugin
make -C installer
make -C controller-test
python3 plugin/tests/test.py
make -C installer test
make -C controller-test test
```

The installer embeds its pinned, previously tested payload in `installer/payload/`; rebuilding the kernel does not silently replace that payload. For a future release, validate the new binary before updating the pinned payload and checksums.

If a controller fails, collect `ur0:tai/P3Compat.log` (the log is appended across boots) and describe controller model, wired/wireless behavior, firmware, and installed controller plugins. Review logs for private identifiers before posting. No firmware dumps or personal diagnostics are included in this repository.

**Validation:** Kernel cross-compilation and mocked host regression tests pass. The v1.1 kernel was hardware-tested by the project owner; installer and tester cross-compilation and host tests passed, with physical testing pending. This is experimental homebrew, not an official Sony product. No guarantee is made for untested hardware.

## Future development

Additional controller families are being developed separately in [Controller_Vita-PSTV](https://github.com/rickevans86/Controller_Vita-PSTV). This repository preserves the focused P3 compatibility project.
