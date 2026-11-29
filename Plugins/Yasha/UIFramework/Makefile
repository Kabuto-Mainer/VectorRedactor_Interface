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

CPPFLAGS := -I.. -I../../../SDK
CXXFLAGS := -std=c++23 $(PIC_FLAG) -g -Wall -Wextra -MMD -MP
SOURCES := Plugin.cpp Button.cpp ButtonPool.cpp ColorButton.cpp IconButton.cpp
OBJECTS := $(SOURCES:.cpp=.o)
DEPS := $(OBJECTS:.o=.d)
TARGET := libUIFramework.$(LIB_EXT)
LDLIBS :=
ifeq ($(OS),Windows_NT)
INSTALL_NAME := -Wl,--out-implib,libUIFramework.dll.a
else ifeq ($(UNAME_S),Darwin)
INSTALL_NAME := -Wl,-install_name,@rpath/$(TARGET)
endif

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(SHARED_FLAGS) $(INSTALL_NAME) $(OBJECTS) $(LDLIBS) -o $@

%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(DEPS) libUIFramework.so libUIFramework.dylib libUIFramework.dll libUIFramework.dll.a

-include $(DEPS)

.PHONY: all clean
