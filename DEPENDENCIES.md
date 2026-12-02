# Dependencies

Update this file whenever a dependency is adopted, changed or removed. Record purpose, minimum tested version, build/training/runtime scope, platform installation instructions, license and redistribution considerations. Do not require training dependencies for ordinary recognition unless technically necessary.

## Required development tools

| Tool | Purpose | Minimum version | License |
|---|---|---|---|
| GNU Make | Handwritten Makefiles | TBD | GPL-3.0-or-later |
| C++ compiler | Build recognition and training tools | TBD | Depends on compiler |

No CMake or Python. Exact compiler versions and platform installation commands will be recorded after local verification.

## Candidate libraries (not yet adopted)

| Library | Purpose | Scope |
|---|---|---|
| FFmpeg (libavformat, libavcodec, libavutil) | VobSub and PGS decoding | Recognition and training |
| FreeType | Glyph rasterization | Training |
| HarfBuzz | Font shaping | Training |
| Fontconfig | Linux font discovery | Training |
| DirectWrite | Windows font discovery | Training |
| Core Text | Possible macOS font discovery | Training |
| LibTorch | Neural network training, possibly inference | Training; runtime TBD |

Versions, installation instructions and license/redistribution review are pending selection. FFmpeg licensing depends on build configuration; verify before distribution. Prefer minimal dependencies and prebuilt libraries where suitable. No dependency management framework is required.
