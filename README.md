# RasterScribe

Verbatim subtitle OCR. Nothing added. Nothing rewritten.

RasterScribe is a C++ neural network OCR project for converting VobSub (IDX/SUB) and PGS (SUP) bitmap subtitles, including tracks in MKV containers, to UTF-8 SRT, preserving visible text, italics, spacing, line breaks and source timing as far as the source and output format permit.

The primary goal is accurate recognition of real-world subtitles, particularly low-resolution DVD rasterization. Training will combine synthetic labeled examples with human-verified real examples. Accuracy takes priority over speed.

RasterScribe does not perform audio recognition, translation, language correction or missing subtitle reconstruction.

## Development status

Initial bitmap decoder and synthetic generator milestones complete; initial CNN glyph learning and interrupted training continuation demonstrated. No full-track OCR implementation yet. The C++ decoder uses FFmpeg libraries and supports timed cues and optional native RGBA PAM export. The goal is a complete recognition and training pipeline, followed by measured improvements on unseen real subtitles.

C++ and handwritten GNU Makefiles only; no CMake or Python. Linux and Windows are target platforms.

- [Design and pipeline](DESIGN.md)
- [Dependency inventory](DEPENDENCIES.md)
- [License](LICENSE) — 0BSD

Simplicity wherever possible.

## Decoder probe

Build with `make` (C++17 and FFmpeg development libraries required). Run `./rsdecode [--track N] [--analyzeduration us] [--probesize bytes] [--export directory] input`. Multiple tracks are listed when no selection is supplied; track numbers are one-based. Export requires a new directory with an existing parent. Progress and warnings go to stderr. This is a development tool, not an SRT converter yet.

## Synthetic generator

Build with `make rsgen` (FreeType and Fontconfig development libraries required). From the project directory run `./rsgen output_directory count seed [utf8_text_file]`. The output directory must be new. Edit `fonts.exclude` to exclude exact font family names. Outputs are native-size RGBA PAM images, `labels.tsv`, `fonts.tsv` and `glyphs.tsv`. Supports SD/HD VobSub and PGS-style rendering, one to three lines, multilingual text, genuine/synthetic italics and isolated music notes. Keep generated data local.

## Initial trainer

Build `make rstrain` with CPU LibTorch (see dependencies). Run `./rstrain dataset run_directory [epochs [batch_size [max_training_glyphs [seed [autosave_seconds [glyph|line]]]]]]`. Repeat the dataset and run directory to resume an interrupted run. Recognition merges common typographic dash/minus variants into ASCII hyphen and typographic apostrophe variants into ASCII apostrophe; original codepoints remain in source labels and error reports. Build `make rsdiag` and run `./rsdiag dataset run_directory epoch` to summarize character confusions by font, pixel size and formatting. Keep datasets, checkpoints and model experiments local. Synthetic glyph learning, checkpoint fallback, periodic autosave and mid-epoch continuation verified. Line-relative mode reached 94.18% character and 97.98% peak italic accuracy on synthetic validation (different epochs); real segmentation and SRT recognition remain pending.
