# FM13DS launcher: one HOME Menu icon that lists, installs and starts the
# FM-1 firmware ports.   make  -> fm13ds.3dsx      make cia -> fm13ds.cia
TARGET  := fm13ds
KIT     := ../kit
BUILD   := build
ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -g -Wall -O2 -mword-relocations -ffunction-sections $(ARCH) -D__3DS__ \
           -I$(DEVKITPRO)/libctru/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -L$(DEVKITPRO)/libctru/lib
LIBS    := -lcitro2d -lcitro3d -lctru -lm
MAKEROM ?= $(firstword $(wildcard $(KIT)/tools/makerom.exe $(KIT)/tools/makerom) makerom)
SMDHTOOL ?= smdhtool
# 0xF51FF: the top of the ports' range (ports use 0xF5100..0xF51EF). The same ID the
# launcher had as FELUCCA, so installing fm13ds.cia replaces it.
APP_UNIQUE_ID := 0xF51FF

.PHONY: all cia clean
all: $(TARGET).3dsx

$(BUILD)/main.o: source/main.c
	@mkdir -p $(BUILD)
	arm-none-eabi-gcc $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(BUILD)/main.o
	arm-none-eabi-gcc $(LDFLAGS) $^ $(LIBS) -o $@

$(TARGET).smdh: icon.png
	$(SMDHTOOL) --create "FM13DS" "FM-1 firmwares on 3DS" "AveyCole" icon.png $@ icon_small.png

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
		-DAPP_TITLE="FM13DS" -DAPP_PRODUCT_CODE=CTR-P-FM13 -DAPP_UNIQUE_ID=$(APP_UNIQUE_ID)

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).cia $(TARGET).smdh
