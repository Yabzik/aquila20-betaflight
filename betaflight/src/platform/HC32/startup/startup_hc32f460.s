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
 * HC32F460 vector table and reset handler.
 */

    .syntax unified
    .cpu cortex-m4
    .fpu fpv4-sp-d16
    .thumb

    .section .isr_vector,"a",%progbits
    .global g_pfnVectors
g_pfnVectors:
    .word _estack
    .word Reset_Handler
    .word NMI_Handler
    .word HardFault_Handler
    .word MemManage_Handler
    .word BusFault_Handler
    .word UsageFault_Handler
    .word 0, 0, 0, 0
    .word SVC_Handler
    .word DebugMon_Handler
    .word 0
    .word PendSV_Handler
    .word SysTick_Handler
    .word EIRQ0_Handler, EIRQ1_Handler, EIRQ2_Handler, EIRQ3_Handler
    .word EIRQ4_Handler, EIRQ5_Handler, EIRQ6_Handler, EIRQ7_Handler
    .word EIRQ8_Handler, EIRQ9_Handler, EIRQ10_Handler, EIRQ11_Handler
    .word EIRQ12_Handler, EIRQ13_Handler, EIRQ14_Handler, EIRQ15_Handler
    .word USBFS_Handler
    .word USART1_RX_Handler, USART1_TX_Handler, USART1_ERR_Handler
    .word USART3_RX_Handler, USART3_TX_Handler, USART3_ERR_Handler
    .rept 144 - 23
    .word Default_Handler
    .endr

    .section .text.Reset_Handler,"ax",%progbits
    .global Reset_Handler
    .type Reset_Handler, %function
    .thumb_func
Reset_Handler:
    cpsid i
    ldr   r0, =_estack
    msr   msp, r0
    ldr   r0, =0xE000ED08           /* VTOR */
    ldr   r1, =g_pfnVectors
    str   r1, [r0]
    dsb
    bl    SystemInit

    ldr   r0, =_sidata
    ldr   r1, =_sdata
    ldr   r2, =_edata
1:  cmp   r1, r2
    bhs   2f
    ldr   r3, [r0], #4
    str   r3, [r1], #4
    b     1b
2:  ldr   r1, =_sbss
    ldr   r2, =_ebss
    movs  r3, #0
3:  cmp   r1, r2
    bhs   4f
    str   r3, [r1], #4
    b     3b

    /* fill the stack so that its use can be measured */
4:  ldr   r1, =_stack_bottom
    mov   r2, sp
    ldr   r3, =0xA5A5A5A5
5:  cmp   r1, r2
    bhs   6f
    str   r3, [r1], #4
    b     5b
6:  bl    main
7:  b     7b
    .size Reset_Handler, .-Reset_Handler

    .section .text.Default_Handler,"ax",%progbits
    .type Default_Handler, %function
    .thumb_func
Default_Handler:
    b     Default_Handler
    .size Default_Handler, .-Default_Handler

    .macro weak_handler name
    .weak \name
    .thumb_set \name, Default_Handler
    .endm

    .irp name, NMI_Handler, HardFault_Handler, MemManage_Handler, BusFault_Handler, UsageFault_Handler, SVC_Handler, DebugMon_Handler, PendSV_Handler, SysTick_Handler, USBFS_Handler, USART1_RX_Handler, USART1_TX_Handler, USART1_ERR_Handler, USART3_RX_Handler, USART3_TX_Handler, USART3_ERR_Handler
    weak_handler \name
    .endr
    .irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
    weak_handler EIRQ\n\()_Handler
    .endr
