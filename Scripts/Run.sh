#!/usr/bin/env bash
# Scripts/Run.sh
# CPM Project
# Copyright (C) 2026 CPM Developer kljj04

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

JOBS="$(nproc)"
VERSION="0.1.0"
INSTALL_DIR="${CPM_INSTALL_DIR:-$HOME/.local/bin}"
CPM_BIN="Build/Binaries/cpm"
LOG_DIR="Logs"
LOG_FILE="$LOG_DIR/Build.log"
START_CENTISECONDS=$((10#${EPOCHREALTIME%%.*} * 100 + 10#${EPOCHREALTIME#*.} / 10000))

RESET=$'\033[0m'
MAUVE=$'\033[38;2;203;166;247m'
BLUE=$'\033[38;2;137;180;250m'
GREEN=$'\033[38;2;166;227;161m'
RED=$'\033[38;2;243;139;168m'
YELLOW=$'\033[38;2;249;226;175m'

PrintUsage() {
    printf "%sCPM Builder v%s%s\n" "$MAUVE" "$VERSION" "$RESET"
    printf "Usage: ./Scripts/Run.sh <command> [target] [args...]\n\n"
    printf "Commands:\n"
    printf "  --build             Build CPM (default)\n"
    printf "  --rebuild           Clean and rebuild CPM\n"
    printf "  --format            Format all C/H source files\n"
    printf "  --clean             Remove build artifacts\n"
    printf "  --help              Show this help message\n\n"
    printf "Targets:\n"
    printf "  --all               Build Linux and Windows (default)\n"
    printf "  --linux             Build Linux only\n"
    printf "  --windows           Build Windows only\n"
}

PrintBanner() {
    local Width
    Width="$(tput cols 2>/dev/null || echo "${COLUMNS:-80}")"
    printf "%sCPM Builder v%s%s\n" "$MAUVE" "$VERSION" "$RESET"
    printf "%s" "$BLUE"
    printf '━%.0s' $(seq 1 "$Width")
    printf "%s\n" "$RESET"
}

GetElapsedTime() {
    local NowCentiseconds=$((10#${EPOCHREALTIME%%.*} * 100 + 10#${EPOCHREALTIME#*.} / 10000))
    local ElapsedCentiseconds=$((NowCentiseconds - START_CENTISECONDS))
    printf '%d.%02d' "$((ElapsedCentiseconds / 100))" "$((ElapsedCentiseconds % 100))"
}

CMD="${1:---build}"
TARGET="CPMAll"
MAKE_ARGS=()

if [[ $# -gt 0 ]]; then
    shift
fi

while [[ $# -gt 0 ]]; do
    case "$1" in
        --all)
            TARGET="CPMAll"
            ;;
        --linux)
            TARGET="CPMLinux"
            ;;
        --windows)
            TARGET="CPMWindows"
            ;;
        *)
            MAKE_ARGS+=("$1")
            ;;
    esac
    shift
done

RunMake() {
    local Target="$1"
    local MakeStatus
    mkdir -p "$LOG_DIR"

    set +e
    make -C "$ROOT_DIR" --no-print-directory --silent -f Makefiles/Makefile -j"$JOBS" -Otarget "$Target" "${MAKE_ARGS[@]}" 2>&1 \
        | tee >(sed -E 's/\x1b\[[0-9;]*m//g' > "$LOG_FILE") \
        | FilterBuildOutput
    MakeStatus=${PIPESTATUS[0]}
    set -e

    return "$MakeStatus"
}

FilterBuildOutput() {
    awk '
    BEGIN { skip = 0 }
    {
        plain = $0
        gsub(/\033\[[0-9;]*m/, "", plain)

        if (plain ~ /^([^:]+:[0-9]+:[0-9]+: )?(fatal )?error:/ || plain ~ /^(clang|ld\.lld|lld-link): error:/ || plain ~ /^make(\[[0-9]+\])?:/) {
            skip = 0
        } else if (plain ~ /^[^:]+:[0-9]+:[0-9]+: warning:/ || plain ~ /^[0-9]+ warnings? generated\./ || plain ~ /^[0-9]+ warnings? and [0-9]+ errors? generated\./) {
            skip = 1
            next
        } else if (plain ~ /^clang: warning:/) {
            next
        }

        if (plain ~ /^\[(CC|LD|AR|OK)\]/) {
            skip = 0
        }

        if (!skip) print $0
    }'
}

InstallCPM() {
    if [[ "$TARGET" == CPMWindows ]]; then
        return 0
    fi

    if [[ ! -f "$CPM_BIN" ]]; then
        printf "%sCPM binary not found.%s\n" "$RED" "$RESET" >&2
        return 1
    fi

    mkdir -p "$INSTALL_DIR"
    ln -sf "$ROOT_DIR/$CPM_BIN" "$INSTALL_DIR/cpm"

    case ":$PATH:" in
        *":$INSTALL_DIR:"*) ;;
        *)
            local RcFile="$HOME/.profile"
            local ExportLine="export PATH=\"$INSTALL_DIR:\$PATH\""

            if [[ "${SHELL##*/}" == zsh ]]; then
                RcFile="$HOME/.zshrc"
            elif [[ -f "$HOME/.bashrc" ]]; then
                RcFile="$HOME/.bashrc"
            fi

            if ! grep -Fq "$INSTALL_DIR" "$RcFile" 2>/dev/null; then
                printf '\n%s\n' "$ExportLine" >> "$RcFile"
            fi

            printf "%s[PATH]%s Added %s to %s. Restart the shell or run: source %s\n" "$YELLOW" "$RESET" "$INSTALL_DIR" "$RcFile" "$RcFile"
            ;;
    esac
}

trap 'Status=$?; Elapsed=$(GetElapsedTime); printf "\n%s Build Process Exited with code %d (%s seconds)%s\n" "$RED" "$Status" "$Elapsed" "$RESET" >&2' ERR

PrintBanner

case "$CMD" in
    --build)
        RunMake "$TARGET"
        InstallCPM
        ;;
    --rebuild)
        RunMake Clean
        RunMake "$TARGET"
        InstallCPM
        ;;
    --format|-f|--Format|-F)
        RunMake Format
        ;;
    --clean|-c|--Clean|-C)
        RunMake Clean
        ;;
    -h|--help|help)
        PrintUsage
        ;;
    *)
        printf "%sUnknown command:%s %s\n\n" "$RED" "$RESET" "$CMD" >&2
        PrintUsage
        exit 1
        ;;
esac

if [[ "$CMD" == --build || "$CMD" == --rebuild ]]; then
    Elapsed=$(GetElapsedTime)
    printf "%s Build Process Exited with code 0 (%s seconds)%s\n" "$GREEN" "$Elapsed" "$RESET"
fi