#***************************************************************
# File: Makefile
# Description:
#   Build system for the Linux Process Monitor project.
#
# Targets:
#   - make          : optimized build
#   - make debug    : debug build with symbols (for GDB)
#   - make gdb      : run GDB on the debug build
#   - make valgrind : run Valgrind on the debug build
#   - make run      : run optimized build
#   - make clean    : remove build artifacts
#***************************************************************

CC       = gcc
VALGRIND = valgrind
TARGET   = procmon

SRC_DIR  = src
INC_DIR  = include

SRC      = $(SRC_DIR)/main.c $(SRC_DIR)/procfs.c $(SRC_DIR)/util.c

CFLAGS   = -std=c11 -Wall -Wextra -Werror -I$(INC_DIR)
OPTFLAGS = -O2
DBGFLAGS = -g -O0

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(OPTFLAGS) -o $(TARGET) $(SRC)

debug: $(SRC)
	$(CC) $(CFLAGS) $(DBGFLAGS) -o $(TARGET) $(SRC)
	@echo "Debug build complete. Run: gdb ./$(TARGET)"

run: $(TARGET)
	./$(TARGET)

gdb: debug
	gdb ./$(TARGET)

valgrind: debug
	$(VALGRIND) \
		--leak-check=full \
		--show-leak-kinds=all \
		--track-origins=yes \
		./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all debug run gdb valgrind clean
