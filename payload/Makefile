ifdef PS4_PAYLOAD_SDK
    include $(PS4_PAYLOAD_SDK)/toolchain/orbis.mk
else
    $(error PS4_PAYLOAD_SDK is undefined)
endif

NAME    := otred_ps4pad
ELF     := build/$(NAME).elf
SOURCES := otred_ps4pad.c klog_util.c
OBJECTS := $(SOURCES:%.c=build/%.o)

CFLAGS  += -std=gnu11 -Wall -Wextra -Wpointer-arith -g -O2
ifdef OPAD_DIRECT_USER
    CFLAGS += -DOPAD_DIRECT_USER
endif
LDFLAGS += -lScePad -lSceUserService -ldl -lpthread

.PHONY: all clean
all: $(ELF)

build:
	mkdir -p $@

build/%.o: %.c klog_util.h | build
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJECTS) | build
	$(CC) -o $@ $(OBJECTS) $(LDFLAGS)
	@echo "built $@"

clean:
	rm -rf build
