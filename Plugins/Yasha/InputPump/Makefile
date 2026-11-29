CXX := clang++
UNAME_S := $(shell uname -s)

ifeq ($(OS),Windows_NT)
LIB_EXT := dll
SHARED_FLAGS := -shared
PIC_FLAG :=
else ifeq ($(UNAME_S),Darwin)
LIB_EXT := dylib
SHARED_FLAGS := -dynamiclib -Wl,-undefined,dynamic_lookup
PIC_FLAG := -fPIC
else ifeq ($(UNAME_S),Linux)
LIB_EXT := so
SHARED_FLAGS := -shared
PIC_FLAG := -fPIC
else
$(error Unsupported operating system: $(UNAME_S))
endif

CPPFLAGS := -Iinclude $(shell pkg-config --cflags raylib 2>/dev/null) -I.. -I../../../SDK
CXXFLAGS := -std=c++23 $(PIC_FLAG) -g -Wall -Wextra
SOURCES := src/InputPump.cpp
TARGET := libInputPump.$(LIB_EXT)
LDLIBS := $(shell pkg-config --libs raylib 2>/dev/null || printf '%s' '-lraylib')

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SHARED_FLAGS) $(SOURCES) $(LDLIBS) -o $@

clean:
	rm -f libInputPump.so libInputPump.dylib libInputPump.dll

.PHONY: all clean
