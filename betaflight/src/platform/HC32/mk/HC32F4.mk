#
# HC32F4 Make file include
#
# The drivers are written against registers, no vendor library is needed.
#

PLATFORM_SDK := arm

CMSIS_DIR       := $(LIB_MAIN_DIR)/CMSIS

STARTUP_SRC     = HC32/startup/startup_hc32f460.s

INCLUDE_DIRS    := $(INCLUDE_DIRS) \
                   $(TARGET_PLATFORM_DIR) \
                   $(TARGET_PLATFORM_DIR)/include \
                   $(PLATFORM_DIR)/common/stm32 \
                   $(CMSIS_DIR)/Core/Include

LD_SCRIPT       = $(LINKER_DIR)/hc32_flash_f460xe.ld

ARCH_FLAGS      = -mthumb -mcpu=cortex-m4 -march=armv7e-m -mfloat-abi=hard -mfpu=fpv4-sp-d16

MCU_COMMON_SRC = \
            common/stm32/system.c \
            common/stm32/debug_pin.c \
            common/stm32/fault_handlers.c \
            common/stm32/serial_uart_pinconfig.c \
            drivers/accgyro/accgyro_mpu.c \
            drivers/adc.c \
            drivers/bus_spi_config.c \
            drivers/inverter.c \
            drivers/serial_pinconfig.c \
            drivers/usb_io.c \
            HC32/adc_hc32.c \
            HC32/bus_spi_hc32.c \
            HC32/config_flash_hc32.c \
            HC32/exti_hc32.c \
            HC32/io_hc32.c \
            HC32/motor_hc32.c \
            HC32/persistent_hc32.c \
            HC32/serial_uart_hc32.c \
            HC32/serial_usb_vcp_hc32.c \
            HC32/system_hc32f460.c

SPEED_OPTIMISED_SRC += \
            common/stm32/system.c \
            HC32/bus_spi_hc32.c \
            HC32/exti_hc32.c \
            HC32/motor_hc32.c

SIZE_OPTIMISED_SRC += \
            drivers/bus_spi_config.c \
            drivers/inverter.c \
            drivers/serial_pinconfig.c \
            common/stm32/serial_uart_pinconfig.c
