#!/bin/bash
# build.sh OUT.efi [extra defines]   builds DOOM as an AArch64 UEFI program with clang + lld-link
set -e; here=$(cd "$(dirname "$0")" && pwd); D=${DOOM_SRC:-$here/doomgeneric/doomgeneric}; out=$1; shift; tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
CF="--target=aarch64-unknown-windows -fgnuc-version=4.2.1 -U_WIN32 -U_WIN64 -U_MSC_VER -ffreestanding -fno-builtin -nostdinc -isystem $(clang -print-resource-dir)/include -O2 -fno-strict-aliasing -fwrapv -fno-stack-protector -mno-implicit-float -std=gnu11 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -I$here/libc -I$here -I$D"
SRC=$(sed -n 's/^SRC_DOOM = //p' "$D/Makefile" | tr ' ' '\n' | sed 's/\.o$/.c/' | grep -v doomgeneric_xlib)
CF=${CF/-mno-implicit-float/}
for s in $SRC; do clang $CF -w "$@" -c "$D/$s" -o "$tmp/${s%.c}.o" & [ $(jobs -r | wc -l) -ge 8 ] && wait -n; done; wait
clang $CF -Wall -Wextra -Wno-unused-function -Wno-sign-compare "$@" -c $here/mini.c -o $tmp/mini.o; clang $CF -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare "$@" -c $here/doom_uefi.c -o $tmp/doom_uefi.o
lld-link /subsystem:efi_application /entry:EfiMain /nodefaultlib /align:4096 /filealign:4096 /timestamp:0 /out:$out $tmp/*.o; ls -la $out
