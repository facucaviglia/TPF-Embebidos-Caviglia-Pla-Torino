# =============================================================================
#  Build por linea de comandos (verificacion fuera de MCUXpresso)
#  Uso:   make -f tools/build.mk            (desde la carpeta firmware/)
#         make -f tools/build.mk clean
#  Usa los mismos flags que el managed build "Debug" de MCUXpresso.
# =============================================================================

TOOLS   ?= D:/ITBA/MCUXpressoIDE_24.12.148/ide/plugins/com.nxp.mcuxpresso.tools.win32_24.12.0.202407110909/tools/bin
CC      := $(TOOLS)/arm-none-eabi-gcc
SIZE    := $(TOOLS)/arm-none-eabi-size

OUT     := build
TARGET  := $(OUT)/TPF_Acceso_G2.axf

RTOS    := source/rtos/uCOSIII
INCS    := -Isource/ucosiii_config \
           -I$(RTOS)/src/uC-CPU/ARM-Cortex-M4/GNU \
           -I$(RTOS)/src/uC-CPU \
           -I$(RTOS)/src/uC-LIB \
           -I$(RTOS)/src/uCOS-III/Ports/ARM-Cortex-M4/Generic/GNU \
           -I$(RTOS)/src/uCOS-III/Source \
           -Isource -I. -ISDK/CMSIS -ISDK/startup

ARCH    := -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb
CFLAGS  := -DCPU_MK64FN1M0VLL12 -D__USE_CMSIS -DDEBUG $(INCS) -O0 -fno-common -g3 \
           -gdwarf-4 -Wall -ffunction-sections -fdata-sections -ffreestanding \
           -fno-builtin -fmerge-constants $(ARCH) -MMD -MP
# Warnings extra solo para el codigo propio (no para Micrium ni SDK)
OWNFLAGS := -Wextra -Wno-unused-parameter -Wshadow -Wpointer-arith
ASFLAGS := -x assembler-with-cpp -Isource -I. -ISDK -g3 $(ARCH)
LDFLAGS := -nostdlib -Xlinker -Map=$(OUT)/TPF_Acceso_G2.map -Xlinker --gc-sections \
           -Xlinker -print-memory-usage -Xlinker --sort-section=alignment $(ARCH) \
           -Ltools/ld -T tools/ld/firmware.ld

OWN_SRCS := $(wildcard source/*.c source/app/*.c source/drivers/*.c source/services/*.c)
LIB_SRCS := SDK/CMSIS/system_MK64F12.c $(wildcard SDK/startup/*.c) \
            $(RTOS)/BSP/cpu_bsp.c \
            $(RTOS)/src/uC-CPU/cpu_core.c \
            $(RTOS)/src/uC-CPU/ARM-Cortex-M4/GNU/cpu_c.c \
            $(wildcard $(RTOS)/src/uCOS-III/Source/*.c) \
            $(RTOS)/src/uCOS-III/Ports/ARM-Cortex-M4/Generic/GNU/os_cpu_c.c
ASM_SRCS := $(RTOS)/src/uC-CPU/ARM-Cortex-M4/GNU/cpu_a.S \
            $(RTOS)/src/uCOS-III/Ports/ARM-Cortex-M4/Generic/GNU/os_cpu_a.S

OWN_OBJS := $(OWN_SRCS:%.c=$(OUT)/%.o)
LIB_OBJS := $(LIB_SRCS:%.c=$(OUT)/%.o)
ASM_OBJS := $(ASM_SRCS:%.S=$(OUT)/%.o)
OBJS     := $(OWN_OBJS) $(LIB_OBJS) $(ASM_OBJS)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)
	$(SIZE) $@

$(OWN_OBJS): $(OUT)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(OWNFLAGS) -c -o $@ $<

$(LIB_OBJS): $(OUT)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(ASM_OBJS): $(OUT)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

clean:
	rm -rf $(OUT)

-include $(OBJS:.o=.d)

.PHONY: all clean
