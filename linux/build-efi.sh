#!/bin/bash
# build-efi.sh OUT.efi [defines]
set -e; h=$(cd "$(dirname "$0")" && pwd); o=$1; shift; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
clang --target=aarch64-unknown-windows -ffreestanding -fno-builtin -nostdinc -isystem $(clang -print-resource-dir)/include -O2 -mno-stack-arg-probe -Wall -Wextra "$@" -c $h/lin_uefi.c -o $t/a.o
lld-link /subsystem:efi_application /entry:EfiMain /nodefaultlib /align:4096 /filealign:4096 /timestamp:0 /out:$o $t/a.o 2>/dev/null
