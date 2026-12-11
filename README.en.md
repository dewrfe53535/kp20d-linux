# kp20d-linux

[中文文档](README.md)

A comprehensive userspace/udev/systemd fix for the **BEITONG Kunpeng 20 (BTP-KP20D)** controller on Linux, covering **USB Wired XInput**, **2.4G Dongle**, and **Nintendo Switch (NS)** modes without patching or rebuilding kernel modules.

## Issues Addressed

| Mode | USB VID:PID | Issue on Linux | Fix Included |
| :--- | :--- | :--- | :--- |
| **USB Wired XInput** | `20bc:5158` | 1. Drops out of XInput mode unless the Microsoft `XUSB10` descriptor is read<br>2. Linux `xpad` only polls EP 1 IN while an evdev/js client is open; after ~4s idle, the controller's firmware watchdog disconnects and re-enumerates in an endless ~5s loop | 1. udev runs `kp20d-init` to read the `XUSB10` descriptor<br>2. udev + systemd launches `kp20d-keepalive@%k.service` to hold `event*` open (`O_RDONLY`, no `EVIOCGRAB`) so `xpad` keeps polling EP 1 IN |
| **2.4G Dongle (XInput)** | `20bc:5159` | Requires `XUSB10` descriptor read to stay in XInput mode and benefits from continuous EP 1 IN polling | udev runs `kp20d-init` and starts `kp20d-keepalive@%k.service` |
| **2.4G Dongle (HID)** | `20dd:5159` | Resets over USB when `usbhid` stops polling | `modprobe` config sets `usbhid` `HID_QUIRK_ALWAYS_POLL` (`0x00000400`) |
| **Nintendo Switch (NS)** | `057e:2009` | 1. Desktop users lack `hidraw` / motion IMU access<br>2. Factory calibration maps sticks onto only half of the evdev axis range | 1. udev grants `TAG+="uaccess"` on `hidraw` and `event*`<br>2. udev runs `kp20d-stick-range` to fix stick `ABS` bounds while preserving raw events and IMU |

## Repository Layout

```text
kp20d-linux/
├── Makefile                        # Build, install, and uninstall targets
├── src/
│   ├── kp20d-init.c                # Reads Microsoft XUSB10 descriptor to keep XInput mode
│   ├── kp20d-keepalive.c           # Non-grabbing read-only evdev keepalive for xpad
│   └── kp20d-stick-range           # Fixes KP20D NS mode stick evdev axis ranges
├── udev/
│   └── 71-beitong-kp20d.rules      # udev rules for init, keepalive, uaccess, and stick ranges
├── modprobe/
│   └── beitong-kp20d.conf          # usbhid HID_QUIRK_ALWAYS_POLL for 20dd:5159
├── systemd/
│   └── kp20d-keepalive@.service    # Per-device systemd template unit
└── docs/
    └── samples/                    # Captured stick range and gyro diagnostic samples
```

## Installation

### Prerequisites
- `gcc`, `make`
- `systemd` / `udev`
- `python3` (only needed for `kp20d-stick-range` in NS mode)

### Build & Install

```bash
git clone https://github.com/<your-username>/kp20d-linux.git
cd kp20d-linux
make
sudo make install
```

After installation:
1. **Unplug and replug** the controller or 2.4G dongle so udev rules apply.
2. For the `usbhid` modprobe quirk (`20dd:5159`), **reboot** (on Debian/Ubuntu where `usbhid` may be in initramfs, run `sudo update-initramfs -u` first).

### Uninstall

```bash
sudo make uninstall
```

## Verification

1. Verify the USB device number stays stable (no disconnect loop):
   ```bash
   lsusb | grep -iE '20bc:5158|20bc:5159|20dd:5159|057e:2009'
   ```
2. Check the keepalive service status:
   ```bash
   systemctl status 'kp20d-keepalive@*.service'
   ```
   It should show `active (running)` (~200 KB RAM, ~0% idle CPU) while connected and exit cleanly (`inactive (dead)`) when unplugged.
3. Because `kp20d-keepalive` uses `O_RDONLY` without `EVIOCGRAB`, games, Steam Input, emulators using `EVIOCGRAB`, and force feedback (rumble) continue to work normally.

## License

[MIT License](LICENSE)
