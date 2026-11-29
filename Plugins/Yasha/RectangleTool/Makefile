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

CPPFLAGS := -Iinclude -I../Document/include -I../Storage/include -I../Palette/include -I../ToolBar/include $(shell pkg-config --cflags jsoncpp 2>/dev/null) -I.. -I../../../SDK
CXXFLAGS := -std=c++23 $(PIC_FLAG) -g -Wall -Wextra -MMD -MP
SOURCES := src/Plugin.cpp src/RectangleTool.cpp src/RectangleShape.cpp
OBJECTS := $(SOURCES:.cpp=.o)
DEPS := $(OBJECTS:.o=.d)
TARGET := libRectangleTool.$(LIB_EXT)
LDLIBS := $(shell pkg-config --libs jsoncpp 2>/dev/null || printf '%s' '-ljsoncpp')

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(SHARED_FLAGS)  $(OBJECTS) $(LDLIBS) -o $@

%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(DEPS) libRectangleTool.so libRectangleTool.dylib libRectangleTool.dll

-include $(DEPS)

.PHONY: all clean
