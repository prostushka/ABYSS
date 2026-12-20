TARGET = abyss
OBJS = main.o video.o game.o assets.o
CFLAGS = -O2 -G0 -Wall -Wextra -std=gnu99
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)
LIBS = -lpspgu -lpspge -lpspdisplay -lpspctrl -lpsprtc -lpsppower -lpspaudio -lm
BUILD_PRX = 1
PSP_FW_VERSION = 660
EXTRA_TARGETS = EBOOT.PBP
ifeq ($(LCD16),1)
CFLAGS += -DLCD16
PSP_EBOOT_TITLE = ABYSS 0.2.1 LCD16
else
PSP_EBOOT_TITLE = ABYSS 0.2.1 GU32
endif
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
assets.o: floor.bin panel.bin port.bin sea.bin font.bin
