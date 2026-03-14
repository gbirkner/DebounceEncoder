MCU ?= attiny13a
F_CPU ?= 9600000UL
PROGRAMMER ?= stk500v2
PORT ?= COM3

TARGET := DebounceEncoder
BUILD_DIR := debug
OUTPUT_DIR := $(BUILD_DIR)/output
BUILD_DIR_WIN := $(subst /,\,$(BUILD_DIR))
OUTPUT_DIR_WIN := $(subst /,\,$(OUTPUT_DIR))
SRC := main.c
OBJ := $(addprefix $(BUILD_DIR)/,$(SRC:.c=.o))
ELF := $(OUTPUT_DIR)/$(TARGET).elf
HEX := $(OUTPUT_DIR)/$(TARGET).hex

CC := avr-gcc
OBJCOPY := avr-objcopy
SIZE := avr-size
CFLAGS := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra

all: $(HEX) size

$(BUILD_DIR):
	-mkdir $(BUILD_DIR_WIN) 2>NUL

$(OUTPUT_DIR): | $(BUILD_DIR)
	-mkdir $(OUTPUT_DIR_WIN) 2>NUL

$(ELF): $(OBJ) | $(OUTPUT_DIR)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(HEX): $(ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

size: $(ELF)
	@echo ---- Size report (bytes) ----
	@$(SIZE) --format=berkeley $(ELF)
	@echo Flash usage = text + data
	@echo SRAM  usage = data + bss

flash: $(HEX)
	avrdude -p $(MCU) -c $(PROGRAMMER) -P $(PORT) -U flash:w:$(HEX):i

clean:
	-del /Q $(BUILD_DIR_WIN)\*.o $(OUTPUT_DIR_WIN)\*.elf $(OUTPUT_DIR_WIN)\*.hex 2>NUL
