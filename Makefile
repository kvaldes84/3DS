#---------------------------------------------------------------------------------
# ArcadeRacer - Nintendo 3DS homebrew build
# Based on the official devkitPro 3DS application template.
#---------------------------------------------------------------------------------

.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM is not set. Use the devkitPro devkitARM environment.")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET := ArcadeRacer
BUILD := build
SOURCES := source
DATA := data
INCLUDES := include
GRAPHICS := gfx
GFXBUILD := $(BUILD)
ROMFS := romfs

APP_TITLE := ArcadeRacer
APP_DESCRIPTION := 3D arcade racing game
APP_AUTHOR := ArcadeRacer Project

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS := -g -Wall -Wextra -O2 -mword-relocations \
          -ffunction-sections $(ARCH)
CFLAGS += $(INCLUDE) -D__3DS__

ASFLAGS := -g $(ARCH)
LDFLAGS = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -lctru -lm
LIBDIRS := $(CTRULIB)

.PHONY: all clean

all:
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

$(BUILD):
	@mkdir -p $@

clean:
	@echo "Cleaning ArcadeRacer build outputs..."
	@rm -rf $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf

# The official 3ds_rules template supplies the remaining object and 3DSX rules.
