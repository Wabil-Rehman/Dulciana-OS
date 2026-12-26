#!/bin/bash
# ============================================================================
# Dulciana OS - Build & Run Script for Ubuntu
#   ./build.sh          build, then ask whether to run
#   ./build.sh --run    build and run
#   ./build.sh --test   build and run all tests
# ============================================================================
set -e
cd "$(dirname "$(readlink -f "$0")")"      # works from any folder

case "$1" in
    ""|--run|--test) ;;
    *) echo "Usage: $0 [--run | --test]"; exit 1 ;;
esac

echo "============================================"
echo "  Dulciana OS - Build System"
echo "  OS Lab Project (CL-2006)"
echo "============================================"

echo
echo "[1/3] Checking packages..."
missing=()
for package in build-essential cmake qtbase5-dev fonts-noto-color-emoji; do
    if dpkg -s "$package" > /dev/null 2>&1; then
        echo "  ✓ $package"
    else
        echo "  ✗ $package is missing"
        missing+=("$package")
    fi
done
if [ ${#missing[@]} -gt 0 ]; then
    echo "  Installing: ${missing[*]} (needs your password)"
    sudo apt-get update -qq
    sudo apt-get install -y "${missing[@]}"
fi

echo
echo "[2/3] Configuring..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

echo
echo "[3/3] Compiling..."
cmake --build build --parallel "$(nproc)"

echo
echo "============================================"
echo "  Build complete:  ./build/DulcianaOS"
echo "============================================"

if [ "$1" = "--test" ]; then
    echo
    cd build && exec ctest --output-on-failure
fi
if [ "$1" != "--run" ]; then
    read -r -p "Run Dulciana OS now? (y/n): " -n 1 answer || true
    echo
    [[ $answer =~ ^[Yy]$ ]] || exit 0
fi
exec ./build/DulcianaOS
