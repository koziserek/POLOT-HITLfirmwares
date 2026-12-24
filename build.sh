#!/usr/bin/env bash
# Build POLOT's hardware-in-the-loop Betaflight for a flight controller.
# Without --flyable the build is for the sim only: it never drives its motor
# pins and cannot fly a real craft.
#
#   ./build.sh [--flyable] BOARD...        e.g. ./build.sh FLYWOOF405S_AIO
#
# BOARD is the board's name as Betaflight's `version` command gives it
# (`board_name`). Writes build/betaflight_hitl_<BOARD>.hex. A board that
# does not build (too big for its flash, say) is reported and passed over.
#
# --flyable builds ordinary Betaflight that restarts into hardware in the
# loop when the sim asks. EXPERIMENTAL: it has not been flown. Written as
# build/betaflight_hitl_flyable_<BOARD>.hex.
#
# The source is this repository's branch hitl-2026.12.2 (Betaflight
# 2026.12.2 with one commit on top), fetched into ./betaflight. It is built
# with Betaflight's own build: its pinned Arm toolchain (`make
# arm_sdk_install`) and its board configs (`make configs`). Needs git, make,
# python3 and curl; with Nix installed and no make on PATH it re-runs itself
# inside `nix shell`. Linux or WSL.
set -euo pipefail
ARGS=("$@")

BRANCH=hitl-2026.12.2
REPO=https://github.com/koziserek/POLOT-HITLfirmwares.git
KIND=hitl
FLAGS=-DUSE_HITL
if [ "${1:-}" = --flyable ]; then
    KIND=hitl_flyable
    FLAGS="-DUSE_HITL -DUSE_HITL_FLIGHT"
    shift
fi
[ $# -gt 0 ] || { echo "usage: $0 [--flyable] BOARD... (the board_name Betaflight's version command gives)"; exit 2; }
ROOT=$(cd "$(dirname "$0")" && pwd)
SRC=$ROOT/betaflight
OUT=$ROOT/build
JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)

if ! command -v make >/dev/null && command -v nix >/dev/null; then
    exec nix shell nixpkgs#gnumake nixpkgs#python3 nixpkgs#git nixpkgs#openssl nixpkgs#curl \
        nixpkgs#gnutar nixpkgs#xz -c "$0" ${ARGS[@]+"${ARGS[@]}"}
fi

if [ ! -d "$SRC/.git" ]; then
    git clone -q --depth 1 --branch "$BRANCH" "$REPO" "$SRC"
fi

mkdir -p "$OUT"
cd "$SRC"
[ -d src/config/configs ] || make configs >/dev/null
ls tools/arm-gnu-toolchain-* >/dev/null 2>&1 || make arm_sdk_install >/dev/null

# Make does not track compiler flags: from scratch, so that nothing built
# without USE_HITL is linked in.
find obj -mindepth 2 -maxdepth 2 -type d -path 'obj/main/*' -exec rm -rf {} + 2>/dev/null || true
failed=""
for BOARD in "$@"; do
    echo "== Building Betaflight for $BOARD with hardware in the loop"
    if make -j"$JOBS" CONFIG="$BOARD" EXTRA_FLAGS="$FLAGS" >"$OUT/build-$KIND-$BOARD.log" 2>&1; then
        hex=$(ls -t obj/betaflight_*_"$BOARD".hex | head -n 1)
        cp "$hex" "$OUT/betaflight_${KIND}_$BOARD.hex"
        echo "Built $OUT/betaflight_${KIND}_$BOARD.hex"
    else
        tail -5 "$OUT/build-$KIND-$BOARD.log"
        failed="$failed $BOARD"
    fi
done
if [ -n "$failed" ]; then
    echo "Not built:$failed"
    exit 1
fi
