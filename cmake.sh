#!/usr/bin/env bash
set -euo pipefail

# --- Configuration (all from the environment) ---
BUILD_TYPES="${BUILD_TYPES:-Debug RelWithDebInfo Release}"
# CONAN_PROFILE: Conan profile name or path, if the default one below does not suit your machine

# --- Determine default generator ---
OS_NAME="$(uname -s)"
if [[ "$OS_NAME" == "Darwin" ]]; then
    DEFAULT_GENERATOR="Xcode"
else [[ "$OS_NAME" == "Linux" ]];
    DEFAULT_GENERATOR="Ninja"
fi

# Allow override via env var or first CLI argument
GENERATOR="${GENERATOR:-${1:-$DEFAULT_GENERATOR}}"

echo "Using CMake generator: $GENERATOR"

if [[ "$OS_NAME" == "Darwin" ]]; then
    DEFAULT_PROFILE="conan/profiles/qt-macos"
else
    DEFAULT_PROFILE="conan/profiles/qt-linux"
fi

# --- Step 1: Install Conan dependencies ---
for BUILD_TYPE in $BUILD_TYPES; do
    echo "Installing Conan $BUILD_TYPE build type dependencies..."
    mkdir -p "build_$BUILD_TYPE"
    conan install . \
        --build=missing \
        --lockfile conan/qt.lock \
        --profile:all "${CONAN_PROFILE:-$DEFAULT_PROFILE}" \
        --output-folder="build_$BUILD_TYPE" \
        --settings:host build_type="$BUILD_TYPE"
done

# --- Step 2: Run CMake ---
echo "Generating project with ${GENERATOR}..."
for BUILD_TYPE in $BUILD_TYPES; do
    BUILD_DIR="build_$BUILD_TYPE"
    cmake -S . -B "$BUILD_DIR" \
        -G "${GENERATOR}" \
        -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
        -DCMAKE_CONFIGURATION_TYPES="$BUILD_TYPE" \
        -DCMAKE_TOOLCHAIN_FILE="$BUILD_DIR/build/$BUILD_TYPE/generators/conan_toolchain.cmake"
done

echo "Project generated using ${GENERATOR}"
