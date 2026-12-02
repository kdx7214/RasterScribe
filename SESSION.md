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

New commits: rsnormalize.h 00fc5e094ac1feebc72178f100b5333a372c1859; rstrain normalized classes/failure schema f5533a6479d4fef7bb37812f8860f5ad561d53b0; rsdiag utility 74019c6bcc2f85afeba6da422158f3db576aeaa7; Makefile target db3cb88176abf49b7c110a2a28a7188dc0c0ee1b and clean target a0e4fb6e981b571deddd4af03ee889b15e6c14a7; legacy report support 075509b8fcc15f195e063ef7aaf75fdc9bb6fdd3; README/DESIGN updates f3bc5777f5c80fb725ac015d338a3ac0a76ebbcf and ad6dcec50426d1bc496da839a72a52db2403d1ee. Final Makefile clean-target fix 444cb34bf8ce970e7ced58d6cb83d361d2b680b8; normalized class-index lookup fix faed1cbb5e192d12913b3a972283a76c4c5e5e96. These source changes were subsequently compiled and tested locally.

## Verified trainer and line-relative experiment (2026-12-02)

Checkpoint fallback on a copied run, interrupted/resumed versus uninterrupted epoch metrics (50 epochs), periodic autosave, and completed-run rejection passed locally. Exact tensor equivalence and power-loss durability were not tested. Current CLI: `./rstrain dataset run_directory [epochs [batch_size [max_training_glyphs [seed [autosave_seconds [glyph|line]]]]]]`. Defaults 10,32,all,42,300,glyph. State records settings and progress; older state formats supported where configuration matches.

synthetic_08: 1000 images, 18613 labeled glyphs, 14800 train / 3813 validation, image-level split. Run08 raw classes peak character 91.3716%, italic 98.0068%. Run09 normalized 131 classes peak character 91.9748% (epoch20), italic 97.9544%. Run10 same split and CNN, line-relative preprocessing, peak character 94.1778% (epoch15), italic 97.9806% (epoch14); epoch15 italic 97.6659%. Character errors 306 to 222. Case and apostrophe/comma confusions substantially reduced. Keep run10/model_15.pt as leading candidate, retain earlier models. No independent font holdout; subsequent qualitative real OCR tests are documented below.

Line mode uses shared scale and vertical placement from line glyph bounds, tight horizontal crops, and foreground pixel projection when downsampling to preserve thin strokes. Original glyph mode retained. Changes include crop margins as well as geometry, so improvement cannot be attributed solely to relative scale. Commits 5268ad6c6a02036b7d8b587bfaed9b9ebc5e213f, 9ed37a691041300c0f8951ab4a8137505e84a466, 1595df59413f0435130941dd073e907cbdb0ed51, 83f1cf272856e88e64fab728e28a9da884b1fc35. Initial empty glyph failure resolved sufficiently for run10 to complete.

Font52 identified as D050000L dingbats; exact family confirmed by fc-scan and excluded in af21847f43dda406cf9c543fe1464ccba47723f7. Existing datasets/models unchanged; verify exclusion on next generation. Keep Nimbus Sans, Courier New and Impact. Do not retrain solely for this exclusion now.


## First real bitmap OCR and adaptive spacing (2026-12-02)

Standalone inference implemented in rsrecognize.cpp using shared rsnet.h (same CNN architecture and saved weights). Commits 1be28408fb33e8f03aed34fa05053c1c3bb9ac0d, 550e12dc023fe60b5352d4e33650fb164fc8f789, c9c79a0856f56aecb1c2ef5e8cd66c9e00a06e51, 1bdaa7681ae3368883e29659542fc5003ba9b00b. Local build and validation passed:
```
make rsrecognize
./rsrecognize experiments/run_10/model_15.pt experiments/run_10/config.txt experiments/synthetic_08
```
3813 validation glyphs, character 94.1778%, italic 97.6659%, both 92.2109%, matching trainer epoch15. Model/config/split remain local. No new training since run10.

Real-image modes: --images (vertical projection), --gaps (projection plus per-glyph x,width,gap,italic and line height/threshold diagnostics), --components (8-connected bright foreground components, detached upper-mark attachment heuristic, center-x ordering, isolated component pixels before normalization). All use horizontal row projection with small gap bridging for lines, alpha>0 and luminance>=64, model-selected preprocessing, UTF-8 text with predicted italic tags. No language correction. Commits 4d64289b07776c4298332967bf368f0bb5ee67c4, d1983845ee5225b7a7823bc6715ae1ce6a770863, 3bfb8d16f4db44e22966452512feedfeb06e20ac, 1e63044677ffe223b98a982ea2be715dd5014fb8, ee728475dab00a312fa8cf45ffd6b345f2193fd5. All tested locally. Shared trainer refactor not separately rebuilt/tested yet.

Regression command:
```
for format in vobsub vobsub_hd pgs; do
    ./rsrecognize experiments/run_10/model_15.pt experiments/run_10/config.txt --components experiments/$format/export/cue_{1..10}_rect_0.pam
done
```
30 real bitmaps from Constantine SD, Haven HD VobSub, Supernatural PGS. Readable text across all three; no quantitative real accuracy claim (not fully human verified). SD first two sound descriptions and cue6 name/narration appear correct. Component mode recovered John (brackets instead of parentheses) and forget where projection merged glyphs. Adaptive spacing preserved observed SD spacing and substantially improved HD/PGS. Initial threshold 20% line height overinserted spaces; 40% fixed SD but omitted HD spaces. Current threshold per line = ceil(max(2,2.5*median positive gap,0.18*line height)), fallback max(2,ceil(0.4*height)) for fewer than four positive gaps. SD observed character gaps 3–5px, word gaps 11–13px, height20; HD height57, character gaps1–9, word gaps16–26; PGS height55–56, character gaps1–10, word gaps15–31 (approximate from projection diagnostics). Remaining missing spaces, punctuation errors, I/l/1 and O/o/0, merged glyphs, fragmented italic transitions. Parentheses absent from current generator alphabet; verify class inventory before expanding. Current diagnostic --gaps uses projection not components. No SRT or full-track recognition yet. No verified real transcripts committed; preserve local test images and baseline outputs.

Design requirement requested by user: analyze each subtitle file/track independently, allowing variations within tracks. Current geometry and spacing recomputed per bitmap/line, no track-wide adaptation yet. Future track-level recurring glyph evidence may assist visual recognition, never dictionary correction or forced uniform formatting. User requests more font-size variation in synthetic files; current generator SD18–32px, HD/PGS36–72px; consider broader sizes, within-cue variation, character/word spacing and DVD pixel proportions. These are proposed, not implemented.

Next actions (supersede earlier next-action sections):
1. Preserve run10 model_15.pt, config.txt, split.tsv, synthetic_08 and real 30-image baseline locally. Capture current outputs before modifying recognition; do not commit media, subtitle text, datasets or experimental weights.
2. Implement deliberate retraining initialization from retained model in a NEW run, distinct from interrupted-run resume. Address vocabulary expansion explicitly: match old/new character head rows by normalized Unicode codepoint, initialize new rows, preserve shared features and italic head, verify mapping; optimizer policy explicit. No implementation yet.
3. Expand generator alphabet (parentheses and other agreed supported punctuation), target I/l/1, O/o/0, colon/apostrophe and italic confusions; increase font size/spacing variation, verify D050000L exclusion. Proposed next dataset 10,000 images, not yet generated or fixed requirement. Mix targeted and general examples. Retain independent validation, ideally font/title holdouts. Compare baseline and new model on same real examples plus unseen tracks. No automatic promotion.
4. Continue segmentation/spacing/italic improvements based on measured failures; then full-track SRT with original timing, human corrections and RSI. No language correction, audio or missing-caption reconstruction. C++17, GNU Make, no Python/CMake. CPU LibTorch sufficient for now.

Known limitations: component merging heuristic can misattach marks, touching glyphs remain unresolved, line projection can split/merge lines, bright foreground assumption, spacing heuristic may fail short/italic lines, no confidence rejection, no real quantitative benchmark, no stable vocabulary/retraining support yet. Keep scope simple. User is pleased with first real OCR and wants to continue.

## Character ambiguity: inherent OCR limitation

User emphasizes that every subtitle OCR model they have used sometimes fails on ambiguous characters. Distinguish learnable visual confusions, ambiguity resolvable by recurring visual evidence within a track, and intrinsically indistinguishable raster glyphs. Targeted training should reduce avoidable errors, not promise perfect recognition. Preserve uncertainty for human review where possible; confidence alone is not proof of correctness. Do not use dictionary or language correction to conceal ambiguity. Evaluate against verified ground truth and comparable OCR engines; residual ambiguity is expected, not automatically a reason for more training. Future uncertainty reporting and track adaptation are proposals, not implemented features.

### Punctuation fidelity
Preserve the observed number of consecutive periods, including two-dot sequences commonly used in video subtitles. Do not automatically expand, collapse, or normalize repeated periods into an ellipsis or vice versa. Include varied dot counts and spacing in synthetic training and segmentation tests. The review editor must avoid automatic punctuation substitution. A single ellipsis glyph and three periods may be visually indistinguishable; preserve uncertainty rather than claim exact source encoding.


## 2026-12-02 continuation checkpoint

- Deliberate initialization: rstrain accepts trailing --init model.pt config.txt with all positional settings supplied. Shared Unicode character rows and other parameters copied, new rows initialized, fresh optimizer, initialization.txt provenance. Run 11 and interrupted/resumed run 12 tested; exact tensor equivalence not tested. Preserve run_10/model_15.pt reference and run_12/model_7.pt candidate.
- rsgen optional alphabet expanded to 147 normalized classes (16 new punctuation/currency classes). synthetic_09 seed43 1000 images, run13 initialized from run10, peak epoch4 character 94.6791%, italic 97.0439%. rsdiag now reports validation-normalized character and italic errors by base font. No legitimate fonts excluded on small error samples.
- synthetic_10 seed44 2000 images: SD sizes 14–40, HD/PGS 24–100, targeted ambiguity and punctuation samples. Training failed on sample_427 hyphen U+002D, index7, 6x1, zero alpha pixels. rsfontdiag dataset mode verified exactly one empty glyph among 33313. Generator now rejects samples with empty line-normalized glyphs before writing, including non-space zero-size glyphs. synthetic_11 seed44 2000 images, 33478 glyphs, zero empty. Rejection counts not yet reported; rendering itself not repaired.
- Run15 initialized from run13/model_4.pt, 26786 training /6692 validation, 147 classes. Epoch5 char95.801%, italic97.8631%; epoch8 char96.2493%, italic97.2504%; epoch10 char95.4423%, italic97.6987%. Different datasets prevent direct synthetic accuracy comparisons. Preserve epochs5 and8. baseline_01 run10, baseline_02 run12 epoch7, baseline_03 run15 epoch8, first ten cues each format. Run15 epoch8 improved PGS (BILLIE, continuous italics), regressed HD VobSub (l->I), mixed SD. HD epoch1 and5 substantially better than8 and10; epoch5 best qualitatively among tested. No model promotion. Real reference text not yet verified.
- rsfontdiag --raster directory measures visible RGBA palette, foreground density, partial alpha, intermediate luminance, 4-neighbor boundary fraction, vertical foreground row-run heights. Pixel-weighted statistics, row runs not necessarily lines, boundary fraction not direct stroke width. Tests13–14 passed. Real original SD boundary91.66%, HD34.71%, PGS25.04%; synthetic_11 separated profiles SD52.52%, HD24.67%, PGS24.53%. Mid-luminance real SD0 HD13.84 PGS14.99%; synthetic SD9.80 HD4.36 PGS12.10%. Synthetic profile links in experiments/raster_profiles. Direct FreeType metric collection and resampling experiments still pending.
- collect_rasters.sh source_directory output_directory [episode_limit=5] [language=eng] uses ffprobe subtitle ordinal (including nonbitmap tracks), rsdecode, rsfontdiag; separate track directories with source.txt, export, raster.txt, .complete. Skips completed and preserves incomplete dirs. Tested on Linux. Untagged tracks skipped unless all. First N matching episodes in lexical order. Local corpus only, no media or extracted subtitles in Git.
- Real corpus experiments/real_corpus: Constantine Season1 E01–05 (3808 images, boundary mean91.612%, range91.55–91.68, 2 colors, no intermediate luminance or partial alpha); Supernatural Season13 E01–05 (3109 images, boundary mean25.062%, range24.95–25.13, 291–292 colors, mean mid14.978%, alpha14.63%); Haven Season5 E01–05 (4281 images, boundary mean65.33%, range65.09–65.43, 2 colors, no mid or partial alpha). Total15 tracks 11198 images. Haven S5 differs from original HD sample; check row heights and source resolution before labeling SD/HD. Source directories /mnt/disk3/Series/Constantine (2014)/Season 1, /mnt/disk3/Series/Supernatural (2005)/Season 13, /mnt/disk3/Series/Haven (2010)/Season 5. User notes Supernatural 15 seasons from one Blu-ray set, Haven seasons1–5 available. More shows later; reserve independent titles for validation.
- Next: compare Haven seasons (including original HD source if identifiable), collect diverse shows later; extend raster/FreeType diagnostics, controlled rescaling, fractional placement, hinting, palette/threshold variation and spacing, preserve label geometry and visibility. Train controlled comparisons from same checkpoint; avoid tuning solely to current shows. Bring forward full-track recognition and optional rsreview GUI for verified exact text, line breaks, spaces, mixed italics, punctuation. Keep development complexity out of production; no font dependency in recognizer, no linguistic correction. User prefers quiet make/git pull and clear output separators.
