all:
	@echo [Building libRectangleShape.so]
	clang++ -std=c++23 -fpic -shared -I../../../SDK -Iinclude -I.. -I. -g -Wall -Wextra -o libRectangleShape.so src/RectangleShape.cpp
	@echo [Building libEllipseShape.so]
	clang++ -std=c++23 -fpic -shared -I../../../SDK -Iinclude -I.. -I. -g -Wall -Wextra -o libEllipseShape.so src/EllipseShape.cpp

clean:
	rm -rf *.so *.o

