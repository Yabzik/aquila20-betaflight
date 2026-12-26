# The factory BetaFPV bootloader

Worked out from a read-only SWD dump of one board (stock firmware v2.3.8), checked in an emulator and on the board.
The bootloader occupies 0x0000-0xBFFF and is **not** included here. This port keeps it.

## Flash layout

| Address | Contents |
|---|---|
| 0x00000-0x0BFFF | BetaFPV bootloader (about 28 KB used) |
| 0x0C000-0x7BFFF | application, 448 KB, erased and written by the bootloader |
| 0x7C000-0x7DFFF | factory settings sector, about 520 bytes used. The stock firmware rewrites a few words at every start. Never erased by the bootloader. **Leave it alone** |
| 0x7E000-0x7FFFF | free; this port keeps the Betaflight configuration here |

Read protection was off on the board we looked at. OTP was empty.

## Start-up

1. Sets up clocks and SysTick, waits 100 ms, reads the button on PB11.
2. Button released: reads the first word at 0xC000 (stack pointer). If `0x1FFF8000 < SP <= 0x20027000`, it loads MSP and jumps to the
   address in the second word.
3. Button pressed, or the stack pointer is invalid: turns the LED (PC14) white, starts USB and waits for an update.

There is no signature, checksum or version check: any image linked for 0xC000 runs.
Before the jump interrupts stay enabled, SysTick keeps running and VTOR is not changed. The application has to disable interrupts,
stop SysTick, set VTOR = 0xC000 and configure the clocks again (`system_hc32f460.c` does this).

If an update was interrupted and the first word is erased, the board stays in the bootloader after a reset.

## Update protocol (USB CDC, VID:PID 0493:5740)

- First byte `0x01`: erase 56 sectors of 8 KB, 0xC000-0x7BFFF. The settings sector at 0x7C000 is not erased.
- The bootloader answers `C`. Then packets like XMODEM-1K: `02 n ~n`, 1024 data bytes, CRC16 big-endian. Reply `06`.
- **The CRC16 (poly 0x1021, init 0) covers only the first 1023 of the 1024 bytes.** Standard XMODEM tools will fail.
- End: `04` padded to 1029 bytes. A lone `04` is ignored. Then it resets.
- On a CRC error it sends `C` and restarts writing at 0xC000 **without erasing again**. Safer to power-cycle and start over.
- The packet number is only checked against its inverse, not for sequence. Write results and the upper bound are not checked:
  the image must be at most 448 KB.
- First byte `0x05`: packets are forwarded to USART1 (the video connector), probably for updating the video unit. Not used here.

`tools/flash_usb.py` implements the `0x01` path.

## Entering the bootloader without the button

Betaflight's `bl` command works on this port. Because the bootloader only enters update mode when the button is held,
the firmware repeats the bootloader's own start-up calls and jumps into its `main()` right after the button test:

- 0x3A68 enables the FPU (otherwise a HardFault when the UART baud rate is computed);
- 0x399C, after the data initialisation, sets the core clock variable (otherwise it erases the app and hangs in its first delay);
- then continues at 0x48E8.

These addresses only fit this one bootloader build. The firmware first compares the initial vector table words and one instruction
(`isKnownBootloader()` in `system_hc32f460.c`) and, if they do not match, simply resets. In that case use the button.
The hop runs from RAM at 0x20021000 because the bootloader's RAM overlaps Betaflight's.
