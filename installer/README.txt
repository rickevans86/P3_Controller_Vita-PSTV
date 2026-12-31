P3Compat Installer v1.14 - PlayStation TV 3.65
================================================
This VPK installs the exact P3Compat v1.1 kernel plugin that the project owner
reported working with two aftermarket P3 controllers and a genuine DS3
after reboot. It does not add Xbox, DualSense or other new controller
drivers. The previous compatibility package installed and launched on
physical PS TV; the revised warning behavior is awaiting hardware testing.

REQUIREMENTS
- Modded PlayStation TV running actual firmware 3.65, with taiHEN.
- VitaShell and Unsafe Homebrew enabled (the installer needs ur0 access).
- An existing ur0:tai/config.txt and no ux0:tai/config.txt.
  If both exist, or only ux0 config exists, the installer refuses to edit
  anything. Resolve the active taiHEN configuration manually first.
- Keep a genuine or wired controller available for recovery.
- Back up ur0:tai/config.txt to your PC before the first test.

INSTALL
1. Copy P3Compat-Installer-v1.1.vpk to the PS TV and open it in VitaShell.
2. Install the VPK. The extended permissions warning is expected:
   access to ur0:tai is necessary to install a kernel plugin.
3. Launch P3Compat Installer from LiveArea.
4. Press CROSS to select Install / enable. Read the warning and press
   CROSS again to confirm. If HENkaku reports a spoofed or unknown
   version, the installer warns but does not block these controls.
   Only install when the actual firmware is 3.65. No need to disable
   version spoofing. The kernel payload retains its own checks.
5. On success, press CIRCLE to exit and reboot the PS TV manually.
6. Connect the aftermarket controller by USB to pair it, unplug it,
   and press PS. Test inputs in the PS TV or P3Compat Controller Test.

WHAT IS CHANGED
- ur0:tai/P3Compat-v1.1.skprx: exact embedded plugin; an existing
  different file will not be overwritten.
- ur0:tai/P3Compat.txt: automatic mode is created only if missing.
  If an existing config is found, it is retained, including manual mode.
- ur0:tai/config.txt: a single active v1.1 entry is added under *KERNEL;
  other active P3Compat kernel lines are commented out. Other plugins,
  sections and comments are preserved. Versioned backup is created
  before replacing config. No live kernel module loading or reboot.
- No controller settings are written by the installer.

AUTOMATIC MODE WARNING
Auto mode is not Bluetooth authentication. A device can spoof the class
and matching capability fingerprint. Use only in a controlled environment.
For a more restrictive setup, edit P3Compat.txt to mode=manual, then add
the verified Bluetooth addresses of the controllers you own, one per line.
The plugin's existing firmware/module fingerprint checks remain unchanged.
See the repository README for details.

DISABLE / UNINSTALL
Launch installer, press SQUARE, then CROSS to confirm. Reboot. This
comments out active P3Compat kernel entries without removing files or
pairing config, so reinstalling is easy. Remove installer bubble if no
longer needed. Removing the bubble alone does not disable the kernel plugin.

RECOVERY
Each change creates an unused ur0:tai/config.p3compat.NNN.bak file.
The app stages + verifies the replacement, renames original to backup,
then promotes the replacement. It attempts rollback if promotion fails.
Do not power off during the write; there is a short two-rename window.
If it reports RESTORE REQUIRED or sync uncertain, do NOT reboot until
you verify or restore ur0:tai/config.txt from the indicated backup.
Keep a PC copy. If a boot problem occurs, bypass plugins at boot using
the usual taiHEN/HENkaku recovery procedure for your setup, then restore
the backup with VitaShell. Avoid deleting or overwriting unrelated configs.
Unrelated controller plugins are not disabled automatically.

BUILD
make VITASDK=/absolute/path/to/vitasdk
make test
The repository contains the installer code, exact v1.1 payload,
plugin source, and the font license. Python 3 is
used only at build time to embed the payload. No network is required
after the VitaSDK toolchain is available.

TESTS
Host config rewrite tests passed: old/duplicate entries, unrelated
lines, CRLF, BOM, absent kernel section, repeat installs, disabling,
malformed input and output capacity. VitaSDK cross-compile succeeded;
VPK ZIP test passed. File operation/permission behavior, display and
controller navigation still require testing on a real PS TV.
