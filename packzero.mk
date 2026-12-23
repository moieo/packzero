# packzero - Makefile fragment for parent projects that embed packzero as a
# subdirectory or git submodule.
#
# Usage from a parent Makefile:
#
#   include third_party/packzero/packzero.mk
#   .DEFAULT_GOAL := app
#
#   CFLAGS += $(PACKZERO_CFLAGS)
#   LDFLAGS += $(PACKZERO_LDFLAGS)
#   app: main.c $(PACKZERO_LIB)
#       $(CC) $(CFLAGS) main.c $(PACKZERO_LIB) $(LDFLAGS) -o $@
#
# Set .DEFAULT_GOAL explicitly so including this fragment does not change the
# parent's default target. The library is built in PACKZERO_BUILD_DIR
# (default: <packzero>/build, ignored by git).
#
# Variables that may be overridden before including this file:
#   CC, AR                  toolchain used to build libpackzero.a
#   PACKZERO_BUILD_DIR      output directory (default: <packzero>/build)
#   PACKZERO_CPPFLAGS       feature macros, e.g. -DPACKZERO_ENABLE_FLOAT=0
#   PACKZERO_CFLAGS         public compile flags exported to the parent

PACKZERO_DIR ?= $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
PACKZERO_INCLUDE_DIR := $(PACKZERO_DIR)/include
PACKZERO_SOURCE := $(PACKZERO_DIR)/src/packzero.c
PACKZERO_HEADER := $(PACKZERO_INCLUDE_DIR)/packzero.h
PACKZERO_BUILD_DIR ?= $(PACKZERO_DIR)/build
PACKZERO_OBJ := $(PACKZERO_BUILD_DIR)/packzero.o
PACKZERO_LIB ?= $(PACKZERO_BUILD_DIR)/libpackzero.a
PACKZERO_CPPFLAGS ?=
PACKZERO_CFLAGS ?= -I$(PACKZERO_INCLUDE_DIR)
PACKZERO_LDFLAGS ?=
PACKZERO_CC ?= $(CC)
PACKZERO_AR ?= $(AR)

$(PACKZERO_OBJ): $(PACKZERO_SOURCE) $(PACKZERO_HEADER)
	@mkdir -p $(PACKZERO_BUILD_DIR)
	$(PACKZERO_CC) -std=c89 -Os -Wall -Wextra -I$(PACKZERO_INCLUDE_DIR) $(PACKZERO_CPPFLAGS) -c $(PACKZERO_SOURCE) -o $(PACKZERO_OBJ)

$(PACKZERO_LIB): $(PACKZERO_OBJ)
	@mkdir -p $(dir $(PACKZERO_LIB))
	$(PACKZERO_AR) rcs $(PACKZERO_LIB) $(PACKZERO_OBJ)

.PHONY: packzero packzero-clean

packzero: $(PACKZERO_LIB)

packzero-clean:
	rm -rf $(PACKZERO_BUILD_DIR)