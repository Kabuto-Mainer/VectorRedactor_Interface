all:
	make -C ../UIFW
	@echo [Building libDesktop.so]
	clang++ -std=c++23 -fpic -shared -lUIFW -L../UIFW -Wl,-rpath='$$ORIGIN'/../UIFW -I../../../SDK -Iinclude -I.. -I. -g -Wall -Wextra -o libDesktop.so src/Desktop.cpp

clean:
	rm -rf *.so *.o

