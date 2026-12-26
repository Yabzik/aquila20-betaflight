# Lessons learned

Things that cost time, in the hope they save someone else's.

## Board and soldering

- **The GND pad of the SPI flash footprint is hard to solder.** Pin 4 (GND) goes straight into the ground plane with no thermal
  relief, so it takes much more heat than the other pads; preheat the board or use a bigger tip. A flash with a poor GND joint can
  still answer an ID read (it is powered through its inputs) but resets when the bus is idle, and the blackbox then writes nothing.
  Test a freshly soldered flash with long idle periods, not only an ID read.
- **The MCU solder joints are delicate.** The QFN pins are fine pitch and easy to bridge or damage. Do not touch them with meter
  probes; measure on pads, test points and connectors.
- The ELRS receiver is powered but stays silent until **PB2 is driven high** (PINIO1 in this config). An early reading of the stock
  firmware suggested "always low"; that was wrong.

## Firmware

- The factory bootloader leaves interrupts on, SysTick running and VTOR at 0. The application has to clean that up first.
- The bootloader's update CRC skips the last byte of each 1 KB block. Standard XMODEM tools fail with it.
- Going into the bootloader without the button needed two of the bootloader's own init calls (FPU enable, core clock variable),
  otherwise it HardFaults or erases the app and hangs. Details in [BOOTLOADER.md](BOOTLOADER.md).
- Only GCC 13.3.1 from `make arm_sdk_install` built a working image. PlatformIO's 12.3.1 did not.
- After the first flash run `defaults`: an old saved configuration may hold a PWM motor protocol and no motor pins.

## Setup

- **2S LiHV and cell count detection.** A freshly charged LiHV pack (8.7 V) is above 2 x 4.30 V, so Betaflight detected 3S and
  showed 2.90 V per cell and "LAND NOW" on the ground. Fix: `force_battery_cell_count = 2` and `vbat_max_cell_voltage = 440`.
- **No current sensor** on this board, so mAh used and current are 0 unless a virtual meter is set (`current_meter = VIRTUAL`,
  `ibatv_scale`, `ibatv_offset`). The values in `cli/aquila20_settings.txt` are a rough guess.
- At 6 % idle the front right motor ran unevenly, 8 % was smooth (`motor_idle = 800`). The owner had seen something similar on stock.
- **Switch the radio on before the drone.** With USB plugged in the receiver stays powered, and if it sees no radio for about a minute,
  ELRS goes into Wi-Fi mode and waits for a power cycle: the link did not come back until USB was unplugged too.
- The goggles draw their own status bar at the bottom of the HD canvas (about row 18 of 20). Keep OSD elements above row 16.
- The blackbox at the default 1/4 rate writes about 1.18 MB per 18-20 s, so 16 MB lasts about 4.5 minutes of armed time.
- The stock firmware cuts the motors when the drone is upside down at zero throttle and latches a low-battery flag; Betaflight does
  neither. That was one of the reasons for this port.
