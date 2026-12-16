#!/bin/bash
set -e
export LD_LIBRARY_PATH=/tmp/sh-cross2/usr/lib/x86_64-linux-gnu
cd /tmp/peg-build
v=uitron/peg_vendor
cross=/tmp/sh-cross2/usr/bin/sh4-linux-gnu-
flags=(-mb -m4-nofpu -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -ffunction-sections -fdata-sections)
cpp=(-std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -I$v/include -I$v/include/gui/peg -fpermissive -Wno-write-strings -I/tmp/sh-cross2/usr/sh4-linux-gnu/include/c++/12/sh4-linux-gnu)
mkdir -p build/pegcpp
for f in $v/src/*.cpp $v/stock_fonts.cpp $v/l16screen.cpp $v/app.cpp; do
  o=build/pegcpp/$(basename "$f" .cpp).o
  if [[ ! -e $o || $f -nt $o ]]; then
    echo "Compile $f"
    "${cross}g++" "${flags[@]}" "${cpp[@]}" -c "$f" -o "$o"
  fi
done
for f in uitron/start.S uitron/kernel.c uitron/boot.c; do
  "${cross}gcc" "${flags[@]}" -c "$f" -o build/pegcpp/$(basename "$f" |cut -d. -f1).o
done
"${cross}ld" -EB --gc-sections -T uitron/peg_vendor/link.ld -Map build/pegcpp.map -o build/pegcpp.elf build/pegcpp/*.o
