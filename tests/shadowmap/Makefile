# Minimal standalone build for the PICA200 shadow-map probe.
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM is not set. Use the devkitPro devkitARM environment.")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET := ShadowMapProbe
BUILD := build
SOURCES := source
DATA :=
INCLUDES :=
GRAPHICS :=
GFXBUILD := $(BUILD)
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -Wall -Wextra -O2 -mword-relocations -ffunction-sections $(ARCH)
CFLAGS += $(INCLUDE) -D__3DS__
ASFLAGS := -g $(ARCH)
LDFLAGS = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -lcitro3d -lctru -lm
LIBDIRS := $(CTRULIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT := $(CURDIR)/$(TARGET)
export TOPDIR := $(CURDIR)
export VPATH := $(CURDIR)/$(SOURCES)
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CC)
CFILES := $(notdir $(wildcard $(SOURCES)/*.c))
PICAFILES := $(notdir $(wildcard $(SOURCES)/*.v.pica))
export OFILES_SOURCES := $(CFILES:.c=.o)
export OFILES_BIN := $(PICAFILES:.v.pica=.shbin.o)
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)
export HFILES := $(PICAFILES:.v.pica=_shbin.h)
export INCLUDE := $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export _3DSXDEPS := $(OUTPUT).smdh
export APP_TITLE := PICA200 Shadow Probe
export APP_DESCRIPTION := Shadow texture compare and depth write test
export APP_AUTHOR := ArcadeRacer Project
.PHONY: all clean
all: $(BUILD) $(DEPSDIR)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
$(BUILD):
	@mkdir -p $@
ifneq ($(DEPSDIR),$(BUILD))
$(DEPSDIR):
	@mkdir -p $@
endif
clean:
	@rm -fr $(BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf
else
$(OUTPUT).3dsx: $(OUTPUT).elf $(_3DSXDEPS)
$(OFILES_SOURCES): $(HFILES)
$(OUTPUT).elf: $(OFILES)
%.shbin.o %_shbin.h: %.v.pica
	@echo "Assembling $(notdir $<)"
	@picasso -o $*.shbin $<
	@bin2s $*.shbin | $(AS) -o $*.shbin.o
	@echo "extern const u8 $*_shbin_end[];" > $*_shbin.h
	@echo "extern const u8 $*_shbin[];" >> $*_shbin.h
	@echo "extern const u32 $*_shbin_size;" >> $*_shbin.h
-include $(DEPSDIR)/*.d
endif
