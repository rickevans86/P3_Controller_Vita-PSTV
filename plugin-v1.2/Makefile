VITASDK ?= /usr/local/vitasdk
CC := $(VITASDK)/bin/arm-vita-eabi-gcc
VITA_ELF_CREATE := $(VITASDK)/bin/vita-elf-create
VITA_MAKE_FSELF := $(VITASDK)/bin/vita-make-fself
CFLAGS := -D__VITA_KERNEL__ -std=gnu11 -O2 -Wall -Wextra -Werror -fno-builtin -ffreestanding -mgeneral-regs-only
LIBS := -ltaihenForKernel_stub -lSceSysclibForDriver_stub -lSceIofilemgrForDriver_stub -lSceThreadmgrForDriver_stub -lSceModulemgrForDriver_stub -lSceKernelSuspendForDriver_stub -ltaihenModuleUtils_stub -lgcc

.PHONY: all clean
all: P3Compat-v1.2.skprx
P3Compat-v1.2.elf: src/main.c src/enrollment.h
	$(CC) $(CFLAGS) -nostdlib -Wl,-q -o $@ $< $(LIBS)
P3Compat-v1.2.velf: P3Compat-v1.2.elf exports.yml
	$(VITA_ELF_CREATE) -e exports.yml $< $@
P3Compat-v1.2.skprx: P3Compat-v1.2.velf
	$(VITA_MAKE_FSELF) -c $< $@
clean:
	rm -f P3Compat-v1.2.elf P3Compat-v1.2.velf P3Compat-v1.2.skprx
