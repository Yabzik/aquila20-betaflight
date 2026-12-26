# Read-only SWD backup

Before experimenting, take a full backup of the chip. The BetaFPV bootloader is not published anywhere:
if it is ever lost, only an SWD probe can bring the board back. **Keep the dump private**, it contains BetaFPV's code.

Tested with a WeAct Mini Debugger (ST-Link V2J43M28) and pyOCD at 1 MHz. Read protection was off on our board.

## Wiring

1. Battery off, propellers off.
2. Connect the probe to the PC without the board: `python tools/swd_backup.py probes` must list it. **Do not accept a probe
   firmware update** offered by vendor tools.
3. Three wires, shorter than 15 cm:

   | Probe | Board |
   |---|---|
   | GND | GND pad |
   | SWDIO | pad of MCU pin 34 (PA13) |
   | SWCLK | pad of MCU pin 37 (PA14) |

   **Do not connect 3.3 V or 5 V from the probe.** The board is powered from its own USB.
4. Check with a meter that the SWDIO and SWCLK pads are not shorted to each other, to GND or to 3.3 V.
5. Plug in the probe, then the board's USB.

There is no NRST pad. The script attaches to the running core and does not need reset.

## Commands

```sh
pip install pyocd
python tools/swd_backup.py check    # does the chip answer, does flash look like code
python tools/swd_backup.py dump     # flash read twice and compared, OTP and RAM, saved to tools/swd_dumps/<date>/
```

The script blocks every memory write below the core debug registers, so it cannot change the flash.
It uses pyOCD's generic `cortex_m` target on purpose: the HC32F460 target writes to chip registers when it connects.

## Never

- `unlock`, mass erase or chip erase, in any tool (ST-Link Utility, STM32CubeProgrammer, pyOCD). If the chip turns out to be protected, stop:
  removing protection normally erases the flash, bootloader included.
- Probing the MCU pins directly with meter probes. The QFN joints are delicate and pins 32, 33 and 34 (USB D-, D+, SWDIO) sit
  next to each other; a bridge there takes out both USB and SWD. Measure only on pads and connectors.

## Restoring

With a dump, `flash_1.bin` holds all 512 KB. The application part (from 0xC000) can go back through the factory bootloader with
`tools/flash_usb.py` (cut the file from 0xC000 and strip trailing 0xFF). Writing the bootloader itself back needs an SWD flash tool
and is not covered here.
