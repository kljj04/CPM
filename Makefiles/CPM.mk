# Makefiles/CPM.mk
# CPM Project
# Copyright (C) 2026 CPM Developer kljj04

Build/Objects/$(TARGET_OS)/CPM/%.o: CPM/%.c Makefiles/Configs.mk Makefiles/CPM.mk
	@$(call MKDIR_P,$(dir $@))
	@$(call PRINT_CYAN,[CC] $<)
	@$(CC) $(CPM_CFLAGS) -c $< -o $@

CompileCPM: $(CPM_OBJS)

$(CPM_TARGET): $(CPM_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@$(call PRINT_PURPLE,[LD] $@)
	@$(CC) $(CPM_LDFLAGS) $^ -o $@
	@$(call PRINT_GREEN,[OK] Built $@)

LinkCPM: $(CPM_TARGET)

CPM: LinkCPM

CPMLinux:
	@$(MAKE) -f Makefiles/Makefile CPM TARGET_OS=Linux

CPMWindows:
	@$(MAKE) -f Makefiles/Makefile CPM TARGET_OS=Windows

CPMAll: CPMLinux CPMWindows