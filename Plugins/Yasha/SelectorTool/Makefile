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

CPPFLAGS := -Iinclude -I../ToolManager/include -I../ToolBar/include -I.. -I../../../SDK
CXXFLAGS := -std=c++23 $(PIC_FLAG) -g -Wall -Wextra -MMD -MP
SOURCES := src/Plugin.cpp src/SelectorTool.cpp src/SelectionOverlay.cpp src/ShapeLookup.cpp
OBJECTS := $(SOURCES:.cpp=.o)
DEPS := $(OBJECTS:.o=.d)
TARGET := libSelectorTool.$(LIB_EXT)
LDLIBS :=

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(SHARED_FLAGS)  $(OBJECTS) $(LDLIBS) -o $@

%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(DEPS) libSelectorTool.so libSelectorTool.dylib libSelectorTool.dll

-include $(DEPS)

.PHONY: all clean
