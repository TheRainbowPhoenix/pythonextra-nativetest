#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
v=uitron/peg_vendor
cross=${CROSS:-sh4a_nofpueb-elf-}
version=$("${cross}g++" -dumpversion)
if [[ ${version%%.*} -lt 15 ]]; then
    echo "PEG requires SuperH GCC 15 or newer, found $version" >&2
    exit 1
fi
"${cross}g++" --version
flags=(-mb -m4a-nofpu -fno-leading-underscore -O2 -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -ffunction-sections -fdata-sections)
cpp=(-std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -I"$v/include" -I"$v/include/gui/peg" -fpermissive -Wno-write-strings)
mkdir -p build/pegcpp
if [[ ! -s build/pegcpp/wallpaper.tiles ]]; then
    echo "Generate wallpaper first: python3 tools/render_peg_wallpaper.py" >&2
    exit 1
fi
for f in "$v"/src/*.cpp "$v"/stock_fonts.cpp "$v"/l16screen.cpp "$v"/app.cpp "$v"/examples/*.cpp; do
    "${cross}g++" "${flags[@]}" "${cpp[@]}" -c "$f" -o "build/pegcpp/$(basename "$f" .cpp).o"
done
for f in uitron/start.S uitron/kernel.c uitron/boot.c firmware/serial.c "$v/task_snapshot.c" "$v/wallpaper.S"; do
    "${cross}gcc" "${flags[@]}" -DPEG_SCIF -c "$f" -o "build/pegcpp/$(basename "${f%.*}").o"
done
"${cross}ld" -EB --gc-sections -T "$v/link.ld" -Map build/pegcpp.map -o build/pegcpp.elf build/pegcpp/*.o "$("${cross}gcc" "${flags[@]}" -print-libgcc-file-name)"
