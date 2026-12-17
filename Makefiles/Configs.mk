# Makefiles/Configs.mk
# CPM Project
# Copyright (C) 2026 CPM Developer kljj04

CC           := clang
LD           := ld.lld
AR           := llvm-ar
CLANG_FORMAT := clang-format-21
PYTHON       := python3

RWildcard     = $(foreach d,$(wildcard $(1:=/*)),$(call RWildcard,$d,$2) $(filter $(subst *,%,$2),$d))

DEPFLAGS     := -MMD -MP

ifeq ($(OS),Windows_NT)
    TARGET_OS ?= Windows
else
    TARGET_OS ?= Linux
endif

CPM_SRCS := $(call RWildcard,CPM,*.c)

ifeq ($(TARGET_OS),Windows)
    TARGET_FLAGS := --target=x86_64-w64-windows-gnu
    ENTRY_FLAGS  :=
    CPM_TARGET   := Build/Binaries/cpm.exe
    CPM_SRCS     := $(filter-out CPM/Source/Linux/%,$(CPM_SRCS))
else ifeq ($(TARGET_OS),Linux)
    TARGET_FLAGS := --target=x86_64-linux-gnu
    ENTRY_FLAGS  := -Wl,--defsym=main=Main
    CPM_TARGET   := Build/Binaries/cpm
    CPM_SRCS     := $(filter-out CPM/Source/Windows/%,$(CPM_SRCS))
else
    $(error Unsupported target OS: $(TARGET_OS))
endif

CPM_OBJS := $(patsubst %.c,Build/Objects/$(TARGET_OS)/%.o,$(CPM_SRCS))

CPM_DEPS := $(CPM_OBJS:.o=.d)

DEBUG ?= 0
ifeq ($(DEBUG),1)
    OPTFLAGS := -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
    SANFLAGS := -fsanitize=address,undefined
else
    OPTFLAGS := -O2 -DNDEBUG
    SANFLAGS :=
endif

BASE_CFLAGS := $(TARGET_FLAGS) -std=gnu23 -Wall -Wextra -Wunused-variable -fcolor-diagnostics $(OPTFLAGS) $(DEPFLAGS)
CPM_CFLAGS  := $(BASE_CFLAGS) -ICommon -ICPM/Include

CPM_LDFLAGS := $(TARGET_FLAGS) -fuse-ld=lld $(ENTRY_FLAGS) $(SANFLAGS)

FORMAT_EXCLUDE_SRCS :=
FORMAT_ALL_SRCS     := $(call RWildcard,Common,*.h) \
                       $(call RWildcard,CPM,*.c) \
                       $(call RWildcard,CPM,*.h)
FORMAT_SRCS         := $(filter-out $(FORMAT_EXCLUDE_SRCS),$(FORMAT_ALL_SRCS))