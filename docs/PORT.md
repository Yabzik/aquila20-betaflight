# How the port is built

## Shape

- A new platform folder, `src/platform/HC32/`, next to Betaflight's STM32, AT32, APM32 and others. Nothing in `src/main` is changed,
  so the flight code, filters, OSD and CLI are stock Betaflight 2026.12.2.
- The board is an ordinary Betaflight config (`config/AQUILA20HC32/config.h`), as it would live in the betaflight/config repository
  under the manufacturer ID BEFH.
- No vendor library: all drivers are written against the registers from the HC32F460 reference manual.
  `include/hc32f460.h` defines only the registers the drivers use.
- The application is linked for 0xC000 behind the factory bootloader, 448 KB, with the Betaflight configuration in
  the last 8 KB sector (0x7E000). The factory settings sector at 0x7C000 is outside the image and never written.
- About 3,100 lines in the platform folder. Other platforms are 10-24 thousand lines, mostly descriptions and vendor code.

## Drivers

| File | What it does |
|---|---|
| `system_hc32f460.c` | Clean-up after the bootloader (interrupts, SysTick, VTOR), clocks: 8 MHz crystal, 200 MHz core, 48 MHz USB. Reset, `bl` hop into the bootloader |
| `startup/startup_hc32f460.s`, `link/hc32_flash_f460xe.ld` | Vector table, memory layout for 0xC000 |
| `io_hc32.c`, `exti_hc32.c` | GPIO with the HC32 pin function select, external interrupts (gyro data ready) |
| `bus_spi_hc32.c` | SPI master, polled (no DMA yet) |
| `serial_uart_hc32.c` | USART, interrupt driven. No half duplex or inversion |
| `serial_usb_vcp_hc32.c` | USB CDC ACM on the DWC2 full-speed core, slave mode |
| `adc_hc32.c` | ADC1, software-started scans (battery voltage) |
| `motor_hc32.c` | DShot150/300/600 for up to 8 motors on one GPIO port, see below |
| `config_flash_hc32.c` | Erase and program of the configuration sector |
| `persistent_hc32.c` | RAM that survives a reset (reset reason, bootloader request) |

### DShot

Built the same way as the stock firmware: timer A unit 3 overflows three times per bit, and each overflow makes DMA1 channel 0 write one
prepared word to the port's set and reset registers. Slot 1 raises all lines, slot 2 drops the lines that send a zero, slot 3 drops the rest.
The channel stops itself after the last word, so a frame needs no interrupt and the lines end low.
Motors are PB4, PB5, PB0, PB1 (M1..M4).

## How it was verified

| What | How | Result |
|---|---|---|
| Boot through the factory bootloader | power-up, `bl`, reflash cycles | works; the bootloader and the 0x7C000 sector were compared over SWD afterwards, untouched apart from the words the stock firmware itself rewrites |
| USB, CLI, MSP | Configurator, scripted CLI | 29 KB `dump all` in 0.16 s |
| Gyro and acc | ICM-42622-P, interrupt on PA3 | 8 kHz, about 41-43 % CPU; axes confirmed by rotating the board (`CW0_DEG`); 1 g = 2005 of 2048 |
| Barometer | DPS310 driver | works |
| UART baud rates | compared with the stock register values (BRR 0x1CF9 = 420 kbaud, 0x6BFE = 115 kbaud) | match |
| Receiver | CRSF at 249 Hz | channel order AETR, all channels 988-2012, directions right |
| OSD | MSP DisplayPort to a BetaFPV P1 air unit, VR04 goggles | layout and the full font visible; the air unit asks for MSP 2, 101, 105, 130 |
| DShot timing | a self-test build read its own output pins back | 4 packets without errors; bit 1.68 us, zero 0.56-0.58 us, one 1.08-1.12 us, lines low after a frame |
| Motors | battery, no propellers | all four spin, order and direction match Quad X; arm, disarm and failsafe (1.4 s) stop them |
| Stabilisation sign | armed on USB, tilted by hand | the low side gets more throttle |
| Turtle | motor commands logged | stick forward: motors 2 and 4, left: 3 and 4, right: 1 and 2, up to 1364 |
| Settings | save, reboot, read back | survive reboots and reflashing |
| Blackbox | after soldering a W25Q128 | full write and read-back test without errors (114 s); real logs recorded and decoded |
| Flight | indoors and outdoors | see [FLIGHT_TEST.md](FLIGHT_TEST.md) |

## Not done

- **Bidirectional DShot**, so no RPM filter, no dynamic idle and no motor telemetry. The ESCs are EFM8BB51, which Bluejay supports,
  but their current firmware is unknown and was not touched.
- WS2812 LED on PC14 (`USE_LED_STRIP` off).
- I2C (the rangefinder at 0x6C on PB9/PB8 is on a software I2C bus in the stock firmware).
- The PAA3905 optical flow sensor (no Betaflight driver).
- Beeper, one-wire (half-duplex) UART telemetry, inverted UART, SPI DMA, timers for anything but DShot.
- The BMI088 variant of the board.
- USB uses VID:PID 0483:5740 like every Betaflight board, so Configurator recognises it.
