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

#if defined(HC32F460)

#include "hc32f460.h"

typedef enum { DISABLE = 0, ENABLE = !DISABLE } FunctionalState;

// Not implemented on this platform, the types only satisfy shared headers
#define DMA_TypeDef                 void*
#define DMA_InitTypeDef             uint32_t
#define TIM_OCInitTypeDef           void*
#define TIM_ICInitTypeDef           void*

// Used by platform/common/stm32/system.c
typedef struct {
    uint32_t SYSCLK_Frequency;
} RCC_ClocksTypeDef;
void RCC_GetClocksFreq(RCC_ClocksTypeDef *clocks);

#define U_ID_0                      (EFM->UQID[0])
#define U_ID_1                      (EFM->UQID[1])
#define U_ID_2                      (EFM->UQID[2])

#define GPIO_PIN_RESET              0

#endif // HC32F460

#define USE_PERSISTENT_OBJECTS
#define USE_LATE_TASK_STATISTICS
#define USE_DYN_NOTCH_FILTER

#define TASK_GYROPID_DESIRED_PERIOD 1000 // 1000us = 1kHz
#define SCHEDULER_DELAY_LIMIT       100
#define DEFAULT_CPU_OVERCLOCK       0

#define FAST_IRQ_HANDLER            FAST_CODE
#define DMA_DATA_ZERO_INIT
#define DMA_DATA
#define STATIC_DMA_DATA_AUTO        static
#define DMA_RAM
#define DMA_RW_AXI
#define DMA_RAM_R
#define DMA_RAM_W
#define DMA_RAM_RW

// ioConfig_t bits. The chip has no internal pull-down.
#define HC32_IOCFG_OUT              0x01
#define HC32_IOCFG_OD               0x02
#define HC32_IOCFG_PU               0x04
#define HC32_IOCFG_FAST             0x08

#define IOCFG_OUT_PP                (HC32_IOCFG_OUT)
#define IOCFG_OUT_OD                (HC32_IOCFG_OUT | HC32_IOCFG_OD)
#define IOCFG_AF_PP                 (HC32_IOCFG_FAST)
#define IOCFG_AF_PP_PD              (HC32_IOCFG_FAST)
#define IOCFG_AF_PP_UP              (HC32_IOCFG_FAST | HC32_IOCFG_PU)
#define IOCFG_AF_OD                 (HC32_IOCFG_FAST | HC32_IOCFG_OD)
#define IOCFG_IPD                   0
#define IOCFG_IPU                   (HC32_IOCFG_PU)
#define IOCFG_IN_FLOATING           0

#define SPI_IO_CS_CFG               (HC32_IOCFG_OUT | HC32_IOCFG_FAST)
#define SPI_IO_CS_HIGH_CFG          (HC32_IOCFG_PU)

#define USE_TIMER_AF                // IOConfigGPIOAF() exists
#define I2CDEV_COUNT                3

#define SPIDEV_COUNT                4
#define MAX_SPI_PIN_SEL             1
#define SPI_TRAIT_AF_PIN            1

#define UART_TX_BUFFER_ATTRIBUTE
#define UART_RX_BUFFER_ATTRIBUTE
#define UART_TRAIT_AF_PIN           1
#define SERIAL_TRAIT_PIN_CONFIG     1
#define UARTHARDWARE_MAX_PINS       1

#define FLASH_CONFIG_BUFFER_TYPE    uint32_t

// NVIC priority utility macros: 2 bits of preemption, 2 bits of subpriority
#define NVIC_PRIORITY_GROUPING      0x500
#define NVIC_BUILD_PRIORITY(base,sub) (((((base)<<(4-(7-(NVIC_PRIORITY_GROUPING>>8))))|((sub)&(0x0f>>(7-(NVIC_PRIORITY_GROUPING>>8)))))<<4)&0xf0)
#define NVIC_PRIORITY_BASE(prio) (((prio)>>(4-(7-(NVIC_PRIORITY_GROUPING>>8))))>>4)
#define NVIC_PRIORITY_SUB(prio) (((prio)>>4)&(0x0f>>(7-(NVIC_PRIORITY_GROUPING>>8))))
