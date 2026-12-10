all:
	make -C ../../kabuto/JSON
	@echo [Building libUIFW.so]
	clang++ -std=c++23 -ljsoncpp -fpic -shared -I../../../SDK -Iinclude -I. -I../.. -I.. -g -Wall -Wextra -o libUIFW.so src/UIFW.cpp

clean:
	rm -rf *.o *.so

