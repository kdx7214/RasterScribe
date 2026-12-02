# RasterScribe — session checkpoint, 2026-12-02

## Resume here
Repository https://github.com/kdx7214/RasterScribe, main. Local ~/drive_d/RasterScribe (also /mnt/d/RasterScribe). Documentation updated through commit 64373e93b81acd8b6c9081dafca34f626294f0fa; git pull before continuing. User tests locally; assistant commits directly via connected GitHub. No Python or CMake in project; C++17 and handwritten GNU Make only. Keep simple, no unnecessary abstractions. No generated data or model experiments in git.

## Goal and constraints
Verbatim VobSub/PGS bitmap OCR, including MKV tracks, to UTF-8 SRT with source timing, spacing, line breaks and mixed/partial-word italics. No ASR, missing caption reconstruction, language correction, translation, LLM or dictionary correction. Accuracy before speed; full pipeline before optimization. User has extensive subtitle library and can verify real samples in Subtitle Edit. English/French/German/Spanish/Italian, music notes and diacritics; exact alphabet/CC608 policy open. Linux and Windows targets, macOS portability optional. 0BSD source; no fonts or training images distributed. RSI means error-directed iterative improvement with independent validation, retained models and representative replay.

## Completed foundations
- rsdecode FFmpeg native libraries: standalone IDX/SUB, SUP and MKV, track selection, multiple-track warning, probe options, progress, timed RGBA PAM rectangles and cues.tsv. Tested 728 SD VobSub, 689 HD VobSub, 610 PGS exported cues, no reported errors. 4K video PGS track actually 1080p. Multiple rectangles not specifically validated; no exhaustive pixel comparison planned. Real SRT conversion will be practical test.
- rsgen FreeType/Fontconfig: local dynamic fonts, fonts.exclude exact family exclusions (Standard Symbols PS), seeded random/invented/multilingual/corpus text, music notes, 1–3 lines, genuine/synthetic italics, SD/HD VobSub and PGS profiles. Native RGBA PAM, labels.tsv, fonts.tsv, glyphs.tsv. No font license checks in generator; official training rights responsibility remains. Corpus optional UTF-8 one line/sample. User tested synthetic_07: 100 images, 1886 glyphs, 121 classes, 1068 regular/818 italic. Glyph rows image,text_index,codepoint,italic,line,x,y,w,h; bounds pre-outline, no spaces/newlines.
- rsglyph.h and rsglyph_test: 48x48 aspect-preserving normalized crops, margin, binary foreground alpha nonzero AND luminance >=64. Opacity alone obliterated glyphs with dark borders; original RGBA retained. Revised preview recognizably lowercase g, some neighbor fragments. Dark/inverted palettes unresolved. Real glyph segmentation not implemented.

## Environment
Linux Mint 22.3, Ubuntu 24.04 base, GCC 13.3.0, Make 4.3, pkg-config 1.8.1, FFmpeg 6.1.1, libavformat 60.16.100/libavcodec 60.31.102/libavutil 58.29.100. FreeType pkg-config 26.1.20, Fontconfig 2.15.0. Ryzen 7 9800X3D, 32GB RAM, RX 9070 XT 16GB. CPU LibTorch 2.7.1 C++11 ABI installed ~/libraries/libtorch; rstorch_test passed. Distro ROCm 5.7.1 does not recognize GPU; HeHawk GPU works per user, do not disturb environment. CPU fast enough now. Inference runtime undecided.

## Current trainer
rstrain_smoke.cpp preliminary test, rstrain.cpp actual trainer. CNN conv 1->16->32->64, 3x3 padding1, ReLU/maxpool2, flatten 64*6*6, shared 128 features, separate Unicode and italic logits. Sum cross entropy, Adam .001, seed42, four threads. Dataset-derived vocabulary, 80/20 split by source image, not held-out fonts. Optional training glyph cap, validation unchanged. All normalized glyphs in memory. Deterministic epoch shuffle, no stochastic network layers. Commands:
```
make rstrain
./rstrain experiments/synthetic_07 experiments/run_01 10 32
./rstrain experiments/synthetic_07 experiments/run_02 50 32
./rstrain experiments/synthetic_07 experiments/run_03 500 32
```
Syntax dataset run_directory [epochs [batch_size [max_training_glyphs]]]. Defaults 10,32,all. Resume same dataset and run dir, original settings recovered. Checkpoint a/b alternating, state pointer atomically renamed, previous fallback. Model, optimizer, epoch, next glyph, accumulated loss saved. config.txt fingerprint normalized inputs/labels and mapping, split.tsv membership, per-epoch model_N.pt, epoch_N.txt, failures_N.tsv, final.pt. Ctrl+C/SIGTERM flag, finish batch, save. Fixed 5min autosave plus each epoch. Final model saved then training.state removed. No explicit deliberate retrain initialization yet.

## Verified results
Smoke test: 1582 training, 304 validation, 121 classes; epoch1 loss4.78236 char17.7632% italic75.3289%; epoch10 loss.179064 char66.1184% italic85.5263%; peak italic91.1184% epoch9.
Actual run_02 completed 50 epochs, final.pt and both checkpoints exist, state absent. Generic directory already used error on rerun.
Actual run_03 interruption test (leave interrupted, do NOT finish 500 epochs):
```
timeout --signal=INT 5s ./rstrain experiments/synthetic_07 experiments/run_03 500 32
cat experiments/run_03/training.state
timeout --signal=INT 5s ./rstrain experiments/synthetic_07 experiments/run_03
```
First interruption after epoch24, state dataset absolute path and `checkpoint_b.pt checkpoint_a.pt 500 32 0`. Resume printed starting epoch25 next glyph160 (five batches). Second interruption after epoch50. Peak char70.0658%, italic93.75%; epoch50 loss .000215591. Approx five epochs/sec. Strong likely overfitting, more data rather than more epochs. Not real OCR accuracy. Mid-epoch continuation and repeated interrupt passed; exact numerical equivalence not tested.

## Recognition normalization and diagnostics (2026-12-02)

Committed rsnormalize.h: recognition-only mapping of U+2010–U+2015 and U+2212 to ASCII hyphen-minus; U+2018–U+201B, U+02BC and U+FF07 to ASCII apostrophe. Original source labels and generated images are unchanged. rstrain now builds its character vocabulary and evaluates accuracy on normalized codepoints; failure reports contain original expected, normalized expected, predicted, and italic expected/predicted. Existing run_08 remains a valid old-model baseline and its legacy six-column failure reports are supported by rsdiag.

Added rsdiag.cpp / `make rsdiag`, which joins failure reports with labels.tsv and ranks character confusions overall and by font ID, pixel size, italic state and emboldening. Usage: `./rsdiag dataset run_directory epoch`. It supports both old and new failure-report schemas. It does not yet summarize italic-only errors separately. rsgen continues to retain typographic punctuation in source labels so normalization occurs only in recognition, not at data-generation/source-truth level.

New commits: rsnormalize.h 00fc5e094ac1feebc72178f100b5333a372c1859; rstrain normalized classes/failure schema f5533a6479d4fef7bb37812f8860f5ad561d53b0; rsdiag utility 74019c6bcc2f85afeba6da422158f3db576aeaa7; Makefile target db3cb88176abf49b7c110a2a28a7188dc0c0ee1b and clean target a0e4fb6e981b571deddd4af03ee889b15e6c14a7; legacy report support 075509b8fcc15f195e063ef7aaf75fdc9bb6fdd3; README/DESIGN updates f3bc5777f5c80fb725ac015d338a3ac0a76ebbcf and ad6dcec50426d1bc496da839a72a52db2403d1ee. Final Makefile clean-target fix 444cb34bf8ce970e7ced58d6cb83d361d2b680b8; normalized class-index lookup fix faed1cbb5e192d12913b3a972283a76c4c5e5e96. These source changes have not yet been compiled locally.

## Next actions in order
1. Test fallback on a COPY of run_03, not original: read current checkpoint name from state, corrupt current copy, resume with timed signal, verify fallback reported. Checkpoint state uses dataset path, not run path. Preserve original. Inspect code before testing. Test uninterrupted vs interrupted/resumed numerical equivalence (compare tensors or metrics, not necessarily serialized bytes), and periodic autosave.
2. Fix human-readable training.state to include epoch and next batch/glyph, improve completed vs missing-state error. Expose configurable seed and autosave interval (default five minutes); preserve compatibility or explicitly document migration. Current code fixed seed, threads, interval; state lacks progress text. Atomic rename not power-failure fsync guarantee; Windows untested. Signal handler installed after dataset loading, so interruption during setup not yet covered. Initial config without state can block restart after setup failure. Explicit retrain from retained checkpoint and stable class vocabulary needed for RSI. Do not claim these done.
3. Generate 1000 synthetic images using rsgen and existing experiments/test_corpus.txt, compare same CNN, avoid excessive epochs. Evaluate failures and class coverage. Hold out fonts independently later; real title/track holdout mandatory. Keep prior models. User prefers practical pipeline over architecture tinkering.
4. Real bitmap segmentation, recognition, spacing/line assembly, SRT with italics and source times. Then import verified corrections, targeted retraining, benchmark Subtitle Edit OCR. No missing-caption work.

## Docs and commits
README.md f3bc5777f5c80fb725ac015d338a3ac0a76ebbcf; DESIGN.md ad6dcec50426d1bc496da839a72a52db2403d1ee; DEPENDENCIES.md 64373e93b81acd8b6c9081dafca34f626294f0fa. Trainer be18f13cdf4e934ade16254c03a32230e09b80be, Makefile dce59c4c77847958f8df67170dbb5c83a4bf55d6. Documentation milestone 3 synthetic learning and continuation demonstrated, remaining recovery tests pending. No code changes during documentation update. Read repository source before modifying. Earlier design requirements remain aspirational where implementation differs. This checkpoint is stored in the repository for session handoff.
