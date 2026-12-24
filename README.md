<p align="center">
  <img src="assets/sakura-banner.png" alt="Sakura Kernel, dark banner with cherry blossoms in front of a pink moon" width="100%">
</p>

<p align="center">
  <strong>OnePlus 9 Pro · SM8350 / Lahaina · Matrixx</strong><br>
  Linux 7.3.6 · Android 16 and 17
</p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#build">Build</a> ·
  <a href="#authorship-and-license">Authorship</a> ·
  <a href="#credits">Credits</a>
</p>

Sakura Beyond is a custom kernel for the OnePlus 9 Pro (`lemonadep`). The phone ships
with Linux 5.4, this kernel runs **Linux 7.3.6** on it. The Qualcomm platform code, the
OnePlus drivers and the device trees were ported to the new kernel and live in the same
source tree as the Android common kernel.

The kernel on the original base is
[Sakura.MTX-OP9-Pro](https://github.com/Madara273/Sakura.MTX-OP9-Pro).

> [!NOTE]
> Keep the `boot`, `vendor_boot` and `dtbo` images of a working kernel at hand
> before you flash this one.

| Branch | Purpose |
| :--- | :--- |
| `sakura-beyond-7.3` | Release kernel, small, without debugfs and audit. |
| `beyond-debug` | The same kernel with full logging, to find bugs. |

The configuration is [sakura-beyond_defconfig](arch/arm64/configs/sakura-beyond_defconfig).

## Features

| Feature | Included work |
| :--- | :--- |
| **CASS + WALT** | CASS places the tasks by load, capacity and idle latency. WALT only measures the load for schedutil. |
| **BORE** | Earlier turns for short bursts of work, on top of EEVDF. CASS picks the CPU, BORE the order on it. |
| **Sakura I/O** | Default scheduler for the flash storage, with read preference and bounded background writes. |
| **BBRv3** | Default TCP congestion control. TCP Prague, DualPI2 and CAKE are built in and can be selected by hand. |
| **MGLRU + zram** | Multi-generational LRU by default, zram with LZ4 and zstd as a second choice. |
| **LZ4 + zstd** | Development versions of LZ4 1.12.0 and of zstd after 1.6.0. |
| **LRNG** | Linux Random Number Generator v60. |
| **Pixelworks Iris 5** | Driver of the display chip in the 9 Pro, ported from Sakura 5.4. |
| **Fingerprint and AOD** | The bright spot under the finger and the dim layer reach the panel together, the always-on display has its low-light mode. |
| **KernelSU Next + SUSFS** | Built-in root support with SUSFS v2.4.0 and a hook in the syscall table. |
| **Wi-Fi monitor + injection** | Monitor mode and packet injection on the built-in QCA6490. |
| **NetHunter adapters** | RTL8812AU, RTL8814AU, AR9271 and MT7612U for Wi-Fi, USB Bluetooth, HackRF, Airspy, the HID gadget and USB/IP. |
| **NTFS** | The new in-kernel driver with the upstream changes up to 7.5-rc1. |
| **ThinLTO** | Link-time optimization of the whole kernel in Clang builds. |

> The firmware files of the external adapters are not part of the kernel.

## Build

```sh
./build.sh
```

The script asks for the compiler, Eva GCC or Neutron Clang, and creates an AnyKernel3
ZIP. `./build.sh --bazel` builds with Kleaf instead, `./build.sh --help` lists the options.

## Authorship and license

The kernel is licensed under [GPL-2.0](COPYING). You are free to use, change and share
this code, also in a kernel of your own. The license asks for this in return:

* **Keep the notices.** Copyright, author and license notices stay in the files (section 1).
* **Mark your changes.** A changed file has to say that you changed it, and when (section 2a).
* **Share the source.** Whoever gets your kernel can also get its complete source (section 3).

Removing somebody's notice and putting your own name in its place breaks the first
point, and section 4 ends the rights of those who break the license.

Please keep the author of a commit as well. Git does it by itself:

```sh
git cherry-pick -x <commit>
```

This leaves the author, the date and the `Signed-off-by` lines as they are and notes where
the commit comes from. If you had to adapt it, add your own `Signed-off-by` below the
others. My commits are signed with my SSH key, so their origin can be checked at any time.

This section explains the license in short. It adds no terms to GPL-2.0, and the full
text in [COPYING](COPYING) is what counts. Work of other people in this tree stays theirs,
under the notices in the files and in the commits.

## Credits

Linux and Android common kernel contributors, Qualcomm and OnePlus OSS.
Varakumar and TogoFire for their work on SM8350 and new kernels,
Sultan Alsawaf for CASS, Masahito Suzuki for BORE, the BBR team at Google for BBRv3,
Oleksandr Natalenko and CachyOS for the ports of BBRv3 and BORE to new kernels,
the L4S team for TCP Prague, Stephan Müller for LRNG,
Yann Collet and the LZ4 and zstd developers, Namjae Jeon, Hyunchul Lee and the ntfs
developers, Juhyung Park for the uname override and the LZ4 port,
Loukious for the Wi-Fi monitor and injection work, Re4son and the Kali NetHunter
developers for the injection patches, KernelSU Next, simonpunk for SUSFS and the
AnyKernel3 contributors.

Maintained by [Madara273](https://github.com/Madara273) ·
[ravenhoxs@gmail.com](mailto:ravenhoxs@gmail.com)
