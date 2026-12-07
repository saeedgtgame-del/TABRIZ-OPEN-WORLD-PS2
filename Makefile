EE_BIN = TabrizOpenWorld.elf
EE_OBJS = src/main.o
EE_INCS = -I$(PS2SDK)/ports/include -I$(GSKIT)/include
EE_LIBS = -L$(GSKIT)/lib -lgskit -ldmakit -lpacket -lgraph -ldraw -lmath3d -lpad -lc -lm

all: $(EE_BIN)

clean:
	rm -f $(EE_OBJS) $(EE_BIN)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
