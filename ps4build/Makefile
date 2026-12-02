# Game Java - PlayStation 4 build (OpenOrbis toolchain, fake PKG for GoldHEN)
#   source /home/claude/ps4tc/env.sh     (OO_PS4_TOOLCHAIN, OpenSSL 1.1 for PkgTool)
#   make            -> Game_Java_PS4.pkg
#   make GAMES=dir  -> also puts the games (.jar .jad .zip + covers) in the package;
#                      they are copied to /data/gamejava on the first start
#   make PIC1=1     -> also shows ps4/pic1.png while the app starts (v4 ships without it)
TC          := $(OO_PS4_TOOLCHAIN)
TITLE       := Game Java
VERSION     := 01.00
TITLE_ID    := MLJV00001
CONTENT_ID  := IV0000-MLJV00001_00-GAMEJAVAM7LTEAM0
M7L_BUILD   ?= $(shell date +%m%d-%H%M)
# games put in ../games go into the package (copied to the console on first start)
GAMES       ?= $(if $(wildcard ../games/*.jar ../games/*.jad ../games/*.zip),$(abspath ../games),)

SRCS        := $(wildcard ../src/*.c)
OBJS        := $(patsubst ../src/%.c,build/%.o,$(SRCS))
CFLAGS      := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -c -isysroot $(TC) -isystem $(TC)/include \
               -isystem $(TC)/include/SDL2 -I../src -I../ps3 -DM7L_PS4 -DM7L_BUILD=\"$(M7L_BUILD)\" \
               -Wall -Wno-unused-function -Wno-misleading-indentation -Wno-unused-variable -Wno-unused-but-set-variable
LIBS        := libz_ps4.a -lc -lkernel -lSceUserService -lSceVideoOut -lSceAudioOut -lScePad -lSceSysmodule -lSceSystemService -lSDL2
LDFLAGS     := -m elf_x86_64 -pie --script $(TC)/link.x --eh-frame-hdr -L$(TC)/lib $(LIBS) $(TC)/lib/crt1.o
TOOLS       := $(TC)/bin/linux

all: Game_Java_PS4.pkg

build/%.o: ../src/%.c
	@mkdir -p build
	clang $(CFLAGS) -o $@ $<

# zlib for the PS4 (a ready copy is included; rebuild with: make libz ZLIB=/path/to/zlib-1.3.1)
ZLIB        ?= ../../zlib
ZFILES      := adler32 crc32 inffast inflate inftrees zutil uncompr
libz:
	rm -rf zobj && mkdir -p zobj
	for f in $(ZFILES); do clang --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -c -isysroot $(TC) -isystem $(TC)/include \
	  -DHAVE_UNISTD_H -I$(ZLIB) $(ZLIB)/$$f.c -o zobj/$$f.o || exit 1; done
	llvm-ar rcs libz_ps4.a zobj/*.o && rm -rf zobj

build/gamejava.elf: $(OBJS) libz_ps4.a
	ld.lld $(OBJS) -o $@ $(LDFLAGS)

stage/eboot.bin: build/gamejava.elf
	@mkdir -p stage
	$(TOOLS)/create-fself -in=$< -out=build/gamejava.oelf --eboot "$@" --paid 0x3800000000000011

stage/sce_sys/param.sfo: Makefile
	@mkdir -p stage/sce_sys
	rm -f $@
	$(TOOLS)/PkgTool.Core sfo_new $@
	$(TOOLS)/PkgTool.Core sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(TOOLS)/PkgTool.Core sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(TOOLS)/PkgTool.Core sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(TOOLS)/PkgTool.Core sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(TOOLS)/PkgTool.Core sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(TOOLS)/PkgTool.Core sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(TOOLS)/PkgTool.Core sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(TOOLS)/PkgTool.Core sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(TOOLS)/PkgTool.Core sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(TOOLS)/PkgTool.Core sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

stage: stage/eboot.bin stage/sce_sys/param.sfo
	mkdir -p stage/sce_sys/about stage/sce_module stage/games
	cp ../ps4/icon0.png stage/sce_sys/
	@if [ "$(PIC1)" = 1 ]; then cp ../ps4/pic1.png stage/sce_sys/; echo "start-up picture: on"; fi
	cp $(TC)/samples/SDL2/sce_sys/about/right.sprx stage/sce_sys/about/
	cp $(TC)/samples/SDL2/sce_module/libc.prx $(TC)/samples/SDL2/sce_module/libSceFios2.prx stage/sce_module/
	cp ../ps4/games_readme.txt stage/games/README.txt
	@if [ -n "$(GAMES)" ]; then find "$(GAMES)" -maxdepth 1 -type f \( -iname '*.jar' -o -iname '*.jad' -o -iname '*.zip' -o -iname '*.png' -o -iname '*.jpg' -o -iname '*.jpeg' \) \
	    -exec cp {} stage/games/ \; ; echo "games in package:"; ls stage/games; fi

Game_Java_PS4.pkg: stage
	rm -f stage/pkg.gp4
	# the project lists every file (also names with spaces or &)
	cd stage && python3 ../make_gp4.py '$(CONTENT_ID)' > pkg.gp4
	cd stage && $(TOOLS)/PkgTool.Core pkg_build pkg.gp4 ../build
	cp build/$(CONTENT_ID).pkg $@

clean:
	rm -rf build stage Game_Java_PS4.pkg

.PHONY: all stage clean libz
