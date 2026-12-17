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

CPM_TARGET   := Build/Binaries/cpm

CPM_SRCS     := $(call RWildcard,CPM,*.c)

ifeq ($(OS),Windows_NT)
    CPM_SRCS := $(filter-out CPM/Source/Linux/%,$(CPM_SRCS))
else
    CPM_SRCS := $(filter-out CPM/Source/Windows/%,$(CPM_SRCS))
endif

CPM_OBJS     := $(patsubst %.c,Build/Objects/%.o,$(CPM_SRCS))

CPM_DEPS     := $(CPM_OBJS:.o=.d)

DEBUG ?= 0
ifeq ($(DEBUG), 1)
    OPTFLAGS := -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
    SANFLAGS := -fsanitize=address,undefined
else
    OPTFLAGS := -O2 -DNDEBUG
    SANFLAGS :=
endif

BASE_CFLAGS   := -std=gnu23 -Wall -Wextra -Wunused-variable -fcolor-diagnostics $(OPTFLAGS) $(DEPFLAGS)
CPM_CFLAGS    := $(BASE_CFLAGS) -ICommon -ICPM/Include

CPM_LDFLAGS := -fuse-ld=lld -Wl,--defsym=main=Main $(SANFLAGS)

FORMAT_EXCLUDE_SRCS :=
FORMAT_ALL_SRCS     := $(call RWildcard,Common,*.h) \
                       $(call RWildcard,CPM,*.c)    $(call RWildcard,CPM,*.h)
FORMAT_SRCS         := $(filter-out $(FORMAT_EXCLUDE_SRCS),$(FORMAT_ALL_SRCS))
