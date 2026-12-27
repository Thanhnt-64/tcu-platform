# BUILD is private to one build. DESTDIR is used only for installation.
BUILD ?= build/diagnostic
OUT := $(abspath $(BUILD))
ifeq ($(filter-out /,$(OUT)),)
$(error Set BUILD to a private output directory)
endif
BIN := $(OUT)/bin
OBJ := $(OUT)/obj
UNIT_DIR := $(OUT)/tests
PYTHON ?= python3

# Respect the SDK's CXX (including wrapper + flags), or accept a GNU tool prefix.
ifeq ($(origin CXX),default)
CXX := $(CROSS_COMPILE)g++
endif
CXX ?= $(CROSS_COMPILE)g++
CXXFLAGS ?= -O0 -g
WARNINGS ?= -Wall -Wextra -Wpedantic -Werror
SYSROOT_FLAG := $(if $(SYSROOT),--sysroot=$(abspath $(SYSROOT)))
# Cross builds search the compiler's target headers unless given an explicit path.
ifeq ($(strip $(CROSS_COMPILE)$(SYSROOT)),)
ASIO_INCLUDE ?= $(if $(wildcard build/deps/asio/include/asio.hpp),build/deps/asio/include)
endif
ASIO_FLAGS := $(if $(ASIO_INCLUDE),-I$(abspath $(ASIO_INCLUDE)))
COMPILE = $(CXX) $(SYSROOT_FLAG) -std=c++17 -pthread $(WARNINGS) $(CPPFLAGS) $(CXXFLAGS)
LINK = $(CXX) $(SYSROOT_FLAG) $(LDFLAGS)
objects = $(patsubst %.cpp,$(OBJ)/%.o,$(1))

# Make timestamps alone do not capture a change of SDK, compiler or flags.
# Update the stamp only when the effective options have changed.
BUILD_OPTIONS := $(OUT)/.build-options
export TCU_BUILD_OPTIONS := $(COMPILE) $(ASIO_FLAGS) | $(LINK) $(LDLIBS)
.PHONY: FORCE
FORCE:
$(BUILD_OPTIONS): FORCE
	@mkdir -p "$(@D)"
	@printf '%s\n' "$$TCU_BUILD_OPTIONS" > "$@.new"
	@if cmp -s "$@.new" "$@"; then rm "$@.new"; else mv "$@.new" "$@"; fi
