# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -I./src -I/usr/local/include
LDFLAGS = -L/usr/local/lib64 -lx86emu -lSDL2 -lm

# Source files for main emulator
SRCS = src/main.c src/cpu.c src/memory.c src/video.c src/io.c src/emulator.c src/debug.c
OBJS = $(SRCS:.c=.o)

# Source files for BIOS mapping test (no SDL, no libx86emu)
TEST_SRCS = test_bios_map.c
TEST_OBJS = $(TEST_SRCS:.c=.o)

# Output targets
TARGET = pc286_emulator
TEST_TARGET = test_bios_map

# Default target
all: $(TARGET)

# Link main emulator executable
$(TARGET): $(OBJS)
	$(CC) -o $@ $(OBJS) $(LDFLAGS)

# Compile source files
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Test target for BIOS mapping (standalone)
test-map: $(TEST_TARGET)

$(TEST_TARGET): $(TEST_OBJS)
	$(CC) -o $@ $(TEST_OBJS) -lm

# Clean build
clean:
	rm -f $(OBJS) $(TARGET) $(TEST_OBJS) $(TEST_TARGET)

# Run the emulator
run: $(TARGET)
	./$(TARGET)

# Run with debug output
debug: $(TARGET)
	./$(TARGET) 2>&1 | tee emulator.log

# Run the BIOS mapping test
run-test: test-map
	./$(TEST_TARGET)

.PHONY: all clean run debug test-map run-test