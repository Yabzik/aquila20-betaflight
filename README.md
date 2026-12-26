# Betaflight on the BetaFPV Aquila20 flight controller (HC32F460)

A proof of concept: Betaflight 2026.12.2 running on the stock flight controller of the BetaFPV Aquila20 (2S whoop),
which is built around an **HDSC HC32F460** instead of an STM32. The factory BetaFPV bootloader is kept, so the board
can still be flashed over USB and returned to the stock firmware.

> **Status: proof of concept, flown on one board.** It flew indoors and outdoors, including aggressive flying,
> flips and rolls, and the blackbox logs look clean. That is all the testing it has had.
> **Use at your own risk.** Fly with the propellers off until you have checked motor order, direction and failsafe
> on your own board. This project is not affiliated with BetaFPV or the Betaflight team.

## What works

| Part | State |
|---|---|
| USB (CDC), Configurator, CLI, MSP | works |
| Gyro and accelerometer: ICM-42622-P on SPI, data-ready interrupt | 8 kHz gyro loop, about 41-43 % CPU |
| Barometer: DPS310 family on SPI | works |
| Built-in ELRS 2.4 GHz receiver (CRSF on USART3) | works, needs PINIO1 (PB2) high, set by default |
| HD OSD to the video unit (MSP DisplayPort on USART1) | works, tested with BetaFPV P1 / VR04 goggles |
| Motors: DShot150/300/600 to the four EFM8BB51 ESCs | works, DShot600 by default |
| Battery voltage (ADC, 11:1 divider) | works, not checked against a multimeter |
| Settings in flash (0x7E000), survive reflashing | works |
| `bl` in the CLI: reboot into the factory bootloader without the button | works |
| Blackbox on an SPI NOR flash | works, **only after soldering a W25Q128 onto the empty footprint** |

Not done: bidirectional DShot (so no RPM filter or dynamic idle), the WS2812 LED, I2C (rangefinder),
the optical flow sensor, beeper, one-wire telemetry, SPI DMA, current sensing (the board has no current sensor).
See [docs/PORT.md](docs/PORT.md).

## Quick start

You need Python 3 with `pyserial` (`pip install pyserial`).

1. **Save your current setup.** The stock firmware is BetaFPV's. It is not in this repository. Keep the file you
   got from BetaFPV if you want to go back (see [docs/FLASHING.md](docs/FLASHING.md)).
2. **Propellers off.** Unplug the battery.
3. Enter the bootloader: hold the button on the flight controller while plugging in USB, the LED turns white.
4. `python tools/flash_usb.py firmware/aquila20_betaflight_2026.12.2_poc.bin`
5. After the board restarts, connect with Betaflight Configurator (or `tools/bf_cli.py`), run `defaults` in the CLI,
   then paste [cli/aquila20_settings.txt](cli/aquila20_settings.txt).
6. Calibrate the accelerometer on a level surface. Check motor order and direction in the Motors tab, then arming,
   disarming and failsafe, still without propellers.

Next time `bl` in the CLI reboots straight into the bootloader, no button needed.

## Repository

| Path | What it is |
|---|---|
| `betaflight/src/platform/HC32/` | The HC32F460 platform for Betaflight: clocks, GPIO, EXTI, SPI, USART, USB CDC, ADC, DShot, config flash, linker script for 0xC000. Register-level, no vendor library |
| `config/AQUILA20HC32/config.h` | Board configuration: pins, sensors, motor order, defaults |
| `firmware/` | Prebuilt image, see [firmware/README.md](firmware/README.md) |
| `cli/aquila20_settings.txt` | Settings that were flown: switches, rates, battery, OSD layout, blackbox |
| `tools/flash_usb.py` | Flasher for the factory bootloader |
| `tools/bf_cli.py` | Send CLI commands from a script |
| `tools/bbdecode.py` | Minimal blackbox to CSV decoder |
| `docs/` | Hardware, bootloader, building, flashing, port notes, lessons learned |

## Documentation

- [docs/HARDWARE.md](docs/HARDWARE.md): chips, full pinout, empty footprints, video connector
- [docs/BOOTLOADER.md](docs/BOOTLOADER.md): how the factory bootloader starts the app and its update protocol
- [docs/FLASHING.md](docs/FLASHING.md): flashing, first setup, going back to stock
- [docs/BUILDING.md](docs/BUILDING.md): building from source
- [docs/PORT.md](docs/PORT.md): how the port is put together, what was verified and how, what is missing
- [docs/SWD.md](docs/SWD.md): read-only SWD backup of the whole chip
- [docs/LESSONS.md](docs/LESSONS.md): problems we ran into and how they were solved
- [docs/FLIGHT_TEST.md](docs/FLIGHT_TEST.md): what the test flights showed

## License

GPL-3.0, like Betaflight (see [LICENSE](LICENSE)). The prebuilt image is built from Betaflight 2026.12.2 plus the files
in this repository. No BetaFPV firmware, bootloader or dump is included. The pinout and the bootloader protocol were
worked out by reading the stock firmware and probing the board; the code here is written from scratch.

---

*In memory of the test drone, [lost in a field](docs/memorial.svg) after its flips and rolls.*
