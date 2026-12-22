TARGET = abyss
OBJS = main.o ship.o video.o game.o story.o beasts.o model.o sound.o assets.o
CFLAGS = -O2 -G0 -Wall -Wextra -std=gnu99
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)
LIBS = -lpspgu -lpspge -lpspdisplay -lpspctrl -lpsprtc -lpsppower -lpspaudio -lz -lm
BUILD_PRX = 1
PSP_FW_VERSION = 660
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = ABYSS 0.5 - Last Expedition GU32
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
assets.o: floor.bin panel.bin sea.bin font.bin nav.bin creatures.bin sound.bin sectors.bin radio.bin

main.o ship.o video.o game.o story.o beasts.o model.o sound.o: game.h story.h transmissions.def
game.o: story_ui.inc
