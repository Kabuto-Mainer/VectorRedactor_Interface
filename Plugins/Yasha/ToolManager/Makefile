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

CPPFLAGS := -Iinclude -I.. -I../../../SDK
CXXFLAGS := -std=c++23 $(PIC_FLAG) -g -Wall -Wextra
SOURCES := src/ToolManager.cpp
TARGET := ToolManager.$(LIB_EXT)
LDLIBS :=

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SHARED_FLAGS) $(SOURCES) $(LDLIBS) -o $@

clean:
	rm -f ToolManager.so ToolManager.dylib ToolManager.dll

.PHONY: all clean
