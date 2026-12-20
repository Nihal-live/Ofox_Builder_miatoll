# Device tree for Redmi miatoll devices (codenamed _curtana/excalibur/joyeuse/gram_)


## Device specifications

| Device                  | Redmi miatoll (Note 9S/Pro/Pro Max/POCO M2 Pro)             |
| ----------------------- | :---------------------------------------------------------- |
| SoC                     | Qualcomm SM7125 Snapdragon 720G                             |
| CPU                     | Octa-core (2x2.3 GHz Kryo 465 Gold & 6x1.8 GHz Kryo 465 Silver) |
| GPU                     | Adreno 618                                                  |
| Memory                  | 4GB / 6GB RAM                                               |
| Shipped Android version | 10 (MIUI 11)                                                |
| Storage                 | 64/128GB                                                    |
| MicroSD                 | MicroSDXC                                                   |
| Battery                 | Non-removable Li-Po 5020 mAh                                |
| Display                 | 1080 x 2400 pixels, 20:9 ratio, 6.67 inches, IPS LCD (~395 ppi density)                              |

## Device image

![Redmi Note 9S](https://camo.githubusercontent.com/ffd6c3fbdcb8e4cc6ed9ad884b32a9d5009d307a8bae29e760019f8457e8fcf5/68747470733a2f2f63646e2d66696c65732e6b696d6f76696c2e636f6d2f64656661756c742f303030342f33362f7468756d625f3333353731385f64656661756c745f6269672e6a706567 "Redmi Note 9S")

---
## Kernels
- [FBE v1](https://github.com/Klozz/android_kernel_xiaomi_sm6250)

- [FBE v2](https://github.com/RiteshSahany/kernel_xiaomi_sm6250.git)

---
## Copyright notice
 ```
  /*
  *  Copyright (C) 2020-2026 The OrangeFox Recovery Project
  *
  * This program is free software: you can redistribute it and/or modify
  * it under the terms of the GNU General Public License as published by
  * the Free Software Foundation, either version 3 of the License, or
  * (at your option) any later version.
  *
  * This program is distributed in the hope that it will be useful,
  * but WITHOUT ANY WARRANTY; without even the implied warranty of
  * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  * GNU General Public License for more details.
  *
  * You should have received a copy of the GNU General Public License
  * along with this program.  If not, see <http://www.gnu.org/licenses/>.
  *
  */
  ```

## Build OrangeFox 12.1

This tree targets OrangeFox `fox_12.1`. In GitHub Actions, run **OrangeFox Compile** from the Actions tab and select the encryption variant matching the ROM on the device. The workflow syncs OrangeFox source, checks that the variant's matching prebuilt kernel and DTBO exist, and runs `mka adbd recoveryimage`. It uploads `recovery.img` and any matching OrangeFox ZIP produced in the output directory.

For a local build, place this tree at `device/xiaomi/miatoll` in a clean OrangeFox 12.1 source checkout, then use a fresh shell:

```bash
export FOX_BUILD_DEVICE=miatoll
export FOX_VARIANT=FBEv2 # or FBEv1, only if it matches the installed ROM
export ALLOW_MISSING_DEPENDENCIES=true
export LC_ALL=C
source build/envsetup.sh
lunch twrp_miatoll-eng
mka adbd recoveryimage
```

The default build uses the checked-in, variant-specific prebuilts; it does not build the kernel source. `FOX_BUILD_FULL_KERNEL_SOURCES=1` selects the in-tree kernel build path and requires the documented kernel checkout/config/toolchain. Do not mix FBEv1 and FBEv2 kernel, DTB/DTBO, and fstab sets. A successful compile is not proof of a safe boot or working decryption: test boot, mounting, decryption, USB, and recovery operations on the intended firmware before distribution.

OrangeFox `FOX_` settings in `vendorsetup.sh` are kept distinct from the [`AERA_` flags in the AERA wiki](https://aera-recovery.com/wiki/); AERA switches are not valid substitutes in an OrangeFox 12.1 tree.
