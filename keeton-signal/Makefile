CC ?= gcc
CFLAGS = -std=c99 -Wall -Wextra -Werror -O2 -Iinclude

.PHONY: all test sim firmware clean

all: test sim

build:
	mkdir -p build

build/test_controller: tests/test_controller.c src/controller.c include/*.h | build
	$(CC) $(CFLAGS) tests/test_controller.c src/controller.c -o $@

build/simulate: sim/simulate.c src/controller.c include/*.h | build
	$(CC) $(CFLAGS) sim/simulate.c src/controller.c -o $@ -lm

build/test_hal: tests/test_hal.c hal/mspm0/main.c src/controller.c include/*.h | build
	$(CC) $(CFLAGS) -Itests/mock tests/test_hal.c src/controller.c -o $@

test: build/test_controller build/test_hal
	./build/test_controller
	./build/test_hal

sim: build/simulate
	./build/simulate

clean:
	rm -rf build

# ---- MSPM0G3507 firmware (needs arm-none-eabi-gcc and TI's mspm0-sdk) ----
MSPM0_SDK ?= $(HOME)/mspm0-sdk
ARMCC = arm-none-eabi-gcc
ARMFLAGS = -mcpu=cortex-m0plus -mthumb -O2 -std=c99 -Wall -Wextra -Werror \
  -ffunction-sections -fdata-sections -D__MSPM0G3507__ -Iinclude \
  -I$(MSPM0_SDK)/source -I$(MSPM0_SDK)/source/third_party/CMSIS/Core/Include

firmware: build/keeton-signal.elf

build/keeton-signal.elf: hal/mspm0/main.c src/controller.c include/*.h | build
	$(ARMCC) $(ARMFLAGS) hal/mspm0/main.c src/controller.c \
	  $(MSPM0_SDK)/source/ti/devices/msp/m0p/startup_system_files/gcc/startup_mspm0g350x_gcc.c \
	  -T $(MSPM0_SDK)/source/ti/devices/msp/m0p/linker_files/gcc/mspm0g3507.lds \
	  -Wl,--gc-sections -nostartfiles --specs=nano.specs --specs=nosys.specs -o $@
	arm-none-eabi-size $@
