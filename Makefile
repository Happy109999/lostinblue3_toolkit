# Windows: build in an MSYS2/MinGW-w64 shell, or cross-compile:
#   make CC=x86_64-w64-mingw32-gcc CXX=x86_64-w64-mingw32-g++ WIN=1
CC       ?= gcc
CXX      ?= g++
CFLAGS   ?= -O2 -Wall -Wextra -Iinclude
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++11 -Iinclude
CSRC     := src/ssam.c src/msd.c src/nmdp.c src/chain.c src/height.c src/lib3tool.c
COBJ     := $(CSRC:.c=.o)

ifeq ($(OS),Windows_NT)
WIN := 1
endif
ifdef WIN
EXE := .exe
LDFLAGS += -static
endif

all: lib3$(EXE)

%.o: %.c include/*.h
	$(CC) $(CFLAGS) -c $< -o $@

# one program for everything: ROM, archives, text, models, maps, collision
lib3$(EXE): $(COBJ) src/lib3_cli.cpp include/*.hpp
	$(CXX) $(CXXFLAGS) -o $@ $(COBJ) src/lib3_cli.cpp $(LDFLAGS)

tests/formats_test: $(COBJ) tests/formats_test.cpp include/*.hpp
	$(CXX) $(CXXFLAGS) -o $@ $(COBJ) tests/formats_test.cpp

# make test DATA=path/to/extracted/data   (folder holding the game's *.dat archives, e.g. DIR/data from rom-extract)
test: lib3$(EXE) tests/formats_test
	sh tests/roundtrip.sh $(DATA)
	./tests/formats_test $(DATA)/*.dat

clean:
	rm -f lib3 lib3.exe lib3tool tests/formats_test tests/formats_test.exe src/*.o
.PHONY: all test clean
