TARGET := lighting_ch32
TARGET_MCU := CH32V003

# ch32v003fun is an external build dependency; it is not vendored in this repository.
# Also requires a RISC-V GCC (rv32ec) and minichlink for flashing.
CH32FUN ?= C:/Users/immml/develop/ch32v003fun/ch32fun
HOST_CC ?= gcc
PYTHON ?= python

ADDITIONAL_C_FILES := src/keys.c src/power_fsm.c src/frame.c src/ws2812.c \
	src/battery_led.c src/pmic.c src/i2c_slave.c src/control_service.c \
	src/drv/soft_i2c.c
EXTRA_CFLAGS += -I. -Isrc -Isrc/drv

include $(CH32FUN)/ch32fun.mk

HOST_TEST := build-host/test_ch32_logic.exe
HOST_SOURCES := src/frame.c src/keys.c src/power_fsm.c src/battery_led.c \
	src/pmic.c src/control_service.c tests/host/test_ch32_logic.c
HOST_CFLAGS := -std=c11 -Wall -Wextra -Werror -Isrc -Isrc/drv

clean : cv_clean
	-$(RMDIR) build-host

# Requires a WCH-LinkE on SWIO (PD1) and minichlink on PATH.
MINICHLINK ?= C:/Users/immml/develop/ch32v003fun/minichlink/minichlink.exe

info :
	$(MINICHLINK) -i

flash : $(TARGET).bin
	$(MINICHLINK) -w $(TARGET).bin flash -b

recover :
	$(MINICHLINK) -u -b

# Host-only tests: compile the real C logic with mocked I2C backends.
test : $(HOST_TEST)
	$(PYTHON) -m unittest discover -s tests -v
	$(HOST_TEST)

$(HOST_TEST) : $(HOST_SOURCES)
	@mkdir -p build-host
	$(HOST_CC) $(HOST_CFLAGS) $(HOST_SOURCES) -o $(HOST_TEST)

# Cross-build plus a hard memory budget for CH32V003F4U6 (16 KiB flash, 2 KiB SRAM).
check : $(TARGET).elf
	$(PREFIX)-size $(TARGET).elf
	@$(PREFIX)-size $(TARGET).elf | awk 'NR==2 { text=$$1; data=$$2; bss=$$3; \
		if (text+data > 16384) { print "FLASH budget exceeded: " text+data " > 16384"; exit 1 } \
		if (data+bss > 2048) { print "RAM budget exceeded: " data+bss " > 2048"; exit 1 } \
		print "Budget OK: flash=" text+data " RAM=" data+bss }'

.PHONY: clean info flash recover test check
