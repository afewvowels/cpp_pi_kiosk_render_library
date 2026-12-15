#!/usr/bin/env bash
# build_pi.sh - build the library, the examples and the tests on a Raspberry Pi (or any Linux).
#   ./build_pi.sh            then  ./build/examples/hello_kiosk/hello_kiosk
set -e
cd "$(dirname "$0")"
if ! dpkg -s libsdl2-dev cmake g++ >/dev/null 2>&1; then
  echo "Installing what the build needs (SDL2, CMake, a compiler)..."
  sudo apt-get install -y libsdl2-dev cmake g++
fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
(cd build && ctest --output-on-failure)
echo
echo "Built. Try:  ./kiosk/kiosk_run.sh build/examples/hello_kiosk/hello_kiosk --STATS=1"
