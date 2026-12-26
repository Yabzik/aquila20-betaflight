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

#define FC_TARGET_MCU     HC32F460

#define BOARD_NAME        AQUILA20HC32
#define MANUFACTURER_ID   BEFH

// The board is started by the factory bootloader
#define HC32_BETAFPV_BOOTLOADER

#define USE_ACC
#define USE_ACCGYRO_ICM42622P
#define USE_GYRO
#define USE_BARO
#define USE_BARO_SPI_DPS310
#define USE_FLASH
#define USE_FLASHFS
#define USE_FLASH_TOOLS
#define USE_FLASH_M25P16
#define USE_FLASH_W25Q128FV

#define SPI1_SCK_PIN         PA5
#define SPI1_SDI_PIN         PA6
#define SPI1_SDO_PIN         PA7
#define SPI3_SCK_PIN         PB7
#define SPI3_SDI_PIN         PB3
#define SPI3_SDO_PIN         PB6
#define SPI4_SCK_PIN         PB13
#define SPI4_SDI_PIN         PB14
#define SPI4_SDO_PIN         PB15

#define GYRO_1_SPI_INSTANCE  SPI3
#define GYRO_1_CS_PIN        PA15
#define GYRO_1_EXTI_PIN      PA3
#define GYRO_1_ALIGN         CW0_DEG

#define BARO_SPI_INSTANCE    SPI4
#define BARO_CS_PIN          PB10

// Footprint for an SPI flash, not fitted by the factory
#define FLASH_SPI_INSTANCE   SPI1
#define FLASH_CS_PIN         PA4

// EFM8BB51 ESCs, the stock firmware drives them with DShot600 too
#define MOTOR1_PIN           PB4
#define MOTOR2_PIN           PB5
#define MOTOR3_PIN           PB0
#define MOTOR4_PIN           PB1
#define DEFAULT_MOTOR_DSHOT_SPEED      MOTOR_PROTOCOL_DSHOT600

#define UART1_TX_PIN         PA8
#define UART1_RX_PIN         PA10
#define UART3_TX_PIN         PH2
#define UART3_RX_PIN         PC13

// Enables the built-in ELRS receiver, high from power-up like in the stock firmware
#define PINIO1_PIN           PB2
#define PINIO1_CONFIG        129    // push-pull output, inverted: high while the box is off

#define ADC_VBAT_PIN         PA0

#define SERIALRX_UART                  SERIAL_PORT_USART3
#define SERIALRX_PROVIDER              SERIALRX_CRSF
#define DEFAULT_RX_FEATURE             FEATURE_RX_SERIAL
#define MSP_DISPLAYPORT_UART           SERIAL_PORT_USART1
#define DEFAULT_VOLTAGE_METER_SOURCE   VOLTAGE_METER_ADC
#define DEFAULT_VOLTAGE_METER_SCALE    110
