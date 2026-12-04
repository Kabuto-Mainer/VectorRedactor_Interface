CXX      := clang++
CXXFLAGS := -std=c++23 -fpic -g -Wall -Wextra
INCLUDES := -I../../../SDK -I../../../ -I../../../Plugins/ -I../Shapes -I.

SRC     := src/SVG.cpp
LIB     := libkabuto_SVG.so

all: $(LIB)

$(LIB): $(SRC)
	@echo [Building $(LIB)]
	$(CXX) $(CXXFLAGS) $(INCLUDES) -shared -o $@ $(SRC)

clean:
	rm -f $(LIB)

.PHONY: all clean
