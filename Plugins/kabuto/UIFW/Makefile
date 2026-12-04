CXX       := clang++
CXXFLAGS  := -std=c++23 -fPIC -g -Wall -Wextra
INCLUDES  := -Iinclude -I../../../SDK -I../../../Plugins/ -I.
SRCS      := src/UIFW.cpp
BASE_NAME := libkabuto_UIFW
LDLIBS   := -ldl -ljsoncpp

UNAME_S := $(shell uname -s)

ifeq ($(UNAME_S),Darwin)
	TARGET  := $(BASE_NAME).dylib
	LDFLAGS := -dynamiclib -undefined dynamic_lookup
else
	TARGET  := $(BASE_NAME).so
	LDFLAGS := -ljsoncpp -shared
endif

all: $(TARGET)

$(TARGET): $(SRCS)
	@echo "[Building $(TARGET) on $(UNAME_S)]"
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SRCS) $(LDFLAGS) -o $(TARGET) $(LDLIBS)

clean:
	rm -rf $(BASE_NAME).so $(BASE_NAME).dylib *.dSYM

.PHONY: all clean
