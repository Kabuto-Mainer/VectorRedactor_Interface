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

CPPFLAGS := -Iinclude -I../ToolManager/include $(shell pkg-config --cflags jsoncpp 2>/dev/null) -I.. -I../../../SDK
CXXFLAGS := -std=c++23 $(PIC_FLAG) -g -Wall -Wextra -MMD -MP
SOURCES := src/Plugin.cpp src/ToolBar.cpp
OBJECTS := $(SOURCES:.cpp=.o)
DEPS := $(OBJECTS:.o=.d)
TARGET := libToolBar.$(LIB_EXT)
LDLIBS := -L../UIFramework -lUIFramework $(shell pkg-config --libs jsoncpp 2>/dev/null || printf '%s' '-ljsoncpp')
UIFRAMEWORK := ../UIFramework/libUIFramework.$(LIB_EXT)
ifeq ($(UNAME_S),Darwin)
RPATH := -Wl,-rpath,@loader_path/../UIFramework
else ifeq ($(OS),Windows_NT)
RPATH :=
else
RPATH := -Wl,-rpath,'$$ORIGIN/../UIFramework'
endif

all: $(TARGET)

$(TARGET): $(OBJECTS) $(UIFRAMEWORK)
	$(CXX) $(SHARED_FLAGS) $(RPATH) $(OBJECTS) $(LDLIBS) -o $@

$(UIFRAMEWORK):
	$(MAKE) -C ../UIFramework

%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(DEPS) libToolBar.so libToolBar.dylib libToolBar.dll

-include $(DEPS)

.PHONY: all clean
