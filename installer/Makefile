VITASDK ?= /usr/local/vitasdk
CC := $(VITASDK)/bin/arm-vita-eabi-gcc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror
LIBS := -lSceCtrl_stub -lSceDisplay_stub -lSceSysmem_stub -lSceProcessmgr_stub -lSceIofilemgr_stub -lSceKernelModulemgr_stub
.PHONY: all test clean
all: P3Compat-Installer-v1.1.vpk
src/payload.h: payload/P3Compat-v1.1.skprx payload/P3Compat.txt
	python3 -c 'from pathlib import Path; print("\n".join("static const unsigned char "+v+"[]={"+",".join(str(b) for b in Path(p).read_bytes())+"};" for v,p in [("plugin_bytes","payload/P3Compat-v1.1.skprx"),("auto_bytes","payload/P3Compat.txt")]))' > $@
installer.elf: src/main.c src/config.h src/font.h src/payload.h
	$(CC) $(CFLAGS) -Wl,-q -o $@ src/main.c $(LIBS)
installer.velf: installer.elf
	$(VITASDK)/bin/vita-elf-create $< $@
eboot.bin: installer.velf
	$(VITASDK)/bin/vita-make-fself -c $< $@
param.sfo: Makefile
	$(VITASDK)/bin/vita-mksfoex -s TITLE_ID=P3INS0001 -s APP_VER=01.12 "P3Compat Installer" $@
P3Compat-Installer-v1.1.vpk: eboot.bin param.sfo sce_sys/icon0.png
	$(VITASDK)/bin/vita-pack-vpk -s param.sfo -b eboot.bin -a sce_sys/icon0.png=sce_sys/icon0.png $@
test:
	cc -std=c11 -Wall -Wextra -Werror -O2 tests/test.c -o tests/test
	./tests/test
clean:
	rm -f installer.elf installer.velf eboot.bin param.sfo *.vpk tests/test src/payload.h
