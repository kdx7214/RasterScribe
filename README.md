# RasterScribe

Verbatim subtitle OCR. Nothing added. Nothing rewritten.

RasterScribe is a C++ neural network OCR project for converting VobSub (IDX/SUB) and PGS (SUP) bitmap subtitles to UTF-8 SRT, preserving visible text, italics, spacing, line breaks and source timing as far as the source and output format permit.

The primary goal is accurate recognition of real-world subtitles, particularly low-resolution DVD rasterization. Training will combine synthetic labeled examples with human-verified real examples. Accuracy takes priority over speed.

RasterScribe does not perform audio recognition, translation, language correction or missing subtitle reconstruction.

## Development status

Early design stage; no working OCR implementation yet. The goal is a complete recognition and training pipeline, followed by measured improvements on unseen real subtitles.

C++ and handwritten GNU Makefiles only; no CMake or Python. Linux and Windows are target platforms.

- [Design and pipeline](DESIGN.md)
- [Dependency inventory](DEPENDENCIES.md)
- [License](LICENSE) — 0BSD

Simplicity wherever possible.
