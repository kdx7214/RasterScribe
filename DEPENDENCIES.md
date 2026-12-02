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

## Initial development environment (Ubuntu, x86-64)

Reported installed versions, not minimum requirements or verified build compatibility:

- GCC C++ 13.3.0
- GNU Make 4.3
- pkg-config 1.8.1
- FFmpeg 6.1.1 (GPL-enabled distribution build)
- libavformat 60.16.100, libavcodec 60.31.102, libavutil 58.29.100 (detected by pkg-config)

Investigate FFmpeg/ffprobe command-line extraction before adopting linked FFmpeg libraries. The executable would still be an external runtime dependency, but would avoid a compile/link dependency. Require faithful native bitmap geometry, transparency and timing; use linked libraries or another approach if CLI extraction cannot preserve the necessary information. No decoder dependency has yet been adopted.
