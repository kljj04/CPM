# Makefiles/Utils.mk
# CPM Project
# Copyright (C) 2026 CPM Developer kljj04

MKDIR_P = mkdir -p "$(1)"
RM_RF   = rm -rf -- "$(1)"

PRINT_YELLOW = printf '\033[38;2;249;226;175m%s\033[0m\n' '$(1)'
PRINT_CYAN   = printf '\033[38;2;137;180;250m%s\033[0m\n' '$(1)'
PRINT_PURPLE = printf '\033[38;2;203;166;247m%s\033[0m\n' '$(1)'
PRINT_GREEN  = printf '\033[38;2;166;227;161m%s\033[0m\n' '$(1)'
PRINT_RED    = printf '\033[38;2;243;139;168m%s\033[0m\n' '$(1)'

Format:
	@$(call PRINT_CYAN,Formatting source files...)
	@$(CLANG_FORMAT) -i $(FORMAT_SRCS)
	@$(call PRINT_GREEN,Format complete.)

Clean:
	@$(call PRINT_YELLOW,Cleaning build artifacts...)
	@$(call RM_RF,Build)
	@$(call PRINT_GREEN,Clean complete.)
