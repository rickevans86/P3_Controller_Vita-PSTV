VITASDK ?= /usr/local/vitasdk
CC := $(VITASDK)/bin/arm-vita-eabi-gcc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror
LIBS := -lSceCtrl_stub -lSceDisplay_stub -lSceSysmem_stub -lSceProcessmgr_stub
.PHONY: all clean test
all: P3Compat-ControllerTest-v1.1.vpk
tester.elf: src/main.c src/model.h src/ui.h src/font.h
	$(CC) $(CFLAGS) -Wl,-q -o $@ src/main.c $(LIBS)
tester.velf: tester.elf
	$(VITASDK)/bin/vita-elf-create $< $@
eboot.bin: tester.velf
	$(VITASDK)/bin/vita-make-fself -s -c $< $@
param.sfo: Makefile
	$(VITASDK)/bin/vita-mksfoex -s TITLE_ID=PCTE00001 -s APP_VER=01.13 "P3Compat Controller Test" $@
P3Compat-ControllerTest-v1.1.vpk: eboot.bin param.sfo sce_sys/icon0.png ../tools/package_vpk.py
	python3 ../tools/package_vpk.py param.sfo eboot.bin sce_sys/icon0.png $@
test:
	cc -std=c11 -Wall -Wextra -Werror -O2 tests/test.c -o tests/test
	./tests/test
clean:
	rm -f tester.elf tester.velf eboot.bin param.sfo *.vpk tests/test
