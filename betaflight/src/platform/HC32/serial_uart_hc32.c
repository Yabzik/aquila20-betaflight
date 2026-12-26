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

/*
 * USART driver, interrupt based. Half duplex and inverted signals are not supported.
 */

#include <stdbool.h>
#include <stdint.h>

#include "platform.h"

#ifdef USE_UART

#include "common/maths.h"
#include "common/utils.h"

#include "drivers/io.h"
#include "drivers/nvic.h"
#include "drivers/serial.h"
#include "drivers/serial_impl.h"
#include "drivers/serial_uart.h"
#include "drivers/serial_uart_impl.h"

#define USART_SR_PE         (1U << 0)
#define USART_SR_FE         (1U << 1)
#define USART_SR_ORE        (1U << 3)
#define USART_SR_RXNE       (1U << 5)
#define USART_SR_TXE        (1U << 7)
#define USART_CR1_RE        (1U << 2)
#define USART_CR1_TE        (1U << 3)
#define USART_CR1_RIE       (1U << 5)
#define USART_CR1_TXEIE     (1U << 7)
#define USART_CR1_PCE       (1U << 10)  // even parity, PS = 0
#define USART_CR1_CLEAR     ((1U << 16) | (1U << 17) | (1U << 19) | (1U << 20)) // parity, frame, overrun, timeout flags
#define USART_CR1_FBME      (1U << 29)
#define USART_CR1_SBS       (1U << 31)  // start bit on a falling edge
#define USART_CR2_STOP_2    (1U << 13)

// irqn is the first of three consecutive interrupts: receive, transmit, error
const uartHardware_t uartHardware[UARTDEV_COUNT] = {
#ifdef USE_UART1
    {
        .identifier = SERIAL_PORT_USART1,
        .reg = (usartResource_t *)USART1,
        .rxPins = { { DEFIO_TAG_E(PA10), 0x21 } },
        .txPins = { { DEFIO_TAG_E(PA8), 0x20 } },
        .irqn = USART1_RX_IRQn,
        .txPriority = NVIC_PRIO_SERIALUART1_TXDMA,
        .rxPriority = NVIC_PRIO_SERIALUART1,
        .txBuffer = uart1TxBuffer,
        .rxBuffer = uart1RxBuffer,
        .txBufferSize = sizeof(uart1TxBuffer),
        .rxBufferSize = sizeof(uart1RxBuffer),
    },
#endif
#ifdef USE_UART3
    {
        .identifier = SERIAL_PORT_USART3,
        .reg = (usartResource_t *)USART3,
        .rxPins = { { DEFIO_TAG_E(PC13), 0x21 } },
        .txPins = { { DEFIO_TAG_E(PH2), 0x20 } },
        .irqn = USART3_RX_IRQn,
        .txPriority = NVIC_PRIO_SERIALUART3,
        .rxPriority = NVIC_PRIO_SERIALUART3,
        .txBuffer = uart3TxBuffer,
        .rxBuffer = uart3RxBuffer,
        .txBufferSize = sizeof(uart3TxBuffer),
        .rxBufferSize = sizeof(uart3RxBuffer),
    },
#endif
};

static USART_TypeDef *uartRegs(const uartPort_t *uartPort)
{
    return (USART_TypeDef *)uartPort->USARTx;
}

// baud = clock / (16 * (integer + 1)) * (128 + fraction) / 256, the last factor only with FBME
static uint32_t uartSetBaud(USART_TypeDef *usart, uint32_t baudRate)
{
    uint32_t clock = HC32_PCLK1_HZ;
    uint32_t prescaler = 0;

    if (baudRate == 0) {
        baudRate = 115200;
    }
    while (clock / (16 * baudRate) > 256 && prescaler < 3) {
        clock /= 4;
        prescaler++;
    }

    const uint32_t divisor = constrain(clock / (16 * baudRate), 1, 256);
    const uint32_t factor = ((uint64_t)baudRate * 16 * divisor * 256 + clock / 2) / clock;

    usart->PR = prescaler;
    if (factor >= 256) {
        usart->BRR = (divisor - 1) << 8;
        return 0;
    }
    usart->BRR = ((divisor - 1) << 8) | (factor > 128 ? factor - 128 : 0);
    return USART_CR1_FBME;
}

void uartReconfigure(uartPort_t *uartPort)
{
    USART_TypeDef *usart = uartRegs(uartPort);

    usart->CR1 = USART_CR1_SBS | USART_CR1_CLEAR;
    usart->CR2 = (uartPort->port.options & SERIAL_STOPBITS_2) ? USART_CR2_STOP_2 : 0;
    usart->CR3 = 0;

    uint32_t cr1 = USART_CR1_SBS | uartSetBaud(usart, uartPort->port.baudRate);
    if (uartPort->port.options & SERIAL_PARITY_EVEN) {
        cr1 |= USART_CR1_PCE;
    }
    usart->CR1 = cr1;

    if (uartPort->port.mode & MODE_RX) {
        cr1 |= USART_CR1_RE | USART_CR1_RIE;
    }
    if (uartPort->port.mode & MODE_TX) {
        cr1 |= USART_CR1_TE;
    }
    usart->CR1 = cr1;
}

// The transmit interrupt is an event, raised when TXE becomes set. TXE is already set when the line is idle, so the
// first byte needs a software request.
void uartEnableTxInterrupt(uartPort_t *uartPort)
{
    const uartDevice_t *uartDev = container_of(uartPort, uartDevice_t, port);
    const IRQn_Type txIrq = (IRQn_Type)(uartDev->hardware->irqn + 1);

    NVIC_DisableIRQ(txIrq);
    uartRegs(uartPort)->CR1 |= USART_CR1_TXEIE;
    NVIC_SetPendingIRQ(txIrq);
    NVIC_EnableIRQ(txIrq);
}

bool checkUsartTxOutput(uartPort_t *s)
{
    UNUSED(s);
    return true;
}

void uartTxMonitor(uartPort_t *s)
{
    UNUSED(s);
}

uartPort_t *serialUART(uartDevice_t *uartdev, uint32_t baudRate, portMode_e mode, portOptions_e options)
{
    uartPort_t *s = &uartdev->port;
    const uartHardware_t *hardware = uartdev->hardware;

    if (options & (SERIAL_BIDIR | SERIAL_INVERTED)) {
        return NULL;
    }

    s->port.vTable = uartVTable;
    s->port.baudRate = baudRate;
    s->port.rxBuffer = hardware->rxBuffer;
    s->port.txBuffer = hardware->txBuffer;
    s->port.rxBufferSize = hardware->rxBufferSize;
    s->port.txBufferSize = hardware->txBufferSize;
    s->USARTx = hardware->reg;
    s->checkUsartTxOutput = checkUsartTxOutput;
    uartdev->txPinState = TX_PIN_IGNORE;

    const bool isUart1 = hardware->identifier == SERIAL_PORT_USART1;
    PWC_FCG1 &= ~(isUart1 ? FCG1_USART1 : FCG1_USART3);

    const serialPortIdentifier_e identifier = s->port.identifier;
    const int ownerIndex = serialOwnerIndex(identifier);
    const resourceOwner_e ownerTxRx = serialOwnerTxRx(identifier); // rx is always +1

    const IO_t txIO = IOGetByTag(uartdev->tx.pin);
    const IO_t rxIO = IOGetByTag(uartdev->rx.pin);
    if ((mode & MODE_TX) && txIO) {
        IOInit(txIO, ownerTxRx, ownerIndex);
        IOConfigGPIOAF(txIO, IOCFG_AF_PP, uartdev->tx.af);
    }
    if ((mode & MODE_RX) && rxIO) {
        IOInit(rxIO, ownerTxRx + 1, ownerIndex);
        IOConfigGPIOAF(rxIO, IOCFG_AF_PP_UP, uartdev->rx.af);
    }

    const IRQn_Type irqn = (IRQn_Type)hardware->irqn;
    hc32IrqAssign(irqn, isUart1 ? INT_SRC_USART1_RI : INT_SRC_USART3_RI, hardware->rxPriority);
    hc32IrqAssign((IRQn_Type)(irqn + 1), isUart1 ? INT_SRC_USART1_TI : INT_SRC_USART3_TI, hardware->txPriority);
    hc32IrqAssign((IRQn_Type)(irqn + 2), isUart1 ? INT_SRC_USART1_EI : INT_SRC_USART3_EI, hardware->rxPriority);
    return s;
}

static void uartRxIrq(uartDeviceIdx_e device)
{
    uartPort_t *s = &uartDevice[device].port;
    USART_TypeDef *usart = uartRegs(s);

    while (usart->SR & USART_SR_RXNE) {
        const uint8_t data = usart->RDR;
        if (s->port.rxCallback) {
            s->port.rxCallback(data, s->port.rxCallbackData);
        } else {
            s->port.rxBuffer[s->port.rxBufferHead] = data;
            s->port.rxBufferHead = (s->port.rxBufferHead + 1) % s->port.rxBufferSize;
        }
    }
    __DSB();
}

static void uartTxIrq(uartDeviceIdx_e device)
{
    uartPort_t *s = &uartDevice[device].port;
    USART_TypeDef *usart = uartRegs(s);

    if (usart->SR & USART_SR_TXE) {
        if (s->port.txBufferTail != s->port.txBufferHead) {
            usart->TDR = s->port.txBuffer[s->port.txBufferTail];
            s->port.txBufferTail = (s->port.txBufferTail + 1) % s->port.txBufferSize;
        } else {
            usart->CR1 &= ~USART_CR1_TXEIE;
        }
    }
    __DSB();
}

static void uartErrorIrq(uartDeviceIdx_e device)
{
    USART_TypeDef *usart = uartRegs(&uartDevice[device].port);

    if (usart->SR & (USART_SR_PE | USART_SR_FE | USART_SR_ORE)) {
        (void)usart->RDR;
        usart->CR1 |= USART_CR1_CLEAR;
    }
    __DSB();
}

#define UART_IRQ_HANDLERS(n) \
    void USART##n##_RX_Handler(void); \
    void USART##n##_TX_Handler(void); \
    void USART##n##_ERR_Handler(void); \
    FAST_IRQ_HANDLER void USART##n##_RX_Handler(void) { uartRxIrq(UARTDEV_##n); } \
    FAST_IRQ_HANDLER void USART##n##_TX_Handler(void) { uartTxIrq(UARTDEV_##n); } \
    void USART##n##_ERR_Handler(void) { uartErrorIrq(UARTDEV_##n); }

#ifdef USE_UART1
UART_IRQ_HANDLERS(1)
#endif
#ifdef USE_UART3
UART_IRQ_HANDLERS(3)
#endif

#endif // USE_UART
