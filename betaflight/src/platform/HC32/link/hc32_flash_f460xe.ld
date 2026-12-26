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
 * HC32F460xE, 512 KB flash and 188 KB RAM, started by the factory bootloader of BetaFPV boards.
 *
 * 0x00000000  bootloader, never written by this firmware
 * 0x0000C000  this firmware, 448 KB, the area the bootloader erases and writes
 * 0x0007C000  settings of the stock firmware, left alone
 * 0x0007E000  Betaflight configuration, one 8 KB sector
 */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)        : ORIGIN = 0x0000C000, LENGTH = 448K
    FLASH_CONFIG (r)  : ORIGIN = 0x0007E000, LENGTH = 8K
    STACKRAM (rwx)    : ORIGIN = 0x1FFF8000, LENGTH = 8K
    RAM (rwx)         : ORIGIN = 0x1FFFA000, LENGTH = 180K - 64
    PERSISTENT (rw)   : ORIGIN = 0x20026FC0, LENGTH = 64
}

/* At the bottom of the RAM, so an overflow faults instead of overwriting data */
_stack_bottom = ORIGIN(STACKRAM);
_estack = ORIGIN(STACKRAM) + LENGTH(STACKRAM);
_Min_Stack_Size = LENGTH(STACKRAM);

__config_start = ORIGIN(FLASH_CONFIG);
__config_end = ORIGIN(FLASH_CONFIG) + LENGTH(FLASH_CONFIG);

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(1024);
        PROVIDE (isr_vector_table_base = .);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.rodata)
        *(.rodata*)
        *(.glue_7)
        *(.glue_7t)
        *(.eh_frame)
        KEEP (*(.init))
        KEEP (*(.fini))
        . = ALIGN(4);
        __boothop_start = .;
        KEEP (*(.boothop))
        . = ALIGN(4);
        __boothop_end = .;
        _etext = .;
    } >FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
    .ARM :
    {
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
    } >FLASH

    .pg_registry :
    {
        PROVIDE_HIDDEN (__pg_registry_start = .);
        KEEP (*(.pg_registry))
        KEEP (*(SORT(.pg_registry.*)))
        PROVIDE_HIDDEN (__pg_registry_end = .);
    } >FLASH
    .pg_resetdata :
    {
        PROVIDE_HIDDEN (__pg_resetdata_start = .);
        KEEP (*(.pg_resetdata))
        PROVIDE_HIDDEN (__pg_resetdata_end = .);
    } >FLASH

    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } >RAM AT> FLASH

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        __bss_start__ = _sbss;
        *(.bss)
        *(SORT_BY_ALIGNMENT(.bss*))
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
        __bss_end__ = _ebss;
        PROVIDE ( end = . );
        PROVIDE ( _end = . );
    } >RAM

    .persistent_data (NOLOAD) :
    {
        *(.persistent_data)
    } >PERSISTENT

    /DISCARD/ :
    {
        libc.a ( * )
        libm.a ( * )
        libgcc.a ( * )
    }

    .ARM.attributes 0 : { *(.ARM.attributes) }
}
