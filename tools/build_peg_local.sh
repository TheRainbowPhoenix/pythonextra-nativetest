#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
v=uitron/peg_vendor
cross=${CROSS:-sh4-linux-gnu-}
# GCC 12 SH4 miscompiles conditional branches at -O1/-O2; -O0 boots on ExQlem.
flags=(-mb -m4-nofpu -O0 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -ffunction-sections -fdata-sections)
cpp=(-std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -I"$v/include" -I"$v/include/gui/peg" -fpermissive -Wno-write-strings)
mkdir -p build/pegcpp
for f in "$v"/src/*.cpp "$v"/stock_fonts.cpp "$v"/l16screen.cpp "$v"/app.cpp; do
    "${cross}g++" "${flags[@]}" "${cpp[@]}" -c "$f" -o "build/pegcpp/$(basename "$f" .cpp).o"
done
for f in uitron/start.S uitron/kernel.c uitron/boot.c; do
    "${cross}gcc" "${flags[@]}" -c "$f" -o "build/pegcpp/$(basename "${f%.*}").o"
done
"${cross}ld" -EB --gc-sections -T "$v/link.ld" -Map build/pegcpp.map -o build/pegcpp.elf build/pegcpp/*.o
