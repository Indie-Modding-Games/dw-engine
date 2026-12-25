# Graphics diagnosis

When the game cannot run on the player's graphics card, or runs worse than it could, the player gets the exact reason,
with the real names (card, driver version, the program in the way), what to do in numbered steps, a button to the
right driver page, and what the game does meanwhile. The same diagnosis feeds every place that talks about it: the
launcher's first check, the dialog after a failed start (exit 114), the dialog after an early device loss (exit 113),
and the game's own notice in software or compatible mode. Nothing is looked up online: the tables below are part of the
game.

## Who does what

| Part | Where | What it does |
|---|---|---|
| Facts | `packages/engine/rhi/src/system_facts.cpp` | Reads the computer: every Vulkan device of a fresh instance (properties, driver id, features, largest device-local heap), the system's display adapters with or without a Vulkan driver, implicit layers, remote session, virtual machine, laptop |
| Reasons | `packages/engine/rhi/src/RhiGpuDiagnosis.cpp` | Pure function `diagnose(facts)`: reason codes, most actionable first, with their values. Unit tests per case in `rhi/tests/gpu_diagnosis_test.cpp` |
| JSON | `diagnosisJson` | `dwe-game --check-system` prints it as `diagnosis=<json>`; a failed start writes `dwe-diagnosis 1 <json>` to the game's log |
| Advice | [`diagnosis.rs`](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/apps/launcher/src-tauri/src/diagnosis.rs) (dw-launcher) | Turns each code into step keys and buttons (driver pages, Windows graphics settings), builds the report "Copy details" copies; cargo tests |
| Text | [`app.js`](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/apps/launcher/ui/js/app.js) (dw-launcher, `adviceBlock`), `ui/js/i18n/*.js` (`why.*`) | What happened, why, the numbered steps, the buttons, what the game does meanwhile, the other reasons, the collapsed details, in 9 languages |
| In game | `packages/ui_classic/packs/ui_classic/ui/software_notice`, `localization/*/software_notice.yaml` | The notice names the reason the launcher passed in `DWE_GRAPHICS_REASON` (`code\|key=value\|…`), or, in compatible mode without the launcher, the game's own first reason |

When the launcher narrows the drivers to its software one (`VK_DRIVER_FILES`), the game cannot see the real card any
more: the reason then comes from the launcher's own check, made before narrowing.

## Reasons

Blockers come first, then warnings, then information. Within each, the one the player can act on comes first; a
"Vulkan too old" or "missing features" reason whose fix is not a driver moves down. The launcher leaves out a reason an
earlier one already covers: an older Vulkan or the compatible path under "driver too old" for the same card, "no
graphics card" under a named adapter, "integrated card" under "dedicated card unused" (`covers` in `diagnosis.rs`).

| Code | When | Fix | Steps |
|---|---|---|---|
| `no-loader` | `libvulkan` / `vulkan-1.dll` missing (the probe cannot start) | driver | Linux: install the loader package; else install the driver |
| `window-failed` | The window or its surface did not open | settings | Close full-screen programs; on Linux without `DISPLAY`/`WAYLAND_DISPLAY`, start from the desktop. The launcher does not step down to a slower mode for it |
| `remote-session` | Remote desktop (`SM_REMOTESESSION`, RDP/remote adapters) | settings | Play at the computer; game streaming tools |
| `implicit-layers` | Vulkan failed and a known overlay layer is installed | settings | Close the named programs (OBS, Overwolf, RivaTuner, Bandicam, ReShade, MangoHud, Epic, Steam, AMD switchable graphics, GamePP, WeGame), update them |
| `basic-display-adapter` | Windows' basic display adapter or no vendor driver | driver | Install the maker's driver, restart |
| `dedicated-gpu-unused` | A laptop's dedicated card has no Vulkan device or is not the one picked | driver | Windows: Settings › System › Display › Graphics (`ms-settings:display-advancedgraphics`), NVIDIA/AMD panel, driver. Linux: driver, `prime-run` / `DRI_PRIME=1` |
| `driver-too-old` | Driver older than the first with Vulkan 1.3 (table below), on a family that can run it | driver | Install the named version or newer |
| `no-vendor-driver` | An adapter with no Vulkan driver (Linux: `nouveau`, no driver) | driver | Install the driver |
| `out-of-memory` | `VK_ERROR_OUT_OF_*_MEMORY` at start | settings | Close programs, Performance preset |
| `device-lost` | `VK_ERROR_DEVICE_LOST` at start or in the first seconds | driver | Update, clean install, no overclock |
| `vulkan-too-old` | The card reports Vulkan 1.0 or 1.1 | driver, hardware or `no-known-driver` by family | Update the driver, or the card cannot |
| `missing-features` | Vulkan 1.2 without the compatible path's features | driver or hardware | Same |
| `instance-failed`, `device-failed` | `VK_ERROR_INCOMPATIBLE_DRIVER`, `VK_ERROR_INITIALIZATION_FAILED` and others | driver | Clean driver install, close overlays |
| `virtual-machine` | DMI vendor/product or a virtual adapter | settings | 3D acceleration, play on the host |
| `compatible-path` | Plays on the Vulkan 1.2 compatible path | driver or none | Update the driver when it would raise it |
| `hardware-no-vulkan` | An adapter whose family never had Vulkan | hardware | A newer card |
| `no-gpu` | Nothing else explains it | unknown | Install the driver |
| `low-vram` | A discrete card with less than 1 GiB | hardware | Performance preset |
| `integrated-gpu` | The chosen card is integrated | information | Charger, Performance preset |

## Driver decoding

`VkPhysicalDeviceProperties::driverVersion` is written each maker's way: NVIDIA packs 10.8.8.6 bits (566.36),
Intel on Windows packs `raw >> 14` and `raw & 0x3fff` (101.5186), Mesa and AMD use `VK_MAKE_VERSION`. AMD's own
driver reports its Vulkan driver version (2.0.x), not the Adrenalin one, so it has no row in the table.

## Tables (checked 2026-11-27)

First drivers with Vulkan 1.3:

| Driver | Version | Source |
|---|---|---|
| NVIDIA, Windows | 511.65 | NVIDIA release notes, 2022-02-01 |
| NVIDIA, Linux | 510.47.03 | NVIDIA production branch, 2022-02-01 |
| Intel, Windows | 101.1660 | geeks3d, 2022-04-01 |
| Mesa RADV and ANV | 22.0.0 | docs.mesa3d.org/relnotes/22.0.0.html, 2022-03-09 |

What a family reaches with its newest driver: NVIDIA Fermi and older and AMD TeraScale never had Vulkan; NVIDIA
Kepler stops at Vulkan 1.2 (474.89 on Windows); Intel has no Windows Vulkan driver before the 6th generation; on Linux
Mesa's hasvk gives Ivy Bridge and Haswell Vulkan 1.2 and Broadwell 1.3; AMD GCN 1 to 3 on Windows end with the 22.6.1
legacy driver, whose Vulkan version is not published (unknown: the advice says "a newer driver may fix it").

Overlay layers come from their manifests and from other engines' workarounds; drivers' own helper layers (NVIDIA
Optimus, Mesa device select) are not reported.

## Phones (checked 2026-12-23)

On Android the driver comes with the system, so the only fix a player has is a system update, and the check reads
nothing but Vulkan. The features every path needs are one list, `packages/engine/rhi/src/RequiredFeatures.hpp`: the
device selection, the facts and the diagnosis walk it. A Vulkan 1.1 phone never runs the game; a 1.2 one does with
both extensions of the compatible path, but only about 50 of the 1422 reports with Vulkan 1.2 or newer stop at 1.2.

Each row is a report of vulkan.gpuinfo.org and a case of `rhi/tests/PhoneDevicesTest.cpp`. The Android version may be
a custom system, and the driver a replaced one.

| GPU | Phone | Android | Vulkan / driver | Runs | Fix | Report |
|---|---|---|---|---|---|---|
| Adreno 610 | OPPO CPH2565 | 15 | 1.1 / 512.615.92 | no: Vulkan 1.1 | none known | [54427](https://vulkan.gpuinfo.org/displayreport.php?id=54427) |
| Adreno 619 | HONOR RBN-NX3 | 14 | 1.1 / 512.530.0 | no: Vulkan 1.1 | none known | [54229](https://vulkan.gpuinfo.org/displayreport.php?id=54229) |
| Adreno 619 | motorola moto g85 5G | 16 | 1.3 / 512.762.45 | no: `shaderInt64` | none known | [49390](https://vulkan.gpuinfo.org/displayreport.php?id=49390) |
| Adreno 642L | samsung SM-A528B | 17 | 1.1 / 512.530.0 | no: Vulkan 1.1 | none known | [53290](https://vulkan.gpuinfo.org/displayreport.php?id=53290) |
| Adreno 650 | OnePlus IN2021 | 13 | 1.1 / 512.502.0 | no: Vulkan 1.1 | none known | [54269](https://vulkan.gpuinfo.org/displayreport.php?id=54269) |
| Adreno 660 | samsung SM-G998W | 15 | 1.1 / 512.530.0 | no: Vulkan 1.1 | none known | [54496](https://vulkan.gpuinfo.org/displayreport.php?id=54496) |
| Adreno 725 | Xiaomi 23049PCD8G | 16 | 1.1 / 512.615.95 | no: Vulkan 1.1 | system update | [49420](https://vulkan.gpuinfo.org/displayreport.php?id=49420) |
| Adreno 725 | Xiaomi 23049PCD8G | 15 | 1.3 / 512.762.36 | yes, 1.3 | – | [43617](https://vulkan.gpuinfo.org/displayreport.php?id=43617) |
| Adreno 730 | samsung SM-S711W | 16 | 1.1 / 512.615.103 | no: Vulkan 1.1 | system update | [54185](https://vulkan.gpuinfo.org/displayreport.php?id=54185) |
| Adreno 730 | Xiaomi 22081212C | 17 | 1.3 / 512.762.49 | yes, 1.3 | – | [54222](https://vulkan.gpuinfo.org/displayreport.php?id=54222) |
| Adreno 740 | OnePlus CPH2585 | 16 | 1.3 / 512.676.1 | no: `shaderInt64` | system update | [54475](https://vulkan.gpuinfo.org/displayreport.php?id=54475) |
| Adreno 750 | samsung SM-S928B | 17 | 1.3 / 512.762.1 | yes, 1.3 | – | [53683](https://vulkan.gpuinfo.org/displayreport.php?id=53683) |
| Mali-G52 | vivo V2333 | 16 | 1.1 / 32.1.0 | no: Vulkan 1.1 | none | [53741](https://vulkan.gpuinfo.org/displayreport.php?id=53741) |
| Mali-G52 | Xiaomi 25078PC3EE | 15 | 1.3 / 49.1.0 | no: descriptor indexing | none | [54243](https://vulkan.gpuinfo.org/displayreport.php?id=54243) |
| Mali-G57 | motorola moto g77 | 16 | 1.3 / 38.1.0 | no: `shaderInt64` | system update | [54319](https://vulkan.gpuinfo.org/displayreport.php?id=54319) |
| Mali-G57 | Xiaomi 25040RP0AC | 16 | 1.3 / 54.1.0 | yes, 1.3 | – | [54215](https://vulkan.gpuinfo.org/displayreport.php?id=54215) |
| Mali-G68 | samsung SM-M176B | 17 | 1.3 / 38.1.0 | no: `shaderInt64` | system update | [54439](https://vulkan.gpuinfo.org/displayreport.php?id=54439) |
| Mali-G68 | samsung SM-A346M | 17 | 1.3 / 49.1.0 | yes, 1.3 | – | [54109](https://vulkan.gpuinfo.org/displayreport.php?id=54109) |
| Mali-G76 | samsung SM-G973F | 16 | 1.1 / 38.1.0 | no: Vulkan 1.1 | none known | [47240](https://vulkan.gpuinfo.org/displayreport.php?id=47240) |
| Mali-G710 | OnePlus OPD2203 | 16 | 1.1 / 32.1.0 | no: Vulkan 1.1 | system update | [52734](https://vulkan.gpuinfo.org/displayreport.php?id=52734) |
| Mali-G710 | Google Pixel Fold | 17 | 1.4 / 54.3.0 | yes, 1.4 | – | [53966](https://vulkan.gpuinfo.org/displayreport.php?id=53966) |
| Mali-G715 | Xiaomi 23078PND5G | 16 | 1.3 / 38.1.0 | no: `shaderInt64` | system update | [51862](https://vulkan.gpuinfo.org/displayreport.php?id=51862) |
| Mali-G715 | Google Pixel 9 | 17 | 1.4 / 54.3.0 | yes, 1.4 | – | [51222](https://vulkan.gpuinfo.org/displayreport.php?id=51222) |
| Xclipse 530 | samsung SM-A376U1 | 16 | 1.3 / 24.0.533 | yes, 1.3 | – | [50343](https://vulkan.gpuinfo.org/displayreport.php?id=50343) |
| Xclipse 940 | samsung SM-S921B | 17 | 1.3 / 25.3.3 | yes, 1.3 | – | [53986](https://vulkan.gpuinfo.org/displayreport.php?id=53986) |
| PowerVR GE8320 | LUNA T10 | 12 | 1.1 / 1.386.1368 | no: Vulkan 1.1 | none | [54463](https://vulkan.gpuinfo.org/displayreport.php?id=54463) |
| PowerVR GE8322 | Mobicel Spectra_J2 | 15 | 1.3 / 1.598.191 | no: descriptor indexing | none | [54332](https://vulkan.gpuinfo.org/displayreport.php?id=54332) |
| PowerVR BXM-8-256 | motorola moto g73 5G | 16 | 1.1 / 1.473.1398 | no: Vulkan 1.1 | unknown | [54280](https://vulkan.gpuinfo.org/displayreport.php?id=54280) |
| PowerVR CXTP-48-1536 | Google Pixel 11 Pro | 17 | 1.4 / 1.677.310 | yes, 1.4 | – | [54199](https://vulkan.gpuinfo.org/displayreport.php?id=54199) |

Families whose drivers seen so far all miss something (fix `no-known-driver`: a later one could change it, so the player
is not told that nothing ever will): Adreno 2xx to 6xx, Mali-T, Mali-G31, G51, G71, G72 and G76. Families that lack
descriptor indexing even with a Vulkan 1.3 driver (fix `hardware`): Mali-G52 and PowerVR GE8xxx.

Block compression never decides: the only BC7 texture has an RGBA8 copy.

## Trying it

`dwe-game --check-system` prints the diagnosis. `VK_DRIVER_FILES=/nonexistent.json` hides every driver;
`VK_DRIVER_FILES=<lvp_icd.json>` leaves only lavapipe. The launcher's page can be looked at in a browser with a mock
of `window.__TAURI__` that answers `check_system` with an `advice` list.
