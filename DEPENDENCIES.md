# Dependencies

Update this file whenever a dependency is adopted, changed or removed. Record purpose, minimum tested version, build/training/runtime scope, platform installation instructions, license and redistribution considerations. Do not require training dependencies for ordinary recognition unless technically necessary.

## Required development tools

| Tool | Purpose | Minimum version | License |
|---|---|---|---|
| GNU Make | Handwritten Makefiles | 4.3 tested | GPL-3.0-or-later |
| C++ compiler | Build recognition and training tools | GCC 13.3.0 tested (C++17) | Depends on compiler |

No CMake or Python. pkg-config is used by the current Makefile (1.8.1 tested). Minimum supported versions and Windows installation remain undetermined.

## Candidate libraries (not yet adopted)

| Library | Purpose | Scope |
|---|---|---|
| FreeType | Glyph rasterization | Training |
| HarfBuzz | Font shaping | Training |
| Fontconfig | Linux font discovery | Training |
| DirectWrite | Windows font discovery | Training |
| Core Text | Possible macOS font discovery | Training |
| LibTorch | Neural network training, possibly inference | Training; runtime TBD |

Versions, installation instructions and license/redistribution review are pending selection. FFmpeg licensing depends on build configuration; verify before distribution. Prefer minimal dependencies and prebuilt libraries where suitable. No dependency management framework is required.

## Initial development environment (Ubuntu, x86-64)

Reported installed versions, not minimum requirements or verified build compatibility:

- GCC C++ 13.3.0
- GNU Make 4.3
- pkg-config 1.8.1
- FFmpeg 6.1.1 (GPL-enabled distribution build)
- libavformat 60.16.100, libavcodec 60.31.102, libavutil 58.29.100 (detected by pkg-config)

## Adopted decoder dependency

FFmpeg 6.1.1 libraries listed above are tested with the C++ decoder on Ubuntu 24.04 x86-64. They are build and runtime dependencies for decoding (recognition and real-example preparation). The FFmpeg CLI is only an optional inspection utility; MKVToolNix is only an optional sample extraction utility.

Ubuntu development packages: `sudo apt install g++ make pkg-config libavformat-dev libavcodec-dev libavutil-dev`. This package command is guidance, not a newly tested installation. The existing Makefile links through pkg-config. No separate image library is needed for PAM export.

The local FFmpeg build is GPL-enabled. FFmpeg licensing depends on configuration; for public binary distribution prefer an LGPL-compatible build and review all applicable linking and redistribution obligations. RasterScribe source remains 0BSD. Windows builds and distribution licensing have not yet been validated.
