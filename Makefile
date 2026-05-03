CC = /Users/jcy/toolchains/bin/arm-none-eabi-gcc
LD = /Users/jcy/toolchains/bin/arm-none-eabi-ld
OBJCOPY = /Users/jcy/toolchains/bin/arm-none-eabi-objcopy
SIZE = /Users/jcy/toolchains/bin/arm-none-eabi-size

CPU = cortex-m3
ARCH = -mthumb -mfloat-abi=soft

CFLAGS = -mcpu=$(CPU) $(ARCH) -Wall -O1 -DSTM32F10X_HD
LDFLAGS = -mcpu=$(CPU) $(ARCH) -T STM32F103RC.ld --entry=Reset_Handler -nostartfiles -nodefaultlibs -Wl,--gc-sections

SRC = main.c startup.s
OBJ = $(SRC:.c=.o)
OBJ := $(OBJ:.s=.o)

TARGET = firmware

all: $(TARGET).elf $(TARGET).bin $(TARGET).hex

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@

%.elf: $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@

%.hex: %.elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -f $(OBJ) $(TARGET).elf $(TARGET).bin $(TARGET).hex

size: $(TARGET).elf
	$(SIZE) $<

.PHONY: all clean size
