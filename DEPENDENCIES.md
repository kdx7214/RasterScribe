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
| HarfBuzz | Font shaping | Training |
| DirectWrite | Windows font discovery | Training |
| Core Text | Possible macOS font discovery | Training |

Versions, installation instructions and license/redistribution review are pending selection. FFmpeg licensing depends on build configuration; verify before distribution. Prefer minimal dependencies and prebuilt libraries where suitable. No dependency management framework is required.

## Initial development environment (Linux Mint 22.3, Ubuntu 24.04 package base, x86-64)

Reported installed versions, not minimum requirements or verified build compatibility:

- GCC C++ 13.3.0
- GNU Make 4.3
- pkg-config 1.8.1
- FFmpeg 6.1.1 (GPL-enabled distribution build)
- libavformat 60.16.100, libavcodec 60.31.102, libavutil 58.29.100 (detected by pkg-config)

## Adopted decoder dependency

FFmpeg 6.1.1 libraries listed above are tested with the C++ decoder on Linux Mint 22.3 (Ubuntu 24.04 package base), x86-64. They are build and runtime dependencies for decoding (recognition and real-example preparation). The FFmpeg CLI is only an optional inspection utility; MKVToolNix is only an optional sample extraction utility.

Ubuntu development packages: `sudo apt install g++ make pkg-config libavformat-dev libavcodec-dev libavutil-dev`. This package command is guidance, not a newly tested installation. The existing Makefile links through pkg-config. No separate image library is needed for PAM export.

The local FFmpeg build is GPL-enabled. FFmpeg licensing depends on configuration; for public binary distribution prefer an LGPL-compatible build and review all applicable linking and redistribution obligations. RasterScribe source remains 0BSD. Windows builds and distribution licensing have not yet been validated.

## Adopted synthetic generator dependencies

| Library | Purpose | Scope | Reported pkg-config version | License |
|---|---|---|---|---|
| FreeType | Glyph rasterization | Training only | 26.1.20 | FreeType License or GPLv2 |
| Fontconfig | Linux font discovery | Training only | 2.15.0 | Permissive Fontconfig license |

Ubuntu installation: `sudo apt install libfreetype-dev libfontconfig1-dev`.

Verification: `pkg-config --modversion freetype2 fontconfig`.

Both packages are installed, detected and successfully used to compile and run rsgen as of 2026-12-02. The FreeType value is the reported pkg-config version, not necessarily the upstream release number. Generator compilation is verified locally; minimum supported versions remain undetermined. These dependencies will not be required by the decoder or ordinary OCR inference. HarfBuzz remains a candidate; Windows font discovery is deferred.

## Adopted neural network dependency

LibTorch 2.7.1 CPU-only, Linux x86-64, C++11 ABI, shared with dependencies. Training dependency; final inference dependency remains undecided. PyTorch uses a BSD-style license; review bundled third-party notices before redistribution. Minimum supported version and other platforms are not established.

Install the official archive locally (no root, Python or CMake):

```sh
mkdir -p ~/libraries
cd ~/libraries
wget https://download.pytorch.org/libtorch/cpu/libtorch-cxx11-abi-shared-with-deps-2.7.1%2Bcpu.zip -O libtorch-2.7.1-cpu.zip
unzip libtorch-2.7.1-cpu.zip
```

From the repository, run `make rstorch_test && ./rstorch_test`. Override LIBTORCH_DIR if needed. The Makefile uses C++17, the C++11 ABI and an embedded runtime library path. Verified 2026-12-02 with GCC 13.3.0: gradient check passed, initial loss 10.0235, final loss 4.88853e-13. No warnings reported. Do not commit library binaries.

Development hardware: Ryzen 7 9800X3D (8 cores/16 threads), 32 GB RAM, Radeon RX 9070 XT (16 GB VRAM), kernel 7.0.0-44-generic. Distribution rocminfo 5.7.1 fails to recognize the GPU; No working GPU compute environment is currently established. GPU-enabled LibTorch and ROCm compatibility remain unverified. CPU baseline first; AMD AMF update pending, not installed during Tests 68–74.

CPU LibTorch also successfully compiled and ran rstrain_smoke and rstrain on 2026-12-02, including model/optimizer checkpoint serialization and mid-epoch continuation. No new dependency adopted. Inference runtime and GPU support remain undecided.

## Optional training review GUI

Qt6 Widgets 6.4.2 tested locally on Linux Mint 22.3; Qt5Widgets 5.15.13 also installed but not used. Build `make rsreview` via pkg-config Qt6Widgets, C++17 and handwritten Makefile. Ubuntu package guidance: `sudo apt install qt6-base-dev`. Qt is not required by core OCR, decoding or training. Qt Widgets is available under LGPLv3/GPL and commercial licensing options; verify applicable module and redistribution obligations before distributing binaries. DejaVu Sans Mono is the preferred local editor font (14pt); no font files bundled. Windows GUI build and minimum versions not established.

## Experimental OCR and formatting tools

Installed and tested locally: libtesseract-dev / tesseract-ocr-eng (5.3.4), libleptonica-dev (1.82.0), libopencv-dev (4.6.0). Build via pkg-config tesseract lept opencv4 as needed. Tesseract English LSTM tested for text and word boxes; font attributes unavailable in tested configuration. OpenCV used for image preprocessing and shear experiments. CPU LibTorch 2.7.1 also used for independent word formatting CNN. No Python or CMake. These are experimental dependencies, not finalized distribution requirements. Paddle ONNX model could not load with installed OpenCV; ONNX Runtime acquisition unsuccessful, deferred. Review third-party licensing before distribution.

## Optional preprocessing experiment utility

ImageMagick 6.9.12-98 Q16 installed via sudo apt install imagemagick (Test83). Used convert/identify and Tesseract CLI for Tests84–90 only. Not a RasterScribe build or runtime dependency. The C++ predictor uses existing OpenCV/Tesseract dependencies for the opt-in scale and blacklist settings. ImageMagick control differs slightly from the C++ mask/API; do not assume pixel equivalence.

## Runtime, training and release policy (2026-12-03)

- Runtime and training are independent deliverables and build targets. Runtime consumes versioned exported models; it must not require training frameworks, datasets, review GUI, compilers or training utilities. Shared dependency-neutral code is permitted. Keep the existing repository layout until the experimental baseline is stable.
- Normal operation is a standalone command-line converter producing UTF-8 SRT from bitmap subtitles. No end-user GUI is planned. The review GUI is training-only. Preserve exact visible characters, punctuation, spacing, line breaks, mixed/partial-word italics and timing within SRT limitations; no linguistic or typographic normalization.
- Subtitle Edit integration is a long-term goal: a documented CLI and potentially a bitmap recognition interface. Native integration is not implemented or guaranteed by its maintainers.
- Initial public release requires tested native Windows x64 AND Linux Mint Cinnamon x64 runtime packages. Windows is release-blocking. Other Linux distributions are untested until verified; test as time/resources permit. Exact supported OS versions to be determined by testing. macOS and ARM are optional future targets.
- Provide downloadable portable archives (e.g. Windows ZIP and Linux tar.gz) with private application libraries, trained models, configuration and license notices. Resolve resources relative to executable, not working directory. No separately installed OCR software, training dependencies, mandatory GPU, network access, automatic downloads or administrator/root privileges. Avoid system OCR/model/config overrides; use controlled library loading. Fundamental OS libraries/kernel remain platform prerequisites.
- Test clean offline systems, conflicting installed OCR libraries, unrelated working directories, Unicode/space paths, read-only installation and unprivileged execution. Compare cross-platform SRT results; do not claim identical output or compatibility until verified. Audit redistribution rights and licenses. Automated native builds are desirable; compiler/runtime choices remain open.

These are agreed requirements, not implemented packaging or verified Windows support.
