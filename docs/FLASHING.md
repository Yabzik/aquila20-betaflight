# Flashing

Betaflight Configurator cannot flash this board: the factory bootloader speaks its own protocol (see [BOOTLOADER.md](BOOTLOADER.md)).
Use `tools/flash_usb.py` (Python 3, `pip install pyserial`).

## Before the first flash

- Save a CLI `diff all` of the stock firmware, or screenshots of its settings.
- Keep the stock firmware file from BetaFPV if you want to go back. It is BetaFPV's and is not distributed here.
- Optional but strongly recommended if you have an SWD probe: a read-only backup of the whole chip, [SWD.md](SWD.md).
  The bootloader exists nowhere else; if it is ever erased, the board can only be flashed over SWD.
- **Propellers off**, battery unplugged.

## Flash Betaflight

1. Hold the button on the flight controller and plug in USB. The LED turns white and a COM port with VID:PID 0493:5740 appears.
   (With Betaflight already running: type `bl` in the CLI instead.)
2. `python tools/flash_usb.py firmware/aquila20_betaflight_2026.12.2_poc.bin`
   It erases, writes about 315 blocks and resets. The Betaflight port shows up as 0483:5740.
3. Connect with Configurator. In the CLI: `defaults`. The defaults bring the right motor protocol, pins and receiver.
4. Paste [cli/aquila20_settings.txt](../cli/aquila20_settings.txt) (switch layout, rates, battery, OSD, blackbox) or set things up your own way.
5. Calibrate the accelerometer on a level surface.

The Betaflight settings live at 0x7E000. The bootloader does not erase them, so they survive reflashing.
After flashing a build with a different parameter layout, run `defaults` again.

## Checks before the first flight (propellers off)

- Motors tab: each motor spins in its corner and in the right direction (Quad X, Betaflight default direction).
- Receiver tab: channel order AETR, all sticks move the right way.
- Arm and disarm from the switch. Switch the radio off while armed: failsafe must stop the motors (about 1.4 s with defaults).
- Tilt the drone by hand while armed in Angle mode: the low side must speed up.
- Turtle mode: check the spin direction before relying on it.
- The OSD appears in the goggles.

## Back to the stock firmware

Enter the bootloader (button, or `bl`) and flash BetaFPV's stock `.bin` with the same tool:
`python tools/flash_usb.py Aquila20_FC_vX.Y.Z.bin`. The factory settings sector at 0x7C000 was never touched, so the stock firmware
finds its own settings as before. (Tested here: the previous BetaFPV-based firmware was flashed back this way and ran normally.)
