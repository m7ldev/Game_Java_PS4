# M7L JAVA - PlayStation 3 build (official PSL1GHT rules)
#   export PS3DEV=/usr/local/ps3dev_root/ps3dev PSL1GHT=$PS3DEV
#   make            -> m7ljava.self      make pkg -> M7L_JAVA_PS3.pkg
#   make NOSOUND=1  -> build without sound
#   pkgfiles/USRDIR/games: games put there are moved to /dev_hdd0/gamejava on start
#   make pkg GAMES=/path/to/folder -> the games (.jar .jad .zip + covers) go into the
#                     package (USRDIR/games); the app moves them to /dev_hdd0/gamejava
.SUFFIXES:
ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment.")
endif
include $(PSL1GHT)/ppu_rules

TARGET		:=	m7ljava
BUILD		:=	build
# ../ps3/sdl2/src/video/psl1ght: SDL's PS3 video driver with a 1 MB RSX command buffer
SOURCES		:=	../src ../ps3/sdl2/src/video/psl1ght ../ps3/sdl2/src/render/psl1ght
INCLUDES	:=	../src ../ps3
TITLE		:=	Game Java
APPID		:=	MLJV00001
CONTENTID	:=	UP0001-$(APPID)_00-0000000000000000
ICON0		:=	$(CURDIR)/../ps3/ICON0.PNG
PKGFILES	:=	$(CURDIR)/build/pkgstage
# games put in ../games go into the package (copied to the console on first start)
GAMES       ?= $(if $(wildcard $(CURDIR)/../games/*.jar $(CURDIR)/../games/*.jad $(CURDIR)/../games/*.zip),$(abspath $(CURDIR)/../games),)

CFLAGS		=	-O2 -Wall -mcpu=cell -DM7L_PS3 -D__PSL1GHT__=1 -Wno-unused-function -Wno-misleading-indentation $(MACHDEP) $(INCLUDE)
CFLAGS		+=	-I$(PS3DEV)/portlibs/ppu/include/SDL2 -I$(PS3DEV)/portlibs/ppu/include
M7L_BUILD	?=	$(shell date +%m%d-%H%M)
export M7L_BUILD
CFLAGS		+=	-DM7L_BUILD=\"$(M7L_BUILD)\"
ifeq ($(NOSOUND),1)
CFLAGS		+=	-DM7L_NO_SOUND
endif
CXXFLAGS	=	$(CFLAGS)
LDFLAGS		=	$(MACHDEP) -Wl,-Map,$(notdir $@).map

LIBDIRS		:=	$(PS3DEV)/portlibs/ppu
LIBS		:=	-lSDL2 -lz -lrsx -lgcm_sys -lio -laudio -lsysutil -lrt -llv2 -lm

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT	:=	$(CURDIR)/$(TARGET)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
export BUILDDIR	:=	$(CURDIR)/$(BUILD)
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
export LD	:=	$(CC)
export OFILES	:=	$(CFILES:.c=.o)
export INCLUDE	:=	$(foreach dir,$(INCLUDES), -I$(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					$(LIBPSL1GHT_INC) -I$(CURDIR)/$(BUILD)
export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib) $(LIBPSL1GHT_LIB)
.PHONY: $(BUILD) clean pkg stage
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
pkg: $(BUILD) stage
	rm -f $(OUTPUT).pkg $(OUTPUT).gnpdrm.pkg
	$(MAKE) --no-print-directory $(OUTPUT).pkg
	cp $(OUTPUT).gnpdrm.pkg $(CURDIR)/M7L_JAVA_PS3.pkg
stage:
	rm -rf $(CURDIR)/build/pkgstage && mkdir -p $(CURDIR)/build/pkgstage
	cp -r $(CURDIR)/pkgfiles/. $(CURDIR)/build/pkgstage/
	@if [ -n "$(GAMES)" ]; then mkdir -p $(CURDIR)/build/pkgstage/USRDIR/games && \
	  find "$(GAMES)" -maxdepth 1 -type f \( -iname '*.jar' -o -iname '*.jad' -o -iname '*.zip' -o -iname '*.png' -o -iname '*.jpg' -o -iname '*.jpeg' \) \
	    -exec cp {} $(CURDIR)/build/pkgstage/USRDIR/games/ \; && \
	  echo "games in package:" && ls $(CURDIR)/build/pkgstage/USRDIR/games; fi
clean:
	rm -fr $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self $(OUTPUT)*.pkg M7L_JAVA_PS3.pkg
else
DEPENDS	:=	$(OFILES:.o=.d)
$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf:	$(OFILES)
-include $(DEPENDS)
endif
