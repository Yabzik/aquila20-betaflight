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
 * Persistent objects in RAM that the startup code does not clear. They survive a reset but not a power cycle.
 * The region is above the RAM the factory bootloader uses.
 */

#include <stdint.h>
#include <string.h>

#include "platform.h"

#include "drivers/persistent.h"

#define PERSISTENT_OBJECT_MAGIC_VALUE (('B' << 24)|('e' << 16)|('f' << 8)|('1' << 0))

static __attribute__((section(".persistent_data"))) __IO uint32_t persistentStore[PERSISTENT_OBJECT_COUNT];

void persistentObjectInit(void)
{
    if (persistentStore[PERSISTENT_OBJECT_MAGIC] != PERSISTENT_OBJECT_MAGIC_VALUE) {
        for (unsigned i = 0; i < PERSISTENT_OBJECT_COUNT; i++) {
            persistentStore[i] = 0;
        }
        persistentStore[PERSISTENT_OBJECT_MAGIC] = PERSISTENT_OBJECT_MAGIC_VALUE;
    }
}

uint32_t persistentObjectRead(persistentObjectId_e id)
{
    return persistentStore[id];
}

void persistentObjectWrite(persistentObjectId_e id, uint32_t value)
{
    persistentStore[id] = value;
    __DSB();
}
