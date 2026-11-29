CXX      := clang++
CXXFLAGS := -std=c++23 -fpic -g -Wall -Wextra
INCLUDES := -I../../../SDK -I../../../Plugins/ -I.
LDLIBS   := -ldl -ljsoncpp

SRC     := src/JSON.cpp
HEADERS := $(wildcard export/*.hpp) $(wildcard include/*.hpp)
LIB     := libkabuto_JSON.so

all: $(LIB)

$(LIB): $(SRC) $(HEADERS)
	@echo [Building $(LIB)]
	$(CXX) $(CXXFLAGS) $(INCLUDES) -shared -o $@ $(SRC) $(LDLIBS)

clean:
	rm -f $(LIB)

.PHONY: all clean
