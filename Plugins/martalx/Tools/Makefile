all:
	make -C ../UIFW
	make -C ../Shapes
	@echo [Building libRectangleTool.so]
	clang++ -std=c++23 -fpic -shared -lUIFW -lRectangleShape -L../UIFW -L../Shapes -Wl,-rpath='$$ORIGIN'/../UIFW,-rpath='$$ORIGIN'/../Shapes -I../../../SDK -Iinclude -I../.. -I.. -I. -g -Wall -Wextra -o libRectangleTool.so src/RectangleTool.cpp
	@echo [Building libEllipseTool.so]
	clang++ -std=c++23 -fpic -shared -lUIFW -lEllipseShape -L../UIFW -L../Shapes -Wl,-rpath='$$ORIGIN'/../UIFW,-rpath='$$ORIGIN'/../Shapes -I../../../SDK -Iinclude -I../.. -I.. -I. -g -Wall -Wextra -o libEllipseTool.so src/EllipseTool.cpp
	@echo [Building libBrowseTool.so]
	clang++ -std=c++23 -fpic -shared -lUIFW -L../UIFW -Wl,-rpath='$$ORIGIN'/../UIFW -I../../../SDK -Iinclude -I../.. -I.. -I. -g -Wall -Wextra -o libBrowseTool.so src/BrowseTool.cpp
	@echo [Building libPipetteTool.so]
	clang++ -std=c++23 -fpic -shared -lUIFW -L../UIFW -Wl,-rpath='$$ORIGIN'/../UIFW -I../../../SDK -Iinclude -I../.. -I.. -I. -g -Wall -Wextra -o libPipetteTool.so src/PipetteTool.cpp

clean:
	rm -rf *.so *.o

