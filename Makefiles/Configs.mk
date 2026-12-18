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

VERSION := $(shell sed -n 's/^Version *= *//p' CPM.cfg)

ifeq ($(OS),Windows_NT)
    TARGET_OS ?= Windows
else
    TARGET_OS ?= Linux
endif

CPM_SRCS := $(call RWildcard,CPM,*.c) $(CPM_SOURCES)

ifeq ($(TARGET_OS),Windows)
    TARGET_FLAGS := --target=x86_64-w64-windows-gnu
    ENTRY_FLAGS  :=
    STATIC_DEFINES := -DCURL_STATICLIB -DLIBARCHIVE_STATIC
    SYSTEM_LIBS := -lws2_32 -lcrypt32 -lbcrypt -lsecur32 -liphlpapi -ladvapi32 -lnormaliz
    CPM_TARGET   := Build/Binaries/cpm.exe
    CPM_SRCS     := $(filter-out CPM/Source/Linux/%,$(CPM_SRCS))
else ifeq ($(TARGET_OS),Linux)
    TARGET_FLAGS := --target=x86_64-linux-gnu
    ENTRY_FLAGS  := -Wl,--defsym=main=Main
    SYSTEM_LIBS := -lssl -lcrypto -pthread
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
EXTERNAL_LIB_DIR := External/Libraries/$(TARGET_OS)
CPM_CFLAGS       := $(BASE_CFLAGS) $(STATIC_DEFINES) -ICommon -ICPM/Include -I$(EXTERNAL_LIB_DIR)/Include $(CPM_INCLUDES) -DCPM_VERSION_STRING=\"$(VERSION)\"
CPM_ARCHIVES     := $(addprefix $(EXTERNAL_LIB_DIR)/Binary/,libcurl.a libarchive.a libz.a)

CPM_LDFLAGS := $(TARGET_FLAGS) -fuse-ld=lld $(ENTRY_FLAGS) $(SANFLAGS)

FORMAT_EXCLUDE_SRCS :=
FORMAT_ALL_SRCS     := $(call RWildcard,Common,*.h) \
                       $(call RWildcard,CPM,*.c) \
                       $(call RWildcard,CPM,*.h)
FORMAT_SRCS         := $(filter-out $(FORMAT_EXCLUDE_SRCS),$(FORMAT_ALL_SRCS))