# Shorthands for this repo. `make` alone lists them.
GAME ?= $(HOME)/.local/share/Steam/steamapps/common/Tactics Ogre Reborn

.PHONY: help editor dll install uninstall package

help:
	@echo "make editor     start the Hidden Sides editor and open it in the browser (Ctrl+C stops it)"
	@echo "make dll        build the mod: build/dinput8.dll"
	@echo "make install    build the mod and copy it, with your painted tiles (mod/edits), into the game folder"
	@echo "make uninstall  remove the mod and its files from the game folder (the game is stock again)"
	@echo "make package    build the release zip (tools/package.sh)"

editor:  # GAME=... on the command line points it at the game; without it, it looks in the Steam libraries (ticket 52)
	tools/editor/run.sh --open $(if $(filter command line environment,$(origin GAME)),--bg "$(GAME)/Data/bg")

dll:
	mod/build.sh

install: dll
	python3 tools/editor/meshes.py check
	cp build/dinput8.dll "$(GAME)/"
	rm -rf "$(GAME)/tor-free-camera-edits"
	mkdir -p "$(GAME)/tor-free-camera-edits"
	tools/editor/python.sh tools/editor/meshes.py export "$(GAME)/tor-free-camera-edits"  # each with a mesh line per mesh of its map (same-maps.txt); story rooms left out (ticket 40); a cut-out mask per mesh that needs one (tickets 34, 46; Pillow, from the editor's venv)
	@echo "installed: dinput8.dll and $$(ls "$(GAME)/tor-free-camera-edits" | grep -c '^bg') painted maps, $$(ls "$(GAME)/tor-free-camera-edits" | grep -c '^cutout-') meshes' cut-out masks, story-rooms.txt"

uninstall:
	rm -rf "$(GAME)/dinput8.dll" "$(GAME)/tor-free-camera-edits" "$(GAME)/tor-free-camera.log" "$(GAME)/tor-free-camera.ini"
	@echo "the game folder is stock again"

package:
	tools/package.sh
