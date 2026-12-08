# On Windows, the MSYS2 version of GNU Make is named mingw32-make.
.DEFAULT_GOAL := run

JOBS ?= 4
ARGS ?=

.PHONY: run build test clean full rebuild help

# Incremental parallel build + launch. Use rebuild for a fresh application build.
full:
	+$(MAKE) -j$(JOBS) run

rebuild:
	$(PYTHON) scripts/reset_app_data.py
	+$(MAKE) clean
	+$(MAKE) -j$(JOBS) run

ifeq ($(OS),Windows_NT)
PYTHON ?= python
SHELL := cmd.exe
.SHELLFLAGS := /C

run: build
	@".\LightLab2D.exe" $(ARGS)

build:
	@powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1

test:
	@python scripts/run_tests.py

clean:
	@if exist build rmdir /S /Q build
	@if exist LightLab2D.exe del /Q LightLab2D.exe
else
PYTHON ?= python3
# Linux uses a native raylib library, never the bundled Windows archive.
CXX ?= g++
PKG_CONFIG ?= pkg-config
CPPFLAGS += -Isrc -isystem vendor/raylib/include
CXXFLAGS += -std=c++17 -O2 -Wall -Wextra -Wpedantic
RAYLIB_VERSION := 5.5
RAYLIB_BUILD := build/raylib
ifeq ($(shell $(PKG_CONFIG) --exists raylib && echo yes),yes)
CPPFLAGS += $(shell $(PKG_CONFIG) --cflags raylib)
LDLIBS += $(shell $(PKG_CONFIG) --libs raylib)
else
RAYLIB_DEP := $(RAYLIB_BUILD)/libraylib.a
LDLIBS += $(RAYLIB_DEP) -lGL -lm -lpthread -ldl -lrt
endif
LDLIBS += -lX11
SOURCES := $(filter-out src/detector_windows.cpp src/scene_dialogs.cpp,$(wildcard src/*.cpp)) tests/ui_checks.cpp tests/detector_window_checks_linux.cpp tests/education_checks.cpp
# Shared objects avoid compiling scene/optics again for each test executable.
APP_OBJECTS := $(patsubst %.cpp,build/obj/%.o,$(SOURCES))
OPTICS_OBJECTS := build/obj/tests/optics_tests.o build/obj/src/scene.o build/obj/src/optics.o
SCENE_OBJECTS := build/obj/tests/scene_library_tests.o build/obj/src/scene_library.o build/obj/src/scene.o
OBJECTS := $(sort $(APP_OBJECTS) $(OPTICS_OBJECTS) $(SCENE_OBJECTS))
RAYLIB_HEADERS := $(wildcard vendor/raylib/include/*.h)

.DELETE_ON_ERROR:
.PHONY: FORCE
FORCE:

build/obj:
	mkdir -p $@

# Only change these timestamps when commands/configuration actually change.
# Quote flag contents as data, including literal dollar signs and apostrophes.
shell_quote = '$(subst ','"'"',$(1))'
build/obj/.compile-flags: FORCE | build/obj
	@printf '%s\n' $(call shell_quote,$(CXX) $(CPPFLAGS) $(CXXFLAGS)) > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@

build/obj/.link-flags: FORCE | build/obj
	@printf '%s\n' $(call shell_quote,$(CXX) $(CXXFLAGS) $(LDFLAGS) $(LDLIBS) $(APP_OBJECTS) $(OPTICS_OBJECTS) $(SCENE_OBJECTS)) > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@

build/obj/%.o: %.cpp build/obj/.compile-flags $(RAYLIB_HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

build/raylib-$(RAYLIB_VERSION).tar.gz:
	mkdir -p build
	curl --fail --location --retry 3 https://codeload.github.com/raysan5/raylib/tar.gz/refs/tags/$(RAYLIB_VERSION) -o $@.tmp
	mv $@.tmp $@

$(RAYLIB_BUILD)/libraylib.a: build/raylib-$(RAYLIB_VERSION).tar.gz
	tar -xzf $< -C build
	cmake -S build/raylib-$(RAYLIB_VERSION) -B $(RAYLIB_BUILD) -DCMAKE_BUILD_TYPE=Release -DBUILD_EXAMPLES=OFF -DBUILD_SHARED_LIBS=OFF -DGLFW_BUILD_WAYLAND=OFF
	cmake --build $(RAYLIB_BUILD) --parallel $(JOBS)
	cp $(RAYLIB_BUILD)/raylib/libraylib.a $@

build: LightLab2D

# Publish only after the linked executable changes.
LightLab2D: build/LightLab2D
	cp $< $@.tmp
	mv $@.tmp $@

build/LightLab2D: $(APP_OBJECTS) $(RAYLIB_DEP) build/obj/.link-flags
	$(CXX) $(CXXFLAGS) $(APP_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

build/optics_tests: $(OPTICS_OBJECTS) $(RAYLIB_DEP) build/obj/.link-flags
	$(CXX) $(CXXFLAGS) $(OPTICS_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

build/scene_library_tests: $(SCENE_OBJECTS) $(RAYLIB_DEP) build/obj/.link-flags
	$(CXX) $(CXXFLAGS) $(SCENE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

run: build
	./LightLab2D $(ARGS)

test: build/optics_tests build/scene_library_tests build/LightLab2D
	$(PYTHON) scripts/run_tests.py --no-build

.PHONY: test-gui
test-gui: build/LightLab2D
	$(PYTHON) scripts/run_tests.py --no-build --suite gui

.PHONY: test-core
test-core: build/optics_tests build/scene_library_tests
	$(PYTHON) scripts/run_tests.py --no-build --suite core

# Preserve downloaded raylib, its build, and test results during normal cleaning.
clean:
	$(RM) -r build/obj
	$(RM) build/LightLab2D build/optics_tests build/scene_library_tests LightLab2D LightLab2D.tmp

endif

help:
	@echo make             Build and launch Light Lab 2D
	@echo make build       Build without launching
	@echo make test        Build and run all checks with reports
	@echo make clean       Remove application build outputs
	@echo make full        Incremental parallel build and launch
	@echo make rebuild     Reset saved app data, rebuild and launch
	@echo JOBS=4           Parallel jobs for full/rebuild - override as needed
	@echo make ARGS=--prism Build and launch the prism demo
