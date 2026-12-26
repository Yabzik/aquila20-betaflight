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

#include <stdint.h>

#include "platform.h"

#include "config/config_streamer.h"
#include "config/config_streamer_impl.h"
#include "drivers/system.h"

#if defined(CONFIG_IN_FLASH)

static uint32_t savedReadMode;

static bool flashWait(void)
{
    // The bus is held while the flash is busy, so this loop normally runs once
    const uint32_t start = getCycleCounter();
    while (!(EFM->FSR & EFM_FSR_RDY)) {
        if (getCycleCounter() - start > SystemCoreClock / 10) {
            return false;
        }
    }
    const bool ok = !(EFM->FSR & EFM_FSR_ERRORS);
    EFM->FSCLR = EFM_FSR_ERRORS | EFM_FSR_OPTEND;
    return ok;
}

static bool flashOperation(uint32_t mode, uint32_t address, uint32_t value)
{
    EFM->FSCLR = EFM_FSR_ERRORS | EFM_FSR_OPTEND;
    EFM->FWMC = EFM_FWMC_PEMODE | mode;
    *(__IO uint32_t *)address = value;
    const bool ok = flashWait();
    EFM->FWMC = EFM_FWMC_PEMODE;
    return ok;
}

void configUnlock(void)
{
    EFM->FAPRT = 0x0123;
    EFM->FAPRT = 0x3210;
    savedReadMode = EFM->FRMC;
    EFM->FRMC = savedReadMode & ~EFM_FRMC_CACHE;
    EFM->FWMC = EFM_FWMC_PEMODE;
}

configStreamerResult_e configLock(void)
{
    EFM->FWMC = 0;
    EFM->FRMC = (savedReadMode & ~EFM_FRMC_CACHE) | EFM_FRMC_CRST;
    EFM->FRMC = savedReadMode;
    EFM->FAPRT = 0;
    return CONFIG_RESULT_SUCCESS;
}

void configClearFlags(void)
{
    EFM->FSCLR = EFM_FSR_ERRORS | EFM_FSR_OPTEND;
}

configStreamerResult_e configWriteWord(uintptr_t address, config_streamer_buffer_type_t *buffer)
{
    STATIC_ASSERT(CONFIG_STREAMER_BUFFER_SIZE == sizeof(uint32_t), "CONFIG_STREAMER_BUFFER_SIZE does not match written size");

    // Nothing outside the config sector may ever be written
    if (address < (uintptr_t)&__config_start || address + sizeof(uint32_t) > (uintptr_t)&__config_end || address % sizeof(uint32_t)) {
        return CONFIG_RESULT_ADDRESS_INVALID;
    }

    if (address % FLASH_PAGE_SIZE == 0 && !flashOperation(EFM_FWMC_PEMOD_ERASE, address, 0)) {
        return CONFIG_RESULT_FAILURE;
    }
    if (!flashOperation(EFM_FWMC_PEMOD_PROGRAM, address, *buffer) || *(__IO uint32_t *)address != *buffer) {
        return CONFIG_RESULT_FAILURE;
    }
    return CONFIG_RESULT_SUCCESS;
}

#endif // CONFIG_IN_FLASH
