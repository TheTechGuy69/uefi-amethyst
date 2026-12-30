# lin1: mainline Linux on amethyst (Redmi Note 14 Pro+ 5G, SM7635)
Unmodified Linux v7.4-rc7 (github.com/torvalds/linux), a small device tree, one program (`init.c`) and a UEFI starter (`lin_uefi.c`).
**Only `fastboot boot`, never flash.** No block, network, USB, regulator or clock drivers in the kernel. Works on the real phone (30 December 2026).
Build in WSL: `UEFI=~/badapple-boot/uefi-amethyst ./build-lin1.sh`.
Codes: LX-02 no kernel in the image, LX-03 memory, LX-04 device tree refused, LX-05 firmware refuses the kernel, LX-06 kernel came back.
Licenses: init.c GPL-2.0-or-later, starter BSD-2-Clause-Patent, device tree BSD-3-Clause, Linux GPL-2.0.
