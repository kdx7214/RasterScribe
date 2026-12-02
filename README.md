# RasterScribe

Verbatim subtitle OCR. Nothing added. Nothing rewritten.

RasterScribe is a C++ neural network OCR project for converting VobSub (IDX/SUB) and PGS (SUP) bitmap subtitles, including tracks in MKV containers, to UTF-8 SRT, preserving visible text, italics, spacing, line breaks and source timing as far as the source and output format permit.

The primary goal is accurate recognition of real-world subtitles, particularly low-resolution DVD rasterization. Training will combine synthetic labeled examples with human-verified real examples. Accuracy takes priority over speed.

RasterScribe does not perform audio recognition, translation, language correction or missing subtitle reconstruction.

## Development status

Initial bitmap decoder and synthetic generator milestones complete; initial CNN glyph learning and interrupted training continuation demonstrated. Standalone inference and experimental real bitmap OCR demonstrated on SD/HD VobSub and PGS; no full-track OCR or SRT output yet. The C++ decoder uses FFmpeg libraries and supports timed cues and optional native RGBA PAM export. The goal is a complete recognition and training pipeline, followed by measured improvements on unseen real subtitles.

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

Build `make rstrain` with CPU LibTorch (see dependencies). Run `./rstrain dataset run_directory [epochs [batch_size [max_training_glyphs [seed [autosave_seconds [glyph|line]]]]]]`. Repeat the dataset and run directory to resume an interrupted run. Recognition merges common typographic dash/minus variants into ASCII hyphen and typographic apostrophe variants into ASCII apostrophe; original codepoints remain in source labels and error reports. Build `make rsdiag` and run `./rsdiag dataset run_directory epoch` to summarize character confusions by font, pixel size and formatting. Keep datasets, checkpoints and model experiments local. Synthetic glyph learning, checkpoint fallback, periodic autosave and mid-epoch continuation verified. Line-relative mode reached 94.18% character and 97.98% peak italic accuracy on synthetic validation (different epochs); experimental real segmentation is working; full-track SRT output remains pending.

## Experimental recognition

Build `make rsrecognize`. Run `./rsrecognize model.pt config.txt dataset` to reproduce saved-run synthetic validation, or `./rsrecognize model.pt config.txt --components image.pam ...` for experimental real bitmap OCR with italic tags. `--images` uses projection segmentation; `--gaps` adds projection-based spacing diagnostics. Word spacing is estimated independently per line. Tested on 30 real subtitle images across SD/HD VobSub and PGS; real accuracy not yet quantified. No SRT output or language correction.

## Human review (training only)

Build `make rsreview` with Qt6Widgets. Generate a new queue using the existing component recognizer:

```sh
./rsrecognize experiments/run_10/model_15.pt experiments/run_10/config.txt --review experiments/review_01 experiments/vobsub/export/cue_{1..10}_rect_0.pam
./rsreview experiments/review_01
```

Use a new queue directory for generation; reopen an existing queue to proofread again. The GUI opens at the first entry, displays the original bitmap and existing correction (or initial OCR), supports bitmap zoom, visual Ctrl+I and direct HTML italic tags, and saves with Ctrl+S before advancing one entry. Saving the last entry closes the program. Click entries to revisit. Both editors use DejaVu Sans Mono 14pt to distinguish ambiguous characters. Unsaved changes require discard confirmation. Original OCR remains unchanged; atomic verified text files are separate. Keep queues local. Queue entries are individual rectangles, not assembled timed cues; glyph extraction and real-data training are pending.

## Local bitmap subtitle inventory and raster survey

Run `bash scan_bitmap_subs.sh /mnt/disk3` to recursively discover bitmap subtitle tracks without extracting images. The persistent local candidate list is **`experiments/bitmap_inventory.tsv`**; probe errors are appended to `experiments/bitmap_inventory.tsv.errors`. An optional second argument selects another inventory filename. Columns: path, one-based subtitle track ordinal, FFmpeg stream index, codec, language, width, height, title. Unknown dimensions/languages are possible. A completed scan replaces the inventory; interrupted scans do not resume. Keep the inventory and extracted data local, not in Git.

Run `bash collect_rasters.sh source_directory output_directory [episode_limit] [language]` to collect full episode tracks (defaults: five episodes, eng; use all for all languages). Each track has source.txt, export/, raster.txt and a .complete marker. Build `make rsfontdiag`; run `./rsfontdiag --raster export_directory` for raster statistics. The decoder also accepts `--max-cues N` for consecutive opening-cue surveys; VobSub and PGS limited extraction tested. Full-track decoding remains the default.

Run `bash survey_rasters.sh experiments/bitmap_inventory.tsv experiments/raster_survey_02 50` for a bounded title/category survey with frozen selection and per-track completion markers. The revised balanced selection has not yet been tested. `rsfontdiag --raster` also reports alpha/luminance bins, threshold densities and horizontal/vertical foreground runs. `RS_SD_THRESHOLD` optionally changes SD rendering threshold (32–255, default128); attempts.tsv and render_settings.txt record generation provenance. Threshold experiments are paused in favor of verified real data.
