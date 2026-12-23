CC      ?= clang
CFLAGS  ?= -Wall -Wextra -Werror -std=c11 -O2 -Isrc
BUILD   := build

.PHONY: all test demo clean

all: $(BUILD)/ps4pad_cli $(BUILD)/test_translator

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/ps4pad_cli: src/hid_translator.c src/main_cli.c src/hid_translator.h | $(BUILD)
	$(CC) $(CFLAGS) src/hid_translator.c src/main_cli.c -o $@

$(BUILD)/test_translator: src/hid_translator.c tests/test_translator.c src/hid_translator.h | $(BUILD)
	$(CC) $(CFLAGS) src/hid_translator.c tests/test_translator.c -o $@

test: $(BUILD)/test_translator
	./$(BUILD)/test_translator

demo: $(BUILD)/ps4pad_cli
	./$(BUILD)/ps4pad_cli --demo

clean:
	rm -rf $(BUILD)
