# uefi-amethyst (TheTechGuy69 fork)

> **Bad Apple!! UEFI Player**: See [BADAPPLE.md](BADAPPLE.md) for the standalone RAM-booted Bad Apple player.

Mu-Silicium UEFI for the Xiaomi Redmi Note 14 Pro+ 5G (`amethyst`, SM7635), used to RAM-boot
[UniXNU iPadOS 17](https://github.com/TheTechGuy69/UniXNU-amethyst) with `fastboot boot`.
Fork of [IOS4Amethyst/uefi-amethyst](https://github.com/IOS4Amethyst/uefi-amethyst) (Project Silicium).

### Planned
- DarwinBoot menu modes (Normal / Diagnostic / GPU-safe), chosen with the volume keys
- Recovery entry that boots a known-good image
- Dual boot without a PC (later)

Maintainer: [TheTechGuy69](https://github.com/TheTechGuy69). License unchanged: BSD-2-Clause, GPL-2.0-or-later for the GPL folders.

---

# Project Silicium UEFI for ARM64-Based Devices

<!-- ![Banner](https://github.com/Project-Silicium/Mu-Silicium/blob/main/Resources/Pictures/Banner.png) -->

## Description

This Project focuses on Making ARM-Based Devices Boot Operating Systems like Windows or Linux using Custom UEFI Firmware.

### Amethyst UniXNU status

The `amethyst` branch supports RAM-only UniXNU handoff through `fastboot boot`.
It preserves the stock Amethyst ClockDxe, carries the embedded FAT payload to
DarwinBoot, publishes a GOP framebuffer, and exits boot services successfully.
Hardware testing reaches XNU's visible text console and the root-mount boundary;
the remaining root and platform work belongs to the device repository rather
than the firmware handoff.

## Resources

- [Status](Status.md)
- [Building](Building.md)
- [Guides](https://github.com/Project-Silicium/Guides/blob/main/README.md)
- [Discord Server](https://discord.gg/Dx2QgMx7Sv)

## Frequently asked Questions

### **Is my Device Supported in this Project?**
- To Check if your Device is Supported, Take a Look at the Status Page Referenced in the Section Above.

### **What do I do if my Device isn't Supported in this Project?**
- We made some Guides that Explain How to Port your Device that are Referenced in the Section Above.

## Credits

[Microsoft](https://github.com/microsoft/) for their [Project Mu](https://microsoft.github.io/mu/) which Powers this Project. <br>
[WOA-Project](https://github.com/WOA-Project/) for their [mu_andromeda_platforms](https://github.com/WOA-Project/mu_andromeda_platforms/) which is used as Base for this Project. <br>
[Project Aloha](https://github.com/Project-Aloha/) for their [mu_aloha_platforms](https://github.com/Project-Aloha/mu_aloha_platforms/) which is used as Reference for some SoCs. <br>
[Open Surface RT](https://openrt.gitbook.io/open-surfacert/) for their Help on Tegra Related Stuff.

[sonic011gamer](https://github.com/sonic011gamer/) and [halal-beef](https://github.com/halal-beef/) for their Amazing Work on Exynos Related Stuff.

[IOS4Amethyst](https://github.com/IOS4Amethyst) for the amethyst UniXNU port of this firmware.

## License

All code except drivers in `GPLDrivers` & `GPLApplications` & `GPLLibrary` directories are licensed under BSD-2-Clause. <br />
GPL Drivers are licensed under `GPLv2` or later license.
