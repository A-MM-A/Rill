# Builds the Rill compiler into bin/rillc.
# You normally don't run this yourself: ./rill builds the compiler when needed.
#
#   make         build the compiler
#   make test    build it, then run every test in tests/
#   make clean   remove the compiler binary and generated programs

CC       ?= cc
CFLAGS   ?= -std=c11 -Wall -Wextra -pedantic -g
CPPFLAGS += -Icompiler -DRILL_DEFAULT_HOME='"$(CURDIR)"'

SOURCES := $(wildcard compiler/*.c compiler/*/*.c)
HEADERS := $(wildcard compiler/*.h compiler/*/*.h)
TARGET  := bin/rillc

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS) Makefile
	@mkdir -p bin
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SOURCES)

test: $(TARGET)
	@sh tests/run_tests.sh

clean:
	rm -rf bin
	find programs/builds -type f ! -name .gitkeep -delete

.PHONY: all test clean
