#!/usr/bin/env bash
set -euo pipefail

# --- Configuration (all from the environment) ---
WED_TOOLKIT="${WED_TOOLKIT:-native}"                            # native or qt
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

CONAN_ARGS=(--build=missing)
CMAKE_ARGS=(-DWED_TOOLKIT="$WED_TOOLKIT")
if [[ "$WED_TOOLKIT" == "qt" ]]; then
    if [[ "$OS_NAME" == "Darwin" ]]; then
        DEFAULT_PROFILE="conan/profiles/qt-macos"
        CMAKE_ARGS+=(-DCMAKE_OSX_DEPLOYMENT_TARGET=14.4)    # as the prebuilt Qt; keep equal to the profile's
    else
        DEFAULT_PROFILE="conan/profiles/qt-linux"
    fi
    # No CMakeUserPresets.json entry: its preset names would clash with those of the native build
    CONAN_ARGS+=(-o "&:toolkit=qt" --lockfile conan/qt.lock -c "&:tools.cmake.cmaketoolchain:user_presets=")
elif [[ "$WED_TOOLKIT" == "native" ]]; then
    DEFAULT_PROFILE="default"
else
    echo "WED_TOOLKIT must be native or qt, not '$WED_TOOLKIT'" >&2
    exit 1
fi
CONAN_ARGS+=(--profile:all "${CONAN_PROFILE:-$DEFAULT_PROFILE}")

# Native: build_<Type>. Qt: build_qt for Release, build_qt_<Type> for the others.
build_dir() {
    if [[ "$WED_TOOLKIT" == "native" ]]; then
        echo "build_$1"
    elif [[ "$1" == "Release" ]]; then
        echo "build_qt"
    else
        echo "build_qt_$1"
    fi
}

# --- Step 1: Install Conan dependencies ---
for BUILD_TYPE in $BUILD_TYPES; do
    echo "Installing Conan $BUILD_TYPE build type dependencies..."
    mkdir -p "$(build_dir "$BUILD_TYPE")"
    conan install . \
        "${CONAN_ARGS[@]}" \
        --output-folder="$(build_dir "$BUILD_TYPE")" \
        --settings:host build_type="$BUILD_TYPE"
done

# --- Step 2: Run CMake ---
echo "Generating project with ${GENERATOR}..."
for BUILD_TYPE in $BUILD_TYPES; do
    BUILD_DIR="$(build_dir "$BUILD_TYPE")"
    cmake -S . -B "$BUILD_DIR" \
        -G "${GENERATOR}" \
        "${CMAKE_ARGS[@]}" \
        -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
        -DCMAKE_CONFIGURATION_TYPES="$BUILD_TYPE" \
        -DCMAKE_TOOLCHAIN_FILE="$BUILD_DIR/build/$BUILD_TYPE/generators/conan_toolchain.cmake"
done

echo "Project generated using ${GENERATOR}"
