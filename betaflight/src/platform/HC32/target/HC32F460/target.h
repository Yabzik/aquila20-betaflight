/*
 * This file is part of Betaflight.
 *
 * Betaflight is free software. You can redistribute this software
 * and/or modify this software under the terms of the GNU General
 * Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later
 * version.
 *
 * Betaflight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#ifndef TARGET_BOARD_IDENTIFIER
#define TARGET_BOARD_IDENTIFIER "H460"
#endif

#define USE_VCP

#define USE_UART1
#define USE_UART3

/*
 * Pins not listed here cannot be configured by anything:
 *   PA9, PA11, PA12     USB
 *   PA13, PA14          SWD
 */
#define TARGET_IO_PORTA         0x85ff
#define TARGET_IO_PORTB         0xffff
#define TARGET_IO_PORTC         0xe000
#define TARGET_IO_PORTH         0x0004

#define USE_SPI
#define USE_SPI_DEVICE_1
#define USE_SPI_DEVICE_3
#define USE_SPI_DEVICE_4

#define USE_EXTI
#define USE_GYRO_EXTI

#define USE_ADC

#define USE_PWM_OUTPUT          // no analog output, see motor_hc32.c
#define USE_DSHOT

#define CONFIG_IN_FLASH
#define FLASH_PAGE_SIZE         ((uint32_t)0x2000)

// No drivers for these yet
#undef USE_DMA
#undef USE_TIMER
#undef USE_DSHOT_BITBANG
#undef USE_DSHOT_TELEMETRY
#undef USE_DSHOT_TELEMETRY_STATS
#undef USE_DSHOT_DMAR
#undef USE_BEEPER
#undef USE_SERVOS
#undef USE_LED_STRIP
#undef USE_LED_STRIP_STATUS_MODE
#undef USE_TRANSPONDER
#undef USE_CAMERA_CONTROL
#undef USE_ESCSERIAL
#undef USE_ESC_SENSOR
#undef USE_SERIAL_4WAY_BLHELI_INTERFACE
#undef USE_SERIAL_4WAY_BLHELI_BOOTLOADER
#undef USE_SERIAL_4WAY_SK_BOOTLOADER
#undef USE_I2C
#undef USE_RPM_FILTER
#undef USE_DYN_IDLE
#undef USE_RX_PPM
#undef USE_RX_PWM
#undef USE_RX_SPI
#undef USE_USB_MSC
#undef USE_SDCARD

// One-wire telemetry needs a half-duplex UART
#undef USE_TELEMETRY_SMARTPORT
#undef USE_TELEMETRY_FRSKY_HUB
#undef USE_TELEMETRY_SRXL
