# M7L JAVA - Java ME (J2ME) game player for the PlayStation 2
PS2DEV ?= /usr/local/ps2dev
PS2SDK ?= $(PS2DEV)/ps2sdk
EE_PREFIX = $(PS2DEV)/ee/bin/mips64r5900el-ps2-elf-
PORTS = $(PS2SDK)/ports
SRC = src/vm.c src/interp.c src/natives.c src/midp.c src/audio.c src/platform.c

.PHONY: rt host
all: build/M7LJAVA.ELF

rt:
	rm -rf build/rt && mkdir -p build/rt
	javac -source 8 -target 8 -bootclasspath build/rt -sourcepath rt -d build/rt -Xlint:-options -nowarn -encoding UTF-8 $$(find rt -name '*.java')
	cd build/rt && rm -f ../rt.jar && zip -q -9 -r ../rt.jar .
	python3 -c "d=open('build/rt.jar','rb').read();open('src/rt_jar.h','w').write('static const unsigned char rt_jar[] = {'+','.join(map(str,d))+'};\n')"

host:
	mkdir -p build
	gcc -O2 -g -Wall -Wno-unused-function $(HOSTFLAGS) -Isrc -I/home/claude/hostsdl/include/SDL2 $(SRC) -o build/m7ljava_host \
	  -L/home/claude/hostsdl/lib -lSDL2 -lz -lm -ldl -lpthread

SDL_SRC = $(shell grep '^SDL_SRC' /home/claude/m7lretro/Makefile | cut -d= -f2 | tr -d ' ')
build/sdl_render_ps2.o: /home/claude/m7lretro/src/sdl_render_ps2.c
	mkdir -p build
	$(EE_PREFIX)gcc -O2 -G0 -D_EE -DPS2 -D__PS2__ -c $< -o $@ -I$(PORTS)/include/SDL2 -I$(SDL_SRC)/include -I$(SDL_SRC)/src \
	  -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include -I$(PS2DEV)/gsKit/include

build/M7LJAVA.ELF: $(SRC) src/rt_jar.h src/jfont.h build/sdl_render_ps2.o
	mkdir -p build
	$(EE_PREFIX)gcc -O2 -G0 -Wall -Wno-unused-function -DM7L_PS2 -D_EE -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include \
	  -I$(PORTS)/include -I$(PORTS)/include/SDL2 -Isrc $(SRC) build/sdl_render_ps2.o -o build/m7ljava_unstripped.elf \
	  -T$(PS2SDK)/ee/startup/linkfile -L$(PS2SDK)/ee/lib -L$(PORTS)/lib -L$(PS2DEV)/gsKit/lib -Wl,-zmax-page-size=128 \
	  -lSDL2 -lgskit_toolkit -lgskit -ldmakit -lps2_drivers -lelf-loader -lpatches -lpad -lmtap -laudsrv -lz -lm
	$(EE_PREFIX)strip -s -o build/m7ljava_stripped.elf build/m7ljava_unstripped.elf
	$(PS2DEV)/bin/ps2-packer build/m7ljava_stripped.elf $@ >/dev/null

# ---------------- PlayStation 3 (PSL1GHT) ----------------
PS3DEV ?= /usr/local/ps3dev_root/ps3dev
PPU = $(PS3DEV)/ppu/bin/ppu-
PS3TITLE = M7L JAVA
PS3APPID = MLJV00001
PS3CONTENTID = UP0001-MLJV00001_00-0000000000000000
PS3SRC = $(SRC) src/browser.c

ps3: build/ps3/M7L_JAVA_PS3.pkg

build/ps3/m7ljava.elf: $(PS3SRC) src/rt_jar.h src/jfont.h ps3/uifont.h ps3/credits_png.h ps3/team_logo.h
	mkdir -p build/ps3
	$(PPU)gcc -O2 -mcpu=cell -Wall -Wno-unused-function -Wno-misleading-indentation -DM7L_PS3 -Isrc \
	  -I$(PS3DEV)/portlibs/ppu/include/SDL2 -I$(PS3DEV)/portlibs/ppu/include -I$(PS3DEV)/ppu/include \
	  $(PS3SRC) -o $@ -L$(PS3DEV)/portlibs/ppu/lib -L$(PS3DEV)/ppu/lib \
	  -lSDL2 -lz -lrsx -lgcm_sys -lio -laudio -lsysutil -lrt -llv2 -lm

build/ps3/M7L_JAVA_PS3.pkg: build/ps3/m7ljava.elf ps3/ICON0.PNG ps3/PIC1.PNG
	rm -rf build/ps3/pkg && mkdir -p build/ps3/pkg/USRDIR
	$(PPU)strip -o build/ps3/m7ljava_s.elf $<
	$(PS3DEV)/bin/make_self_npdrm build/ps3/m7ljava_s.elf build/ps3/pkg/USRDIR/EBOOT.BIN $(PS3CONTENTID) >/dev/null
	cp ps3/ICON0.PNG ps3/PIC1.PNG build/ps3/pkg/
	$(PS3DEV)/bin/sfo --title "$(PS3TITLE)" --appid "$(PS3APPID)" -f $(PS3DEV)/bin/sfo.xml build/ps3/pkg/PARAM.SFO
	$(PS3DEV)/bin/pkg --contentid $(PS3CONTENTID) build/ps3/pkg/ $@
	cp $@ build/ps3/M7L_JAVA_PS3.gnpdrm.pkg && $(PS3DEV)/bin/package_finalize build/ps3/M7L_JAVA_PS3.gnpdrm.pkg
