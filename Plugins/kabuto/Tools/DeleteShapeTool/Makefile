CXX       := clang++
CXXFLAGS  := -std=c++23 -fPIC -g -Wall -Wextra
INCLUDES  := -Iinclude -I../Common/include -I../../../../SDK -I../../.. -I../../Shapes -I../../Palette -I../../UIFW -I../../Document -I.
SRCS      := src/DeleteShapeTool.cpp
HEADERS   := $(wildcard include/*.hpp) $(wildcard ../Common/include/*.hpp)
BASE_NAME := libkabuto_DeleteShapeTool
LDLIBS    := -L../../Shapes -l:libkabuto_Shapes.so -Wl,-rpath,'$$ORIGIN/../../Shapes' -ljsoncpp

UNAME_S := $(shell uname -s)

ifeq ($(UNAME_S),Darwin)
	TARGET  := $(BASE_NAME).dylib
	LDFLAGS := -dynamiclib -undefined dynamic_lookup
else
	TARGET  := $(BASE_NAME).so
	LDFLAGS := -shared
endif

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	@echo "[Building $(TARGET) on $(UNAME_S)]"
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SRCS) $(LDFLAGS) -o $(TARGET) $(LDLIBS)

clean:
	rm -rf $(BASE_NAME).so $(BASE_NAME).dylib *.dSYM

.PHONY: all clean
