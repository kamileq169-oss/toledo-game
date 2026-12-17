TARGET = SEATFREERIDE
OBJS = main.o game.o render.o model.o physics.o world.o \
       cars.o drift.o audio.o fx.o save.o

INCDIR =
CFLAGS = -O2 -G0 -Wall -ffast-math -fno-strict-aliasing -std=gnu99 -DSFR_PSP
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LIBS = -lpspgu -lpspaudio -lpsppower -lpspdisplay -lpspge -lpspctrl -lm
LDFLAGS =

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = SEAT TOLEDO II - FREE RIDE
PSP_EBOOT_ICON = ICON0.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
