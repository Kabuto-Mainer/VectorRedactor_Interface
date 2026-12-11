CXX      := clang++
CXXFLAGS := -std=c++23 -fPIC -g -Wall -Wextra
INCLUDES := -Iinclude -I. -I../../../SDK -I../../../Plugins/ -Ilibs/nativefiledialog-extended/src/include

GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS   := $(shell pkg-config --libs gtk+-3.0)

SRC     := src/FileDialog.cpp
HEADERS := $(wildcard include/*.hpp) $(wildcard export/*.hpp)
NFD_SRC := libs/nativefiledialog-extended/src/nfd_gtk.cpp
OBJ     := build/FileDialog.o build/nfd_gtk.o
LIB     := libkabuto_FileDialog.so

all: $(LIB)

build:
	mkdir -p build

build/FileDialog.o: $(SRC) $(HEADERS) | build
	@echo [Building FileDialog.o]
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

build/nfd_gtk.o: $(NFD_SRC) | build
	@echo [Building nfd_gtk.o]
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(GTK_CFLAGS) -w -c $< -o $@

$(LIB): $(OBJ)
	@echo [Linking $(LIB)]
	$(CXX) -shared -o $@ $(OBJ) $(GTK_LIBS)

clean:
	rm -rf build $(LIB)

.PHONY: all clean
