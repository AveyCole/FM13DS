# FELUCCA launcher: one HOME Menu icon that lists, installs and starts the
# kit's firmware ports.   make  -> felucca.3dsx      make cia -> felucca.cia
TARGET  := felucca
KIT     := ../kit
BUILD   := build
ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -g -Wall -O2 -mword-relocations -ffunction-sections $(ARCH) -D__3DS__ \
           -I$(DEVKITPRO)/libctru/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -L$(DEVKITPRO)/libctru/lib
LIBS    := -lcitro2d -lcitro3d -lctru -lm
MAKEROM ?= $(firstword $(wildcard $(KIT)/tools/makerom.exe $(KIT)/tools/makerom) makerom)
SMDHTOOL ?= smdhtool
# 0xF51FF: the top of the kit's range; ports use 0xF5100..0xF51EF.
APP_UNIQUE_ID := 0xF51FF

.PHONY: all cia clean
all: $(TARGET).3dsx

$(BUILD)/main.o: source/main.c
	@mkdir -p $(BUILD)
	arm-none-eabi-gcc $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(BUILD)/main.o
	arm-none-eabi-gcc $(LDFLAGS) $^ $(LIBS) -o $@

$(TARGET).smdh: icon.png
	$(SMDHTOOL) --create "FELUCCA" "Felucca firmware ports" "felucca-3ds-kit" icon.png $@ icon_small.png

$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh
	3dsxtool $< $@ --smdh=$(TARGET).smdh

# The kit's CIA spec plus am:net (installing CIAs from the SD card).
$(BUILD)/launcher.rsf: $(KIT)/rsf/app.rsf
	@mkdir -p $(BUILD)
	sed 's/^   - APT:U$$/   - APT:U\n   - am:net/' $< > $@
	@grep -q 'am:net' $@ || { echo "launcher: could not add am:net to the RSF"; exit 1; }

cia: $(TARGET).cia
$(TARGET).cia: $(TARGET).elf $(TARGET).smdh $(BUILD)/launcher.rsf
	$(MAKEROM) -f cia -o $@ -rsf $(BUILD)/launcher.rsf -target t -exefslogo \
		-elf $(TARGET).elf -icon $(TARGET).smdh \
		-DAPP_TITLE="FELUCCA" -DAPP_PRODUCT_CODE=CTR-P-FLCA -DAPP_UNIQUE_ID=$(APP_UNIQUE_ID)

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).cia $(TARGET).smdh
