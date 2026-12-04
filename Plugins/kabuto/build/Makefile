APPLICATION_EXECUTABLE_NAME ?= app
PLUGINS_LIST                ?= $(CURDIR)/plugins_list.txt
REPO_ROOT                   := $(shell git rev-parse --show-toplevel)

all: $(APPLICATION_EXECUTABLE_NAME)

plugins:
	git -C $(REPO_ROOT) submodule update --init --recursive
	@../../../Launcher/build_plugins.sh $(PLUGINS_LIST)

$(APPLICATION_EXECUTABLE_NAME): plugins
	@echo "[Building $(APPLICATION_EXECUTABLE_NAME)]"
	clang++ -std=c++23 -rdynamic -g -ldl -Wall -Wextra -I../../../SDK \
		../../../Launcher/src/Launcher.cpp ../../../SDK/Core/ApplicationCore.cpp \
		-o $(APPLICATION_EXECUTABLE_NAME)

run: $(APPLICATION_EXECUTABLE_NAME)
	./$(APPLICATION_EXECUTABLE_NAME)

clean:
	rm -rf $(APPLICATION_EXECUTABLE_NAME)

.PHONY: all plugins run clean
