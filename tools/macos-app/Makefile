# Builds the engine and wraps it in OpenTS.app.
#   make            build the engine and the app (default)
#   make install    copy the app to /Applications
#   make run        start the installed app

REPO  := $(abspath ../..)
BUILD := $(REPO)/build/macos
DIST  := $(REPO)/dist
APP   := $(DIST)/OpenTS.app
DEST  := /Applications

all: app

deps:
	git -C $(REPO) submodule update --init --recursive

build:
	cmake -S $(REPO) -B $(BUILD) -G Ninja -DOPENTS_EXPERIMENTAL_NONWIN32=ON -DCMAKE_BUILD_TYPE=Release
	cmake --build $(BUILD)

app: build
	./make_app.sh $(DIST)

install: app
	rm -rf $(DEST)/OpenTS.app
	ditto $(APP) $(DEST)/OpenTS.app

run:
	open $(DEST)/OpenTS.app

.PHONY: all deps build app install run
