# Aquila20 flight controller hardware (board V1.0)

Found by reading the stock firmware v2.3.8, photographing and probing one board.
**Confirmed** means read back from the chip, measured or probed. The rest is inferred from the stock firmware.

## Chips

| Part | Marking | Notes |
|---|---|---|
| MCU | F460JEUA | HDSC HC32F460JEUA, Cortex-M4F, 512 KB flash, 192 KB RAM, QFN48. Confirmed |
| Gyro / accelerometer | I423P | ICM-42622-P, WHO_AM_I 0x46. Confirmed |
| Barometer | A110 529 | Product ID 0x10 at register 0x0D: DPS310 family. Betaflight's DPS310 driver works |
| ESCs | 4 x BB51 F16G | Silicon Labs EFM8BB51, one per motor. Their firmware is unknown. They accept DShot600 (the stock firmware uses it too) |
| Power stage | 3002AL | dual MOSFETs, three per motor |
| Receiver | ESP8285 + SX1281 | ExpressLRS 2.4 GHz, talks CRSF to the MCU |
| Optical flow | black package with lens | PAA3905, ID 0xA2 / inverse 0x5D. Confirmed. No Betaflight driver in this port |
| Rangefinder | SHUL LDNK2 | answers at I2C 0x6C (not a VL53L1 at 0x29). Model unknown |
| Crystal | 8.000 MHz | confirmed |

The board has **no current sensor**. Use a virtual current meter.

## Pinout (HC32F460JEUA, QFN48)

| Pin | Port | Function |
|---|---|---|
| 40 | PB4 | Motor 1, rear right |
| 41 | PB5 | Motor 2, front right |
| 18 | PB0 | Motor 3, rear left |
| 19 | PB1 | Motor 4, front left |
| 2 | PC13 | USART3 RX, CRSF from the ELRS receiver (420 kbaud) |
| 1 | PH2 | USART3 TX, to the ELRS receiver |
| 20 | PB2 | ELRS receiver enable: must be **high**, otherwise the receiver is silent |
| 4 | PC15 | ELRS status input (the stock firmware times its blinks) |
| 29 | PA8 | USART1 TX to the video unit (MSP DisplayPort, 115200) |
| 31 | PA10 | USART1 RX from the video unit |
| 38 | PA15 | Gyro CS (SPI3) |
| 43 / 39 / 42 | PB7 / PB3 / PB6 | Gyro SCK / MISO / MOSI (SPI3) |
| 13 | PA3 | Gyro INT1 (probed; the stock firmware does not use it, this port does) |
| 21 | PB10 | Barometer CS (SPI4) |
| 25 | PB12 | Optical flow CS (SPI4) |
| 26 / 27 / 28 | PB13 / PB14 / PB15 | Barometer and optical flow SCK / MISO / MOSI (SPI4) |
| 14 | PA4 | SPI flash CS (SPI1), empty footprint |
| 15 / 16 / 17 | PA5 / PA6 / PA7 | SPI flash SCK / MISO / MOSI (SPI1) |
| 12 | PA2 | CS of a second IMU accelerometer (BMI088), footprint empty |
| 46 / 45 | PB9 / PB8 | Software I2C SCL / SDA, rangefinder |
| 3 | PC14 | WS2812 LED |
| 10 | PA0 | Battery voltage, 11:1 divider |
| 44 | PB11 | Button (also read by the bootloader at power-up) |
| 33 / 32 | PA12 / PA11 | USB D+ / D- |
| 30 | PA9 | USB VBUS |
| 34 / 37 | PA13 / PA14 | SWDIO / SWCLK |
| 7 | NRST | reset, **not** brought out to a pad |
| 5 / 6 | PH0 / PH1 | crystal |
| 11 | PA1 | no use found |

Motor order matches Betaflight's Quad X, and the spin direction is Betaflight's default (`yaw_motors_reversed = OFF`).

## Video connector (6 pin)

| Pin | Signal |
|---|---|
| 1 | power to the video unit, 5 V on this board |
| 2 | GND |
| 3 | video unit RX, from PA8 (FC TX) |
| 4 | video unit TX, to PA10 (FC RX) |
| 5 | GND |
| 6 | not used |

## Pads and empty footprints

- **SWD:** SWDIO (pin 34), SWCLK (pin 37), GND and 3.3 V have pads. NRST has none. See [SWD.md](SWD.md).
- **SPI NOR flash (8 pads plus a centre pad):** 1 CS = PA4, 2 DO = PA6, 3 WP = 3.3 V, 4 GND, 5 DI = PA7, 6 CLK = PA5, 7 HOLD = 3.3 V,
  8 VCC = 3.3 V. WSON-8 6 x 5 mm, pad rows 5.7 mm apart. A **W25Q128JVPIQ** (16 MB) fits and works as the blackbox.
  Pin 4 (GND) has no thermal relief and needs extra heat, see [LESSONS.md](LESSONS.md).
- **BMI088 (LGA-16, 3 x 4.5 mm), 7 + 7 + 1 + 1 pads:** the stock firmware knows the BMI088 (IDs 0x1E and 0x0F) and uses PA2 only as its
  accelerometer CS. Pad 12 (PA2) is wired to this footprint. Not used by this port.

## Things to clean before conformal coating
Before coating, mask USB, all connectors, the button, the SWD pads, the barometer hole and the windows of the flow sensor and the rangefinder.
