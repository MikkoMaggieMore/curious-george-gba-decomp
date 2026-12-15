ARM_PREFIX ?= arm-none-eabi-
CXX_ARM ?= $(ARM_PREFIX)g++
OBJCOPY_ARM ?= $(ARM_PREFIX)objcopy

SHA1 := $(shell command -v sha1sum >/dev/null 2>&1 && echo sha1sum || echo "shasum -a 1")

SRCS := $(wildcard src/*/*.cpp)

ARMFLAGS := -mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -std=c++17 -fno-exceptions -fno-rtti \
            -fno-strict-aliasing -fno-delete-null-pointer-checks -Wall -Iinclude -MMD -MP $(EXTRA_ARMFLAGS)

ARM_SOURCES := src/engine/sprite_bank.cpp src/system/fast_mem.cpp
HOSTFLAGS := -O1 -std=c++17 -Wall -Iinclude

all: $(SRCS:src/%.cpp=build/gba/%.o)

# Fails early with install hints instead of "No such file or directory".
toolchain-check:
	@command -v $(CXX_ARM) >/dev/null 2>&1 || { \
	  echo "error: $(CXX_ARM) not found. Install the Arm GNU Toolchain:"; \
	  echo "  macOS:  brew install --cask gcc-arm-embedded"; \
	  echo "  Debian/Ubuntu:  sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi"; \
	  echo "  or https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads"; \
	  echo "then open a new terminal, or pass ARM_PREFIX=/path/to/bin/arm-none-eabi-"; \
	  echo "(see docs/building_rom.md)"; exit 1; }

build/gba/%.o: src/%.cpp | toolchain-check
	@mkdir -p $(dir $@)
	$(CXX_ARM) $(ARMFLAGS) $(if $(filter $<,$(ARM_SOURCES)),-marm) -c $< -o $@

build/host/heap_test: tests/heap_test.cpp src/system/heap.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(HOSTFLAGS) $^ -o $@

build/host/placed_timer_test: tests/placed_timer_test.cpp src/game/placed_timer.cpp src/game/engine_object.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(HOSTFLAGS) $^ -o $@

test: build/host/heap_test build/host/placed_timer_test
	./build/host/heap_test
	./build/host/placed_timer_test

BASEROM ?= $(wildcard baserom/*.gba)
ROM_OBJS := $(SRCS:src/%.cpp=build/gba/%.o) build/gba/rom/crt0.o build/gba/rom/blob.o

$(BASEROM):
	@echo "error: $@ not found. Copy your own dump of the cartridge there"; \
	 echo "(or pass BASEROM=/path/to/dump.gba). See baserom/README.md."; exit 1

build/base.bin: $(BASEROM)
	@mkdir -p $(dir $@)
	@echo "7153a1e2b246c1997a91257480c67ac8b54fe61b  $<" | $(SHA1) -c - >/dev/null || \
	  (echo "$< is not the expected dump (see baserom/README.md)"; exit 1)
	cp $< $@

build/gba/rom/crt0.o: tools/rom/crt0.s | toolchain-check
	@mkdir -p $(dir $@)
	$(CXX_ARM) -mcpu=arm7tdmi -c $< -o $@

build/gba/rom/blob.o: tools/rom/blob.s build/base.bin | toolchain-check
	@mkdir -p $(dir $@)
	$(CXX_ARM) -mcpu=arm7tdmi -c $< -o $@

build/curiousgeorge.elf: $(ROM_OBJS) tools/rom/rom.ld
	$(CXX_ARM) -mcpu=arm7tdmi -mthumb-interwork -nostartfiles -specs=nano.specs -specs=nosys.specs \
	  -T tools/rom/rom.ld -Wl,-Map,build/curiousgeorge.map -Wl,--no-warn-rwx-segments \
	  $(ROM_OBJS) -o $@

build/curiousgeorge.gba: build/curiousgeorge.elf
	$(OBJCOPY_ARM) -O binary $< $@

rom: build/curiousgeorge.gba

clean:
	rm -rf build