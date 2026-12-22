# Device tree for TD Tech M40 (oceanm)
The TD Tech M40 (codenamed _"oceanm"_) is a smartphone from TD Tech.

Development notes are in [readme_detail.md](readme_detail.md). Device-specific patches for other LineageOS repositories are in [patches/](patches/).

## Device specifications

Basic | Spec Sheet
-------:|:-------------------------
CPU | Octa-core (4x2.6 GHz Cortex-A77 & 4x2.0 GHz Cortex-A55)
Chipset | MediaTek Dimensity 1000+
GPU | Mali-G77
Memory | 8 GB RAM
Storage | 128/256/512 GB, NM card up to 256 GB
Battery | Non-removable Li-Po 4200 mAh battery
Display | 1080 x 2376 pixels, 6.5 inches, OLED

## Working
- Display
- Touchscreen
- USB / ADB
- Wi-Fi
- Wi-Fi hotspot
- Radio / calls / SMS
- Dual SIM: one SIM on 5G SA, the other on LTE
- China Mobile VoLTE
- Audio / 3.5 mm jack
- Microphone / FM radio
- Bluetooth
- GPS
- Sensors / vibrator
- Hardware video decoding
- Flashlight
- Infrared
- NFC
- Camera

## Untested
- VoLTE on China Unicom, China Telecom, China Broadnet, and overseas SIMs

## Bugs
- Fingerprint
- Dual SIM 5G SA
- Video calling
- VoLTE roaming on Macau SIMs
- Camera 4K and 60 fps recording

## Installation
1. Unlock the bootloader.
2. Download the firmware package, including `recovery.img`, `recovery_ramdisk.img`, `recovery_vbmeta.img`, and `recovery_vendor.img`. Flash these four images in fastboot or BROM mode.
3. Boot into recovery and connect the phone to a computer. You may need to unplug and replug the USB cable a few times until the port is stable; this is not an issue on Linux. Confirm that the screen shows **Lineage Recovery**, then choose **Apply update** → **Apply from ADB**.
4. On the computer, make sure `adb` and `fastboot` are available, then sideload the firmware with `adb sideload`.
5. After sideloading finishes, flash Magisk if you want it, then perform a factory reset.
6. Reboot the phone.

## Device picture
![TD Tech M40](images/tdtech-m40.png)
