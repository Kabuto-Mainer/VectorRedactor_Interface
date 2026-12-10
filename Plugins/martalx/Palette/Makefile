all:
	make -C ../../kabuto/JSON
	make -C ../UIFW
	@echo [Building libPalette.so]
	clang++ -std=c++23 -fpic -shared -lUIFW -ljsoncpp -L../UIFW -Wl,-rpath='$$ORIGIN'/../UIFW -I../../../SDK -Iinclude -I../.. -I.. -I. -g -Wall -Wextra -o libPalette.so src/Palette.cpp

clean:
	rm -rf *.so *.o

