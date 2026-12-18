# Makefiles/Makefile
# CPM Project
# Copyright (C) 2026 CPM Developer kljj04

.DEFAULT_GOAL := All

MAKEFLAGS += --no-print-directory --silent

include Makefiles/CPMCONF.mk
include Makefiles/Configs.mk
include Makefiles/Utils.mk
include Makefiles/CPM.mk

.PHONY: All Clean Format CPM CompileCPM LinkCPM CPMAll CPMLinux CPMWindows

All: CPMAll

-include $(CPM_DEPS)