CXX      := clang++
CXXFLAGS := -std=c++23 -fpic -g -Wall -Wextra
INCLUDES := -I../../../SDK -I../../../ -I../../../Plugins/ -I../Shapes -I.

SRC     := src/SVG.cpp src/SvgShapes.cpp
HEADERS := export/SvgShapes.hpp
LIB     := libkabuto_SVG.so
LDLIBS  := -L../Shapes -l:libkabuto_Shapes.so -Wl,-rpath,'$$ORIGIN/../Shapes'

all: $(LIB)

$(LIB): $(SRC) $(HEADERS)
	@echo [Building $(LIB)]
	$(CXX) $(CXXFLAGS) $(INCLUDES) -shared -o $@ $(SRC) $(LDLIBS)

clean:
	rm -f $(LIB)

.PHONY: all clean
