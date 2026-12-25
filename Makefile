# SPDX-License-Identifier: GPL-2.0-only
# Light Salt, build/light-salt.nso: a kaiHEN plugin that runs inside games and publishes a
# game's frame rate and drawing resolutions (README.md). Installed in
# sdmc:/kaihen/plugins/light-salt/, with toolbox.json.
#   make          build/light-salt.nso
#   make ounce    the same, laid out as the SD card in out/
# KAIHEN_LIB: a libkaihen folder (its headers)
KAIHEN_LIB ?= ../kaihen-pr84-multicore/libkaihen
DEVKITPRO ?= /opt/devkitpro
LIBOUNCE ?= $(DEVKITPRO)/libounce
# The Switch 2 CPU flags (SWITCH2_CPU).
include $(LIBOUNCE)/switch2_cpu.mk
PREFIX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-
OUT := build
# -ffixed-x18: x18 is the platform's register (as kaiHEN's hbloader keeps it); the frame counter's
# watchers run on the game's own threads, between the game and its SDK.
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIC -ffixed-x18
CFLAGS := $(ARCH) -std=gnu11 -O2 -Wall -Wextra -Werror -fvisibility=hidden \
    -ffunction-sections -fno-stack-protector -MMD -MP \
    -D__SWITCH__ -D__SWITCH2__ -I$(LIBOUNCE)/include -I$(KAIHEN_LIB)/include

all: $(OUT)/light-salt.nso

$(OUT):
	mkdir -p $@

$(OUT)/%.o: source/%.c | $(OUT)
	$(PREFIX)gcc $(CFLAGS) -c $< -o $@

$(OUT)/%.o: source/%.s | $(OUT)
	$(PREFIX)gcc $(ARCH) -c $< -o $@

# A shared object without startup files. rtld relocates it, binds its
# imports from the game's SDK and runs lightSaltInit as its DT_INIT. The
# static libraries' symbols stay local to the module.
$(OUT)/light-salt.elf: $(OUT)/crt0.o $(OUT)/init.o $(OUT)/fps.o $(OUT)/res.o module.ld
	$(PREFIX)gcc $(ARCH) -nostartfiles -shared -Wl,-T,module.ld -Wl,--gc-sections \
	    -Wl,-z,text -Wl,--build-id=sha1 -Wl,--hash-style=sysv -Wl,-init=lightSaltInit \
	    -Wl,-Bsymbolic -Wl,--exclude-libs=ALL \
	    $(OUT)/crt0.o $(OUT)/init.o $(OUT)/fps.o $(OUT)/res.o -L$(LIBOUNCE)/lib -lounce_core -lc -lgcc -o $@

# (make ounce clean only cleans, as in the other projects)
ounce: $(if $(filter clean,$(MAKECMDGOALS)),,install)
	@:

install: $(OUT)/light-salt.nso
	rm -rf out
	mkdir -p out/kaihen/plugins/light-salt
	cp $< out/kaihen/plugins/light-salt/light-salt.nso
	cp toolbox.json out/kaihen/plugins/light-salt/

$(OUT)/light-salt.nso: $(OUT)/light-salt.elf
	$(DEVKITPRO)/tools/bin/elf2nso $< $@

clean:
	rm -rf $(OUT) out

-include $(OUT)/*.d

.PHONY: all ounce install clean
