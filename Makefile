ifeq ($(strip $(DEVKITARM)),)
$(error Install devkitPro 3DS Development and run in its MSYS2 shell)
endif
.DEFAULT_GOAL := all
TOPDIR := $(CURDIR)
include $(DEVKITARM)/3ds_rules
TARGET := WQVLink3DS
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -Wall -Wextra -O2 -mword-relocations -ffunction-sections $(ARCH) -D__3DS__ -I$(CTRULIB)/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(TARGET).map
LIBS := -lctru -lm
LIBPATHS := -L$(CTRULIB)/lib
SOURCES := $(wildcard source/*.c)
HEADERS := $(wildcard source/*.h)
APP_AUTHOR ?= MoeMoe
.PHONY: all clean release
all: $(TARGET).3dsx
$(TARGET).elf: $(SOURCES) $(HEADERS) Makefile
	$(CC) $(CFLAGS) $(LDFLAGS) $(SOURCES) $(LIBPATHS) $(LIBS) -o $@
$(TARGET).smdh: assets/icon.png Makefile
	smdhtool --create "WQV Link 3DS" "Casio WQV-1 infrared photo reader" "$(APP_AUTHOR)" assets/icon.png $@
$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh
	3dsxtool $< $@ --smdh=$(TARGET).smdh
release: all
clean:
	rm -f $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh $(TARGET).map
