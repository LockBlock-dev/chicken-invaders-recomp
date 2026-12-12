# Chicken Invaders (2002): Byte-for-Byte Recompilation

A 1:1 source-level recompilation of the original 2002 Windows release of [**Chicken Invaders**](https://www.interactionstudios.com/chickeninvaders.php) by InterAction studios (`ChickenInvaders.exe`, 417,280 bytes, 32-bit Borland C++Builder 3 / BCC32 5.3 + VCL 3.5 + DirectX 7), achieving **0 semantic differences** across the entire PE image (`175/175` functions raw byte-exact at their exact shipped VAs; identical normalized SHA-256 `04fe627fe48e6f1544004babefa950f0b687cbc11bf4f4a7fe22a5b0e89acd9c`).

## Repository Layout

- [`src/`](src/): The 4 original C++ translation units and core headers.
- [`res/`](res/): Recovered `.dfm` form definitions and icon.
- [`tools/`](tools/): Resource compiler, byte-parity verifier, and `manifest.csv`.
- [`Makefile`](Makefile): Standalone build and verification.
- [`LICENSE`](LICENSE): GNU Affero General Public License v3.0.

## Toolchain & Verification Hashes

Building a byte-identical executable requires the exact 1998/1999 toolchain inputs under 32-bit [Wine](https://www.winehq.org/) (tested with Wine 9.0) and Python 3:

1. **Borland C++Builder 3 Professional**: [Internet Archive (`borland-cpp-builder-3-professional`)](https://archive.org/details/borland-cpp-builder-3-professional) (ISO SHA-1: `b4956fc9762d278aed6b47c85bcb9d8cd277c772`)
2. **Microsoft DirectX 7.0 SDK**: [Internet Archive (`dx7sdk-7001`)](https://archive.org/details/dx7sdk-7001) (`dx7sdk-7001.exe` SHA-1: `3e65a4409df2043540b4a8c70b697a198366589c`) or [GitHub (`oxiKKK/dx7sdk`, `dx7sdk-700.1/`)](https://github.com/oxiKKK/dx7sdk)

Verify your extracted toolchain files against these SHA-256 hashes:

| Component | File | SHA-256 |
|---|---|---|
| C++Builder 3 | `BIN/BCC32.EXE` | `d0a4999ac473be77e454626c2653463c1269bfe1556a4019e0ad55eea6d37e60` |
| C++Builder 3 | `BIN/ILINK32.EXE` | `1036d07fc7444551ba931c48f3266b746484421629be1bc73bf02684532ab06c` |
| C++Builder 3 | `LIB/C0W32.OBJ` | `1d1e8969376880df532ba942c9f985e09f1af46c06167b0357904ef5ead46f13` |
| C++Builder 3 | `LIB/OBJ/SYSINIT.OBJ` | `df499e58d2dde46122c375a7fa4d3f7c848f65fe19047f59fc997f98f5a349ac` |
| C++Builder 3 | `LIB/CP32MT.LIB` | `2c3a921bcb999a33e74f432c17c7b2421461cc8ebaeaa173fc089c528da157e1` |
| C++Builder 3 | `LIB/IMPORT32.LIB` | `b5b683d3229d46114b33c7d6929bb92fcefd125ae77e9773f40362ee78315182` |
| C++Builder 3 | `LIB/RELEASE/VCL35.LIB` | `44462b3d39e0ba53539a58c67ddaac51462574845357c715dab222f073a51061` |
| C++Builder 3 | `LIB/RELEASE/VCLE35.LIB` | `da192e37c989254a5912d7d81cbd15ceb94d05bbebdeddaee19b1c4fa7ecf8fe` |
| DirectX 7 SDK | `lib/borland/dxguid.lib` | `538c57fbe12f1037036f8d72ec89038b158221ce22cc4e73e69b85e1226b41ce` |
| DirectX 7 SDK | `lib/borland/dinput.lib` | `9c43f4fa350dea9054305b8b6fd7b03b1a2e47c993ca7aa60a24620bb0da0417` |
| DirectX 7 SDK | `lib/borland/ddraw.lib` | `3e2dba324a911846944e30fe1802398e687d1566310f1ea5c2503fd292010853` |
| DirectX 7 SDK | `include/ddraw.h` (CRLF / LF) | `48f1cb4499591694daeaff7859e6570b1489e2f6c5f36b5c4bf6dce7647c0b39` / `d21eaabb3f52dd628560b7da1faedfe016e08f51600203ae23ceada661b6ac77` |
| DirectX 7 SDK | `include/dsound.h` (CRLF / LF) | `2318e30c73d68739011648b52f198d8e1174a0a9382928f6496cd016d4dae6e0` / `bf3a5eb90c1b67af5b38ed14f0ac7724ff6d11868f890b8b9ff0441e0965e228` |

## Quick Start & Verification

```bash
make all \
  CB3=/path/to/cppbuilder3 \
  DX7SDK=/path/to/dx7sdk \
  SHIP_EXE=/path/to/ChickenInvaders.exe
```

If `wine` is not on your `PATH`, pass `WINE=/path/to/wine`. If `SHIP_EXE` is omitted, you can still build `build/ChickenInvaders.exe` with `make exe CB3=... DX7SDK=...`. Running `make verify` against the shipped `ChickenInvaders.exe` (`a9a2d28d527d6a2d1153223e4e41ea75cc24eecacb46f57bd29623fecf2db905`) verifies `175/175` functions raw byte-exact and an identical normalized SHA-256 (`04fe627fe48e6f1544004babefa950f0b687cbc11bf4f4a7fe22a5b0e89acd9c`).

## License

This project is licensed under the GNU Affero General Public License v3.0 (see [`LICENSE`](LICENSE) for details).

## Legal Notice

*Chicken Invaders* and all associated characters, names, assets, and trademarks (including the application icon [`res/MAINICON.ico`](res/MAINICON.ico)) are the intellectual property of [InterAction studios](https://www.interactionstudios.com/). This project is an independent, non-commercial reverse-engineering and software-preservation effort; it is not affiliated with, sponsored by, or endorsed by InterAction studios. No game data (`ChickenInvaders.dat`) or proprietary binaries are distributed in this repository; you must supply your own legal copy of the game data to run the compiled executable.
