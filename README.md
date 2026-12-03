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

## Quick start (current development workflow)

On Linux, install the development dependencies listed in [DEPENDENCIES.md](DEPENDENCIES.md), including CPU LibTorch for training and recognition. Qt6 is needed only for the optional review application.

```sh
make -s rsdecode rsgen rstrain rsrecognize rsdiag
make -s rsreview
mkdir -p experiments
```

The intended final recognition pipeline is bitmap subtitle input -> decoding -> recognition -> timed UTF-8 SRT. Full-track recognition and SRT writing are not implemented yet. The following working development workflow exports images, trains or loads a model, recognizes images, and optionally reviews the results. Run commands from the repository root; use fresh output directories.

```sh
./rsdecode --track 1 --max-cues 10 --export experiments/example_export input.mkv
./rsgen experiments/example_synthetic 1000 42
./rstrain experiments/example_synthetic experiments/example_run 10 32 0 42 300 line
./rsrecognize experiments/example_run/final.pt experiments/example_run/config.txt --components experiments/example_export/*.pam
```

Replace input.mkv and the track number with your own source and selected subtitle track. The example training run is a starting experiment, not a recommended production model or an accuracy guarantee. Existing compatible model/config pairs can be used instead of training a new model.

## Decoder probe

Build with `make` (C++17 and FFmpeg development libraries required). Run `./rsdecode [--track N] [--analyzeduration us] [--probesize bytes] [--export directory] input`. Multiple tracks are listed when no selection is supplied; track numbers are one-based. Export requires a new directory with an existing parent. Progress and warnings go to stderr. This is a development tool, not an SRT converter yet.

## Synthetic generator

Build with `make rsgen` (FreeType and Fontconfig development libraries required). From the project directory run `./rsgen output_directory count seed [utf8_text_file]`. The output directory must be new. Edit `fonts.exclude` to exclude exact font family names. Outputs are native-size RGBA PAM images, `labels.tsv`, `fonts.tsv` and `glyphs.tsv`. Supports SD/HD VobSub and PGS-style rendering, one to three lines, multilingual text, genuine/synthetic italics and isolated music notes. Keep generated data local.

## Initial trainer

Build `make rstrain` with CPU LibTorch (see dependencies). Run `./rstrain dataset run_directory [epochs [batch_size [max_training_glyphs [seed [autosave_seconds [glyph|line]]]]]]`. Repeat the dataset and run directory to resume an interrupted run. Recognition merges common typographic dash/minus variants into ASCII hyphen and typographic apostrophe variants into ASCII apostrophe; original codepoints remain in source labels and error reports. Build `make rsdiag` and run `./rsdiag dataset run_directory epoch` to summarize character confusions by font, pixel size and formatting. Keep datasets, checkpoints and model experiments local. Synthetic glyph learning, checkpoint fallback, periodic autosave and mid-epoch continuation verified. Line-relative mode reached 94.18% character and 97.98% peak italic accuracy on synthetic validation (different epochs); experimental real segmentation is working; full-track SRT output remains pending.

### Training basics

- Generate a reproducible labeled dataset with rsgen; retain its manifests and font inventory.
- Train in a new run directory. Epochs are complete passes through the training subset; batch size controls glyphs per optimizer step. A maximum training glyph count of 0 uses all training glyphs. Seed controls deterministic selection/order; autosave interval is in seconds. Line mode preserves line-relative glyph geometry.
- Ctrl+C requests a clean checkpoint and exit after the current batch. Repeat the original command to continue the interrupted run. Keep training.state and both checkpoint files.
- Inspect epoch_N.txt, failures_N.tsv and model_N.pt. For example:

```sh
./rsdiag experiments/example_synthetic experiments/example_run 10
```

- To deliberately initialize a new run from a compatible retained model, rather than resume an interrupted run:

```sh
./rstrain experiments/example_synthetic experiments/example_retrain 10 32 0 42 300 line --init experiments/example_run/final.pt experiments/example_run/config.txt
```

Initialization copies compatible shared parameters and matching character classes, with a fresh optimizer. Preserve prior models and evaluate on independent data; synthetic validation alone does not establish real subtitle accuracy. Real verified glyph ingestion is under development.

## Experimental recognition

Build `make rsrecognize`. Run `./rsrecognize model.pt config.txt dataset` to reproduce saved-run synthetic validation, or `./rsrecognize model.pt config.txt --components image.pam ...` for experimental real bitmap OCR with italic tags. `--images` uses projection segmentation; `--gaps` adds projection-based spacing diagnostics. Word spacing is estimated independently per line. Tested on 30 real subtitle images across SD/HD VobSub and PGS; real accuracy not yet quantified. No SRT output or language correction.

## Human review (training only)

Build `make rsreview` with Qt6Widgets. Generate a new queue using the existing component recognizer:

```sh
./rsrecognize experiments/run_10/model_15.pt experiments/run_10/config.txt --review experiments/review_01 experiments/vobsub/export/cue_{1..10}_rect_0.pam
./rsreview experiments/review_01
```

Use a new queue directory for generation; reopen an existing queue to proofread again. The GUI opens at the first entry, displays the original bitmap and existing correction (or initial OCR), supports bitmap zoom, visual Ctrl+I and direct HTML italic tags, and saves with Ctrl+S before advancing one entry. Saving the last entry closes the program. Click entries to revisit. Both editors use DejaVu Sans Mono 14pt to distinguish ambiguous characters. Unsaved changes require discard confirmation. Original OCR remains unchanged; atomic verified text files are separate. Keep queues local. Queue entries are individual rectangles, not assembled timed cues; glyph extraction and real-data training are pending.

### Review an exported collection

```sh
./rsrecognize experiments/example_run/final.pt experiments/example_run/config.txt --review experiments/example_review experiments/example_export/*.pam
./rsreview experiments/example_review
```

The queue preserves the supplied image argument order (shell glob ordering may be lexical rather than numeric). Alternatively launch rsreview without arguments and choose Open review list.

1. Inspect the original bitmap; adjust zoom if necessary.
2. Correct the prefilled recognition text, including exact punctuation, spaces and line breaks. Use Visual mode with Ctrl+I or HTML mode with literal italic tags.
3. Press Save or Ctrl+S even when no correction is needed, but only when satisfied with the transcription. This verifies the entry and advances. The last save exits.
4. Reopen the queue to proofread again from the beginning. Click an entry to revisit it. If uncertain, do not verify it; close or select another entry, discarding unsaved edits if prompted.

Queue files: queue.tsv (ordered IDs and absolute image paths), model.txt (model/config paths and recognition mode), ID.ocr.txt (original OCR), ID.verified.txt (saved corrections), ID.glyphs.tsv and ID.glyphs.bin (predictions, geometry and exact normalized 48x48 byte inputs, in newer queues), and .complete (successful generation). Keep the source images available at their recorded paths. The GUI does not train a model; glyph alignment and real-data ingestion will be separate steps. Never commit private subtitle images, text, generated datasets or experimental weights.

## Local bitmap subtitle inventory and raster survey

Run `bash scan_bitmap_subs.sh /mnt/disk3` to recursively discover bitmap subtitle tracks without extracting images. The persistent local candidate list is **`experiments/bitmap_inventory.tsv`**; probe errors are appended to `experiments/bitmap_inventory.tsv.errors`. An optional second argument selects another inventory filename. Columns: path, one-based subtitle track ordinal, FFmpeg stream index, codec, language, width, height, title. Unknown dimensions/languages are possible. A completed scan replaces the inventory; interrupted scans do not resume. Keep the inventory and extracted data local, not in Git.

Run `bash collect_rasters.sh source_directory output_directory [episode_limit] [language]` to collect full episode tracks (defaults: five episodes, eng; use all for all languages). Each track has source.txt, export/, raster.txt and a .complete marker. Build `make rsfontdiag`; run `./rsfontdiag --raster export_directory` for raster statistics. The decoder also accepts `--max-cues N` for consecutive opening-cue surveys; VobSub and PGS limited extraction tested. Full-track decoding remains the default.

Run `bash survey_rasters.sh experiments/bitmap_inventory.tsv experiments/raster_survey_02 50` for a bounded title/category survey with frozen selection and per-track completion markers. The revised balanced selection has not yet been tested. `rsfontdiag --raster` also reports alpha/luminance bins, threshold densities and horizontal/vertical foreground runs. `RS_SD_THRESHOLD` optionally changes SD rendering threshold (32–255, default128); attempts.tsv and render_settings.txt record generation provenance. Threshold experiments are paused in favor of verified real data.

## Experimental word formatting classifier

Current focus is VobSub (SD, PAL, HD and other resolutions); PGS deferred. Tesseract text recognition and independent italic classification now support experimental full-track SRT output (see latest section). RSReview now supports fit-to-window. rsalign can export conservatively aligned verified glyphs (48x48 raw bytes and labels.tsv); rejected entries are excluded, equal counts do not guarantee correct alignment.

From repository root, using an existing rsgen dataset:

```sh
g++ -std=c++17 -O2 experiments/words.cpp -o experiments/rswords
experiments/rswords experiments/synthetic_11 experiments/words_01
TORCH="$HOME/libraries/libtorch"
g++ -std=c++17 -O2 experiments/wordtrain.cpp -I"$TORCH/include" -I"$TORCH/include/torch/csrc/api/include" -L"$TORCH/lib" -Wl,-rpath,"$TORCH/lib" -ltorch -ltorch_cpu -lc10 -pthread -o experiments/rswordtrain
experiments/rswordtrain experiments/words_01 experiments/word_run_01 10
g++ -std=c++17 -O2 experiments/wordpredict.cpp -I"$TORCH/include" -I"$TORCH/include/torch/csrc/api/include" -L"$TORCH/lib" -Wl,-rpath,"$TORCH/lib" -ltorch -ltorch_cpu -lc10 -pthread $(pkg-config --cflags --libs opencv4 tesseract) -o experiments/rswordpredict
experiments/rswordpredict experiments/word_run_01/best.pt image.pam
```

Use new output directories; examples reference local datasets, not bundled files. Predictor reports OCR word, regular/italic decision and uncalibrated italic score. Mixed words are retained in extraction but not trained yet. No resume for experimental word trainer. See SESSION.md for measured results and current next steps.

### Latest experimental formatting model

The local leading candidate is `experiments/word_run_03/best.pt`, trained for ten epochs on `experiments/words_03` extracted from 50000 synthetic captions (seed47). Best synthetic validation 98.9257%; existing 60-caption VobSub development benchmark 344/344 formatting regions correct. This does not imply perfect OCR text or generalization. Preserve earlier models and evaluate independent titles before promotion. The model is not bundled or integrated into the main OCR pipeline. Use the predictor command above with the new model path. See SESSION.md for details.

### Real review and OCR configuration (Tests 77–96)

The word predictor supports `--review new_directory image.pam ...` after the model path, producing RSReview-compatible queues without glyph metadata. Optional environment variables RS_OCR_SCALE=2 (default 3; only images shorter than 60 pixels) and RS_OCR_BLACKLIST='|' (default empty) select the leading experimental text configuration. Model and settings are recorded in model.txt. No ImageMagick runtime dependency. On review_06, paired original/improved text accuracy was 92/120 vs 100/120, CER 1.69% vs 1.27%, WER 7.35% vs 5.48%. Formatting model unchanged; paired formatting evaluation pending. Review_06 is now designated for real training after correcting entry106; fresh held-out evaluation is required. See SESSION.md.

### Real-data fine-tuning (Test 105)

The leading experimental formatting model is now local word_run_04/best.pt (epoch4), initialized from run03 with fresh Adam at .0001. Extract verified real word crops with experiments/rsrealwords review_directory new_output_directory (compile realwords.cpp with C++17 and pkg-config opencv4 tesseract). Current extractor uses scale2 and vertical-bar blacklist, exact line/word text agreement and verified formatting; mixed words skipped. Fine-tune with rswordtrain words_directory new_run_directory epochs --finetune model.pt original_split.tsv real_words_directory. Original synthetic validation split checked; each epoch uses all real samples and four times as many randomly selected synthetic training samples. Run04 used556 real samples and five epochs. Synthetic validation98.9629%; paired real evaluation showed six corrected formatting decisions and no observed regressions, three corrections on nonoverlapping images. Preserve run03. See SESSION.md for limitations and next steps.

### First working full-track SRT pipeline (Test 116)

Run04 is the playback baseline. Build rsdecode with make and rswordpredict using the compilation command above. With a confirmed VobSub track ordinal N:

```sh
./rsdecode --track N --export experiments/playback_01 input.mkv
RS_OCR_SCALE=2 RS_OCR_BLACKLIST='|' RS_OCR_LINES=0 experiments/rswordpredict experiments/word_run_04/best.pt --srt experiments/playback_01 experiments/playback_01.srt
```

Use new export and output paths. The SRT mode consumes cues.tsv, preserves decoded timing to millisecond precision, and writes word-level italics. Multiple rectangles per cue are currently rejected; empty recognition gets an explicit placeholder. PGS remains deferred. Test116 processed 1029 PAL VobSub cues in 8.755s recognition time on CPU, with one empty cue and zero decoder/timing/export errors. Full episode playback found zero observed formatting or introduced timing errors, 36 reported text-error incidents. This is not exhaustive accuracy measurement. See SESSION.md. Block OCR remains default; optional line segmentation and simulated hybrid fallback are not adopted for playback.

### Second full-episode playback (Test 119)

Unchanged Run04 baseline processed Haven S04E05 (NTSC720x480 VobSub) in 6.563s for 731 cues, nine empty, zero decoder/timing/export errors. Full playback found one confirmed false-positive italic word (a), no confirmed introduced timing errors and one unresolved original-track visibility discrepancy. Combined with Test116:1760 cues in15.318s recognition time, ten empty and one observed formatting error. Informal playback assessment, not exhaustive accuracy measurement. Use distinct export/SRT paths for each source to avoid stale outputs. See SESSION.md for error categories and next experiments.

### Third playback and resumable training review (Tests 121–125)

Battlestar Galactica (1978) S01E16 yielded 817 NTSC VobSub cues in 7.985s recognition wall time, one empty, two observed formatting errors, no reported timing errors. Combined three-episode baseline: 2577 cues, 23.303s recognition, 11 empty, three observed formatting errors. Informal playback, not exhaustive accuracy. Preserve Run04 and benchmark titles.

New text-training direction: real verified and synthetic line-level samples, initially investigate Tesseract LSTM fine-tuning. Independent word formatting model remains unchanged. Preserve original raster and verified text.

From repository root:

```sh
make -s rsreview
bash prepare_training.sh --plan
time bash prepare_training.sh
./rsreview
```

The local inventory, decoder, compiled experiments/rswordpredict and word_run_04/best.pt are required. The selected 50 productions supply 80 videos and target 1000 captions in ten queues. Full-track PAM exports and generated review data remain local. Parameterless RSReview reads review_queues.txt beside the executable, resumes first unverified caption, displays aggregate progress and advances between queues. Explicit queue argument still supported. Existing queue list is preserved by preparation; inspect experiments/training_batch_01/queues.txt if necessary. Completed extraction/queue directories are reused; incomplete ones require inspection. Test122 compile and Test124 selection passed; Test125 extraction and managed review runtime pending. See SESSION.md for limitations and next steps.

### Training batch ready (Tests 126–137)

The first real text-training batch is now generated and structurally validated: 80 sources, 10 queues of 100 captions, 1000 distinct existing PAM paths, exact sample/queue agreement, zero reported decode/timing/export errors, 7.4G local disk usage. Good Eats was replaced by Fringe after seven empty candidate tracks; FFprobe independently found no readable packets in the tested Good Eats episode. Sampling now reads field 10 of rect manifest rows (filename, not field 9 height), validates cached sample counts, uniqueness and existence, and preserves invalid manifests. Successful decoding has a separate .decoded marker; .complete denotes successful sampling. The first 21 raster exports were recovered without redecoding. Run136 took 10m21.325s. Run04 remains the prepopulation baseline.

Run `make -s rsreview && ./rsreview` to test managed resume using the installed local review_queues.txt. Test138 is pending: save first three captions, close, reopen without arguments, verify resume at caption4 and aggregate progress. Automatic transition and explicit reopening still need testing. Before substantial review, validate recognizer-independent line extraction and Tesseract LSTM fine-tuning on existing verified data; include synthetic and real training samples. Path uniqueness is not pixel uniqueness; previous review overlap remains unchecked. See SESSION.md for current checkpoint.

## Runtime, training and release policy (2026-12-03)

- Runtime and training are independent deliverables and build targets. Runtime consumes versioned exported models; it must not require training frameworks, datasets, review GUI, compilers or training utilities. Shared dependency-neutral code is permitted. Keep the existing repository layout until the experimental baseline is stable.
- Normal operation is a standalone command-line converter producing UTF-8 SRT from bitmap subtitles. No end-user GUI is planned. The review GUI is training-only. Preserve exact visible characters, punctuation, spacing, line breaks, mixed/partial-word italics and timing within SRT limitations; no linguistic or typographic normalization.
- Subtitle Edit integration is a long-term goal: a documented CLI and potentially a bitmap recognition interface. Native integration is not implemented or guaranteed by its maintainers.
- Initial public release requires tested native Windows x64 AND Linux Mint Cinnamon x64 runtime packages. Windows is release-blocking. Other Linux distributions are untested until verified; test as time/resources permit. Exact supported OS versions to be determined by testing. macOS and ARM are optional future targets.
- Provide downloadable portable archives (e.g. Windows ZIP and Linux tar.gz) with private application libraries, trained models, configuration and license notices. Resolve resources relative to executable, not working directory. No separately installed OCR software, training dependencies, mandatory GPU, network access, automatic downloads or administrator/root privileges. Avoid system OCR/model/config overrides; use controlled library loading. Fundamental OS libraries/kernel remain platform prerequisites.
- Test clean offline systems, conflicting installed OCR libraries, unrelated working directories, Unicode/space paths, read-only installation and unprivileged execution. Compare cross-platform SRT results; do not claim identical output or compatibility until verified. Audit redistribution rights and licenses. Automated native builds are desirable; compiler/runtime choices remain open.

These are agreed requirements, not implemented packaging or verified Windows support.
