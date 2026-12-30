DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
include $(DEVKITARM)/3ds_rules

TARGET := dsflux
APP_TITLE := dsflux
APP_DESCRIPTION := Tavern and two-screen drinking showdown
APP_AUTHOR := Fan project
APP_ICON := $(CURDIR)/assets/icon.png

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -O2 -Wall -Wextra -ffunction-sections $(ARCH) -D__3DS__ -MMD -MP
INCLUDES := -I$(CTRULIB)/include -I$(DEVKITPRO)/portlibs/3ds/include -Isource
LDFLAGS := -specs=3dsx.specs $(ARCH) -Wl,-Map,$(TARGET).map
LIBPATHS := -L$(DEVKITPRO)/portlibs/3ds/lib -L$(CTRULIB)/lib
LIBS := -lcitro2d -lcitro3d -lctru -lm

OBJECTS := $(addprefix build/,main.o audio.o demo.o battle.o showdown.o save.o)
IMAGES := top bottom frame logo button button_selected tavern gallery counter flames \
          battle hud seated soul skill_frame pedestals message drunk_border player_level pause
STREAMS := tavern motion pray level1 keys bar opening entry powers
SOUNDS := $(wildcard assets/story_*.pcm assets/approach*.pcm assets/loss*.pcm) \
          assets/intro_audio.pcm assets/menu_music.pcm
MEDIA := $(addprefix romfs/,$(addsuffix .t3x,$(IMAGES)) $(addsuffix .bin,$(STREAMS))) \
         $(SOUNDS:assets/%=romfs/%) romfs/tavern.shbin

.PHONY: all release cia media clean
all: release

release: media
	3dsxtool $(TARGET).elf build/$(TARGET).3dsx --smdh=$(TARGET).smdh --romfs=romfs

cia: media
	python3 tools/cia.py

media: $(TARGET).elf $(TARGET).smdh $(MEDIA)

build romfs:
	mkdir -p $@

build/%.o: source/%.c | build
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(TARGET).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LIBPATHS) $(LIBS) -o $@

romfs/tavern.shbin: source/tavern.v.pica | romfs
	picasso -o $@ $<

romfs/%.t3x: FORMAT = rgba4
romfs/gallery.t3x romfs/counter.t3x: FORMAT = rgb8
romfs/pause.t3x: FORMAT = rgba8
romfs/drunk_border.t3x: FORMAT = a8
romfs/%.t3x: assets/%.png | romfs
	tex3ds -f $(FORMAT) -o $@ $<

romfs/%: assets/% | romfs
	cp $< $@

clean:
	rm -f $(OBJECTS) $(OBJECTS:.o=.d) $(TARGET).elf $(TARGET).smdh $(TARGET).map $(MEDIA)
	rm -f build/$(TARGET).3dsx build/$(TARGET).cia build/banner.png build/banner.wav build/banner.bnr

-include $(OBJECTS:.o=.d)
