#!/bin/bash
# Builds linux-amethyst.img in ./out. Changes nothing on the phone and pushes nothing.
#   UEFI=~/badapple-boot/uefi-amethyst ./build-lin1.sh        whole image
#   ./build-lin1.sh payload                                   kernel, device tree and starter only
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); out=$here/out; W=${WORK:-$here/work}; X=aarch64-linux-gnu-; mkdir -p "$out" "$W"
UEFI=${UEFI:-$HOME/badapple-boot/uefi-amethyst}; L=${LINUX_SRC:-$W/linux}
for t in ${X}gcc clang lld-link dtc flex bison bc python3; do command -v $t >/dev/null || { echo "missing: $t   (sudo apt install gcc-aarch64-linux-gnu clang lld device-tree-compiler flex bison bc libssl-dev libelf-dev)"; exit 1; }; done
[ -d "$L" ] || git clone --depth 1 -b v7.4-rc7 https://github.com/torvalds/linux.git "$L"
${X}gcc -O2 -static -Wno-misleading-indentation -o "$W/init" "$here/init.c"
printf 'dir /dev 0755 0 0\nnod /dev/console 0600 0 0 c 5 1\ndir /proc 0755 0 0\ndir /sys 0755 0 0\nfile /init %s 0755 0 0\n' "$W/init" > "$W/initramfs.list"
mkdir -p "$W/kbuild"; cp "$here/lin1.config" "$W/kbuild/.config"; "$L/scripts/config" --file "$W/kbuild/.config" --set-str INITRAMFS_SOURCE "$W/initramfs.list"
make -s -C "$L" O="$W/kbuild" ARCH=arm64 CROSS_COMPILE=$X KBUILD_BUILD_USER=TheTechGuy69 KBUILD_BUILD_HOST=amethyst olddefconfig
make -s -C "$L" O="$W/kbuild" ARCH=arm64 CROSS_COMPILE=$X KBUILD_BUILD_USER=TheTechGuy69 KBUILD_BUILD_HOST=amethyst -j"$(nproc)" Image
${X}cpp -nostdinc -undef -x assembler-with-cpp -P "$here/amethyst-lin1.dts" | dtc -q -I dts -O dtb -o "$out/amethyst.dtb" -
python3 "$here/pack.py" "$W/kbuild/arch/arm64/boot/Image" "$out/amethyst.dtb" "$out/payload.bin"
"$here/build-efi.sh" "$out/Lin.efi"; ls -la "$out"
[ "${1:-}" = payload ] && exit 0
P=$UEFI/Platforms/Xiaomi/amethystPkg; [ -f "$P/amethyst.dsc" ] || { echo "uefi-amethyst not found, set UEFI="; exit 1; }
cp "$P/amethyst.dsc" "$W/dsc.bak"; cp "$P/amethyst.fdf" "$W/fdf.bak"; trap 'cp "$W/dsc.bak" "$P/amethyst.dsc"; cp "$W/fdf.bak" "$P/amethyst.fdf"' EXIT
mkdir -p "$P/Applications/Lin"; cp "$here/Lin.inf" "$out/Lin.efi" "$P/Applications/Lin/"
sed -i -E 's#Applications/(BadApple/BadApple|Doom/Doom)\.inf#Applications/Lin/Lin.inf#' "$P/amethyst.dsc" "$P/amethyst.fdf"; grep -q Lin.inf "$P/amethyst.fdf" || { echo "could not hook the starter in"; exit 1; }
cd "$UEFI"; for v in .venv venv; do if [ -f $v/bin/activate ]; then . $v/bin/activate; break; fi; done
export CLANGPDB_AARCH64_PREFIX=$X BADAPPLE_PAYLOAD_PATH=$out/payload.bin BADAPPLE_PAYLOAD_SIZE=$(stat -c%s "$out/payload.bin")
python3 build_uefi.py -d amethyst; cp Mu-amethyst-0.img "$out/linux-amethyst.img"; sha256sum "$out/linux-amethyst.img"
echo "fastboot boot linux-amethyst.img   (boot only, never flash)"
