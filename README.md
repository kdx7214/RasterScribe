# RasterScribe

Verbatim subtitle OCR. Nothing added. Nothing rewritten.

RasterScribe is a C++ neural network OCR project for converting VobSub (IDX/SUB) and PGS (SUP) bitmap subtitles, including tracks in MKV containers, to UTF-8 SRT, preserving visible text, italics, spacing, line breaks and source timing as far as the source and output format permit.

The primary goal is accurate recognition of real-world subtitles, particularly low-resolution DVD rasterization. Training will combine synthetic labeled examples with human-verified real examples. Accuracy takes priority over speed.

RasterScribe does not perform audio recognition, translation, language correction or missing subtitle reconstruction.

## Development status

Initial bitmap decoder milestone complete; no working OCR implementation yet. The C++ decoder uses FFmpeg libraries and supports timed cues and optional native RGBA PAM export. The goal is a complete recognition and training pipeline, followed by measured improvements on unseen real subtitles.

C++ and handwritten GNU Makefiles only; no CMake or Python. Linux and Windows are target platforms.

- [Design and pipeline](DESIGN.md)
- [Dependency inventory](DEPENDENCIES.md)
- [License](LICENSE) — 0BSD

Simplicity wherever possible.

## Decoder probe

Build with `make` (C++17 and FFmpeg development libraries required). Run `./rsdecode [--track N] [--analyzeduration us] [--probesize bytes] [--export directory] input`. Multiple tracks are listed when no selection is supplied; track numbers are one-based. Export requires a new directory with an existing parent. Progress and warnings go to stderr. This is a development tool, not an SRT converter yet.
