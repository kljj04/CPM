#!/usr/bin/env bash
# Run.sh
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
START_TIME=$SECONDS
START_CENTISECONDS=$((10#${EPOCHREALTIME%%.*} * 100 + 10#${EPOCHREALTIME#*.} / 10000))

RESET=$'\033[0m'
MAUVE=$'\033[38;2;203;166;247m'
BLUE=$'\033[38;2;137;180;250m'
GREEN=$'\033[38;2;166;227;161m'
RED=$'\033[38;2;243;139;168m'
YELLOW=$'\033[38;2;249;226;175m'

PrintUsage() {
    printf "%sCPM Builder v%s%s\n" "$MAUVE" "$VERSION" "$RESET"
    printf "Usage: ./Scripts/Run.sh <command> [args...]\n\n"
    printf "Commands:\n"
    printf "  --build             Build CPM and add it to PATH (default)\n"
    printf "  --rebuild           Clean, rebuild, and add CPM to PATH\n"
    printf "  --format            Format all C/H source files\n"
    printf "  --clean             Remove build artifacts\n"
    printf "  --help              Show this help message\n"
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
if [[ $# -gt 0 ]]; then
    shift
fi

RunMake() {
    local Target="$1"
    mkdir -p "$LOG_DIR"

    if [[ "$Target" == All ]] && make -C "$ROOT_DIR" --no-print-directory --silent -f Makefiles/Makefile -q "$Target" 2>/dev/null; then
        printf "%s Already Up To Date.%s\n" "$GREEN" "$RESET"
        return 0
    fi

    set +e
    make -C "$ROOT_DIR" --no-print-directory --silent -f Makefiles/Makefile -j"$JOBS" -Otarget "$Target" 2>&1 \
        | tee >(sed -E 's/\x1b\[[0-9;]*m//g' > "$LOG_FILE") \
        | FilterBuildOutput
    local MakeStatus=${PIPESTATUS[0]}
    set -e

    return "$MakeStatus"
}

FilterBuildOutput() {
    awk '
    BEGIN { skip = 0 }
    {
        plain = $0
        gsub(/\033\[[0-9;]*m/, "", plain)

        if (plain ~ /^([^:]+:[0-9]+:[0-9]+: )?(fatal )?error:/ || plain ~ /^(clang|ld\.lld): error:/ || plain ~ /^make(\[[0-9]+\])?:/) {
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
    mkdir -p "$INSTALL_DIR"
    ln -sf "$ROOT_DIR/$CPM_BIN" "$INSTALL_DIR/cpm"

    case ":$PATH:" in
        *":$INSTALL_DIR:"*) ;;
        *)
            local RcFile="$HOME/.profile"
            local ExportLine="export PATH=\"$INSTALL_DIR:\$PATH\""
            if [[ -f "$HOME/.bashrc" ]]; then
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
        RunMake All
        InstallCPM
        ;;
    --rebuild)
        RunMake Clean
        RunMake All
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
