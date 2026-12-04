TARGET := lighting_ch32
TARGET_MCU := CH32V003

# ch32v003fun is an external build dependency; it is not vendored in this repository.
# Also requires riscv-none-elf-gcc (xPack) and minichlink on PATH for flashing.
CH32FUN ?= C:/Users/immml/develop/ch32v003fun/ch32fun

ADDITIONAL_C_FILES := src/keys.c src/power_fsm.c src/frame.c src/ws2812.c \
	src/pmic.c src/i2c_slave.c src/control_service.c src/drv/soft_i2c.c
EXTRA_CFLAGS += -I. -Isrc -Isrc/drv

include $(CH32FUN)/ch32fun.mk

clean : cv_clean

# Requires a WCH-LinkE on SWIO (PD1) and minichlink on PATH.
MINICHLINK ?= C:/Users/immml/develop/ch32v003fun/minichlink/minichlink.exe

info :
	$(MINICHLINK) -i

flash : $(TARGET).bin
	$(MINICHLINK) -w $(TARGET).bin flash -b

recover :
	$(MINICHLINK) -u -b

.PHONY: clean info flash recover
