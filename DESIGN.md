# RasterScribe design

## Principles

- Simplicity wherever possible.
- Pipeline first, optimization second.
- Real-world results over theoretical performance.
- No complexity without a demonstrated need.

This is a single-person and AI project, not a large team. Use straightforward functions and structs, direct calls, handwritten GNU Makefiles, meaningful checkpoints on main, and focused local tests. Avoid speculative abstractions, elaborate branching, project management frameworks and mandatory CI. Preserve correctness, memory safety and reproducibility.

## Requirements

Recognize visible subtitle text verbatim from VobSub (IDX/SUB) and PGS (SUP), including tracks in MKV containers, producing UTF-8 SRT with source timing, line breaks, spacing and italic spans, including partial words. Do not rewrite, correct, translate, reconstruct missing subtitles or use audio, dictionaries for autocorrection, or LLMs. No GUI required for production recognition; optional RSReview GUI for training and validation. Preserve geometry without horizontal distortion. Support English, French, German, Spanish and Italian, including diacritics, punctuation and music notes; exact character inventory and CC608 compatibility policy remain open. Bitmap evidence cannot always distinguish whitespace types or original indentation; SRT has positioning limitations.

Use C++ for recognition and training, GNU Make with handwritten Makefiles, never CMake or Python. Target Linux and Windows; macOS source portability is desirable but testing is not currently available. Keep runtime lightweight, CPU baseline with optional GPU acceleration. No network, telemetry or accounts required. Publish source, training tools and trained model for unrestricted use, under 0BSD where rights permit; do not distribute fonts, real subtitle samples or generated training images.

## Full pipeline

Recognition: IDX/SUB, SUP or MKV -> decode bitmap, palette, geometry and timestamps -> prepare images without losing visual evidence -> neural recognition of text, italics and spacing -> assemble cues -> UTF-8 SRT.

Training: synthetic labeled examples and human-verified real examples -> train -> evaluate on independent held-out data -> model used by recognition -> select failures and uncertain examples -> human correction and targeted synthetic generation -> retrain.

Both pipelines are first-class deliverables. Build a minimal working end-to-end system before optimizing individual stages. A small CNN is a candidate, not a fixed architecture. Multiple passes or models and track adaptation are options only if measurements justify them.

## Bitmap and synthetic data

Inspect representative real DVD and PGS images early. Preserve native resolution, variable dimensions, palette/alpha, geometry and pixel aspect ratio. DVD subpictures have four pixel indices; simulate native low-resolution rendering, hinting, hard edges, limited antialiasing, quantization, downsampling, pixel alignment, outlines and genuine or synthetic italic slant. Consider bitmap fonts. PGS should retain its available detail.

Discover local fonts dynamically (Fontconfig, DirectWrite, optional Core Text or explicit directories); no hardcoded font names or online license checks. Check glyph coverage and technical metadata. Include serif/sans, varied weights and regular/italic faces. Users are responsible for font usage rights; official training must use appropriately authorized inputs.

Generate reproducible examples on demand with seeds and numeric font IDs. Include natural language, invented names, pronounceable nonsense, random sequences, confusables, technical strings, diacritics and music notes. Randomize italic spans independently, including partial words and across lines. Exact ground truth is essential. Represent recognized text with per-character italic state; geometry and confidence may be retained internally.

## Real-world learning and validation

Use the developer's real subtitle library to inspect rasterization and select examples for review. Import verified corrections, potentially via Subtitle Edit and stable source-cue correspondence. Preserve exact visible text and formatting even when spelling is wrong. Never treat unverified predictions as ground truth. Sample uncertain cases, model disagreements, unfamiliar glyphs and random high-confidence predictions. Use failures to improve both real training data and synthetic generation.

Keep synthetic training, verified real training and held-out real validation separate. Split real validation by title/track to avoid leakage; hold out fonts for synthetic evaluation. Measure character errors, italic accuracy and boundaries, whitespace, complete cue accuracy and confidently wrong predictions. Report DVD and PGS separately. Benchmark against existing bitmap OCR engines (e.g. Subtitle Edit engines), not ASR. Speed is secondary to accuracy.

## Milestones

0. Documentation and local environment.
1. Decode real VobSub and PGS images and inspect rasterization. **Initial milestone complete (2026-12-02).**
2. Generate minimal synthetic labeled examples. **Initial milestone complete (2026-12-02).**
3. Train a minimal model. **Synthetic learning and mid-epoch continuation demonstrated (2026-12-02); remaining recovery tests pending.**
4. Convert a real track to valid SRT, including mixed italics.
5. Import human corrections.
6. Retrain and demonstrate improvement on unseen real subtitles.
7. Benchmark against existing OCR engines.
8. Improve accuracy and prepare public distribution.

Functional success is a complete track conversion; learning success is measurable improvement on unseen real data; competitive success is matching or exceeding existing OCR in text and italic accuracy. Competitive success is a goal, not a guarantee.

## Open implementation decisions

FFmpeg libraries are adopted for decoding. FreeType and Fontconfig are adopted for synthetic generation. LibTorch is adopted for CPU training; HarfBuzz remains a candidate. Choose dependencies after checking suitability, licensing and Make-based builds. Model architecture, inference runtime/export without Python, Windows toolchain, exact alphabet and correction interchange remain open. Subtitle Edit integration beyond manual review is deferred. Maintain DEPENDENCIES.md as dependencies are adopted.

## Decoder implementation

Use one FFmpeg library decoding path for standalone files and containers, without temporary extraction, caching or storage-specific optimization. Automatically select a sole subtitle track; list all subtitle tracks only when multiple exist and no selection is given. Explicit `--track N` uses one-based subtitle numbering. Report language, codec, title, default/forced flags and unsupported formats. Warn whenever multiple tracks exist: supplemental subtitles may not be marked forced. Combining tracks is a human decision.

Expose FFmpeg `--analyzeduration` (microseconds) and `--probesize` (bytes), retaining library defaults when omitted. Report progress on stderr from container timestamps, approximately once per second while reading packets; no monitoring thread.

Use integer microsecond timestamps, VobSub embedded display offsets and PGS subsequent presentation/clear events. Report unresolved timing rather than inventing it. Optional PAM export preserves native rectangle geometry and RGBA colors/alpha, with a TSV manifest; original palette indices are not separately exported. Multiple rectangles are supported in code but not specifically validated. No exhaustive independent pixel comparison is planned; practical validation will come from generated SRT and targeted investigation if problems appear.

## Synthetic generator implementation

`rsgen` uses FreeType and Fontconfig, with exact family exclusions in `fonts.exclude` (required in working directory). Metadata and glyph coverage checks are supplemented by this editable list, not a font verification subsystem. Standard Symbols PS is excluded after observed incorrect Latin mappings. No font license checks are performed by the generator.

Generate seeded UTF-32 text and UTF-8 labels, with random ASCII, multilingual characters, invented syllables, optional external UTF-8 corpus lines and dedicated music-note cases. Corpus lines are loaded into memory; unsupported or over-80-code-point lines are skipped. No automatic correction. Music notes may appear alone or on separate lines. One to three lines, variable alignment and spacing, per-code-point italic masks (including newline positions), genuine matched italic faces or synthetic slant, and random emboldening as visual variation. TSV text escapes newline as literal backslash-n. The manifest columns are image, font_id, pixel_size, text, italic_mask, italic_font_id (-1 if no genuine italic face), emboldened, text_source, lines, alignment, profile. Font IDs refer to the local fonts.tsv inventory. Reproducibility assumes the same fonts and rendering environment.

Profiles: SD VobSub 14–40 px, outline 1–2 px, 720x480 limit; HD VobSub and PGS 24–100 px, outline 2–5 px, 1920x1080 limit. VobSub uses at most four RGBA colors; PGS uses quantized grayscale/alpha (at most 256 combinations). Native cropped PAM output, no rescaling. Initial profile selection is uniform; music selection 10%; remaining text categories equally selected when available. Rejections affect realized proportions. Line-count targets 40/45/15 before splitting constraints. These are experimental settings, not measured optimal distributions.

Local generation and visual spot checks succeeded through synthetic_06. Exhaustive label verification, PAL/UHD profiles, more realistic corpus balance, advanced shaping, bitmap fonts and Windows font discovery remain deferred. Improve generator based on observed recognition failures. Public corpora are optional local inputs; official training must consider rights. Initial neural training is described below.

## Interruptible and resumable training (required)

Training must support clean interruption and continuation from the first trainer implementation. Ctrl+C (SIGINT, and SIGTERM where supported) requests a stop; the handler only sets a signal-safe flag. Finish the current batch, save a checkpoint in normal execution, and exit to release CPU/GPU/memory resources. Periodic configurable autosaves and normal-completion saves are required. Checkpoints must include model parameters and buffers, optimizer state, epoch and next batch position, sample ordering and RNG state, configuration, dataset identity, statistics, and scheduler state if used. Restore these on resume and reject incompatible datasets or architectures rather than silently restarting. Exact bitwise reproducibility across devices or library versions is not promised.

Write a temporary checkpoint in the same directory, verify successful serialization, and replace the latest checkpoint using platform-appropriate atomic replacement; retain the previous valid checkpoint as fallback. Power failure durability depends on filesystem and flush behavior. Keep training checkpoints local and separate from distributable inference models. Proposed initial autosave interval: five minutes, configurable. Test uninterrupted versus interrupted/resumed CPU training, checkpoint recovery, and clean resource release before calling the trainer functional. No background daemon or job manager required.

### Automatic continuation

Maintain a human-readable training.state text file in each training run directory. Record the current checkpoint filename, previous valid fallback filename, and progress metadata (epoch and next batch). Update the state file atomically only after successful checkpoint serialization; preserve the referenced fallback until the new state is committed. Starting the trainer with the same run directory automatically reads training.state and restores the referenced checkpoint, without requiring the user to remember checkpoint numbers or training parameters. If the current checkpoint is invalid, attempt the recorded fallback and report recovery; if neither works, fail explicitly rather than silently starting over. On successful training completion, save the final model successfully before removing training.state. Interrupted or failed training retains the state file. Checkpoint binaries may be retained for later deliberate retraining; removing the state file ends automatic continuation. Test this behavior as part of the first trainer milestone.

## Small training experiments and iterative improvement

Expose independent configurable dataset/subset size, minibatch size, epoch count and random seed. Support deterministic subset selection and small smoke tests without requiring a full dataset run. Initial illustrative glyph counts: 100, 1000, 10000, 100000+; these are not fixed requirements or validated optimal sizes. Keep validation independent of training subset selection; record exact sample membership and dataset provenance for fair comparisons. Report sample counts and coverage; small subsets may omit classes and are not evidence of general recognition accuracy.

Distinguish resume (same interrupted run, restore optimizer and exact progress) from deliberate retraining (new run initialized from a retained model/checkpoint, possibly changed dataset and optimizer settings). Successful completion removes training.state but retains final training checkpoint, inference model, configuration, dataset manifest/provenance, evaluation results and available failure reports. Preserve prior model versions for comparison and rollback. Error-directed iterative improvement (RSI) should mix targeted examples with representative earlier examples and evaluate on independent held-out data to detect regressions and catastrophic forgetting. Do not automatically promote a newer model merely because it is newer. The first trainer must preserve the information required for this workflow; automatic failure-directed generation and model promotion are later milestones.

## Initial CNN and trainer implementation (2026-12-02)

Milestone 3 has demonstrated synthetic glyph learning and mid-epoch continuation. Recovery and reproducibility tests remain pending. At this historical milestone real-track OCR and segmentation were not yet implemented.

rsgen now exports glyphs.tsv: image, text_index, codepoint, italic, line, x, y, w, h. Bounds are pre-outline glyph bitmap bounds in the final image; spaces/newlines have no glyph rows. rsglyph.h reads RGBA PAM and labels, crops with margin, preserves aspect ratio and normalizes to 48x48. Binary foreground requires nonzero alpha and luminance >=64; opacity alone merged dark outlines with glyphs. Original RGBA remains available. Dark/inverted palettes and neighboring glyph fragments remain limitations.

rstrain_smoke is a preliminary learning test without checkpoints. rstrain uses the same CNN: three 3x3 convolution layers (16/32/64 channels), ReLU and 2x2 pooling, 128 shared features, separate character and italic heads, summed cross entropy, Adam 0.001. CPU LibTorch 2.7.1, four threads, seed 42. Vocabulary derived from dataset; split by image (80/20), not held-out font. Optional training glyph cap leaves validation unchanged. All normalized glyphs currently loaded into memory.

Usage: ./rstrain dataset run_directory [epochs [batch_size [max_training_glyphs]]]. Defaults 10, 32, all. Repeat dataset and run directory to resume; saved settings take precedence. Alternating checkpoint_a.pt and checkpoint_b.pt retain model, optimizer, epoch, next glyph and accumulated loss. Deterministic per-epoch shuffling reconstructs order; no stochastic network layers. State file records dataset path, checkpoint names and settings, but not yet human-readable progress. Config records fingerprint of normalized inputs/labels and class mapping; split.tsv records row membership. Five-minute autosave currently fixed; also save at epoch boundaries and interruption. Retain model_N.pt, epoch_N.txt, failures_N.tsv and final.pt. Successful completion removes training.state. Completed runs currently produce generic directory-used error.

Verified locally: synthetic_07 (100 images, 1886 glyphs, 121 classes; 1582 training, 304 validation). Smoke test 10 epochs: character 66.12%, peak italic 91.12%. Trainer run_02 completed 50 epochs, final model and both checkpoints retained, state removed. run_03 (500 configured epochs) interrupted with timeout --signal=INT 5s after epoch 24, resumed at epoch 25 next glyph 160, interrupted again after epoch 50. Peak observed character 70.07%, italic 93.75%; epoch 50 loss 0.000215591. Synthetic validation plateau indicates likely overfitting, not real OCR performance.

Next: test damaged-current-checkpoint fallback, numerical equivalence of resumed/uninterrupted training, periodic autosave; improve state progress and completed-run error; expose seed and autosave interval; then generate 1000 images and compare. Explicit initialization from retained models, independent font holdout, real segmentation and full SRT conversion remain pending. No GPU changes needed now.

## Recognition normalization and diagnostics

`rsnormalize.h` provides recognition-only Unicode normalization: U+2010–U+2015 and U+2212 map to ASCII hyphen-minus; common typographic single quotation/apostrophe forms (U+2018–U+201B, U+02BC, U+FF07) map to ASCII apostrophe. The original codepoints in glyphs.tsv and labels.tsv are never rewritten. The trainer builds classes and measures character accuracy using normalized labels, while failures_N.tsv retains original and normalized expected codepoints. This is a deliberately limited punctuation policy, not general Unicode normalization or transliteration.

`rsdiag dataset run_directory epoch` joins a failure report with labels.tsv and reports character confusions overall and grouped by font ID, pixel size, italic state and emboldening. It accepts both legacy and normalized failure-report headers. Font IDs resolve through fonts.tsv. Diagnostic counts only include character confusions; italic-only failures remain visible in the trainer report but are not yet summarized separately.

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

## RSReview training utility (current design)

Human-centric, minimal queue editor, not a general subtitle editor. Existing rsrecognize --review mode generates ordered rectangle-level queues with original OCR and model/config paths. RSReview opens at the top on every pass, loads saved corrections when present, uses Save/Ctrl+S to atomically verify and advance exactly one entry, and exits after saving the last entry. No Skip button; clickable list permits revisiting. Unsaved edits require confirmation before discard. Visual Ctrl+I and direct <i> tags are equally supported, including partial words. DejaVu Sans Mono 14pt is deliberately chosen for confusable glyphs. Preserve punctuation, line breaks and visible text; compare italics per character, not literal tag placement. No playback, timing editing, dashboards, database, training controls or automatic text correction. Qt6 is optional and isolated from recognition. Original OCR and verified corrections stay separate and local. Current queue lacks timing and model checksums; multiple rectangles are not assembled. Human verification is fallible; repeated proofreading is supported. Next: retain exact recognition component geometry/pixels, conservatively align verified characters, reject ambiguous segmentation, and evaluate on independent titles before model promotion. Full-track SRT remains pending. Synthetic realism experiments temporarily paused, not abandoned.

## Current direction: independent text and formatting recognition

VobSub at all resolutions first; PGS deferred, not removed. Tesseract LSTM is the current experimental text recognizer, not a final mandatory engine. Separate word-level CNN classifies formatting from original raster pixels, independent of OCR character identity. Synthetic full captions supply exact glyph coordinates; native word crops retain aspect ratio and raster artifacts. Binary classifier excludes mixed words for now; partial-word italics remain required where visually meaningful. Punctuation cannot independently start italics; punctuation inside spans inherits, leading/trailing inherits adjacent word, standalone defaults regular. Boundary cases remain unresolved. Preserve punctuation identity. No font-family restrictions; synthetic split by source caption, real evaluation separate. Slant geometry is optional evidence, shear correction only a secondary recognition aid. No automatic contextual overrides or model promotion. Current selected real results promising but not comprehensive. Full-track SRT integration remains pending.

## Formatting classifier milestone (Test 74)

Scaling synthetic training from 2000 to 10000 to 50000 captions with unchanged architecture and ten epochs improved best synthetic validation from 95.2955% to 97.6852% to 98.9257%. Validation collections differ. The third model classified all 344 OCR word regions in the existing 60-caption VobSub development benchmark correctly at threshold .5, including standalone music notes and a mixed-format caption. This is not universal accuracy or text recognition accuracy. Preserve the third model as leading candidate; independent real titles must be evaluated before promotion. No contextual override or threshold tuning adopted. Partial-word italics and character ambiguity remain unresolved. Keep new validation data out of training. Resumable formatting training and integration are pending; existing model-only checkpoints cannot exactly resume Adam state.

## OCR configuration and real training direction (Test 96)

Keep Tesseract text recognition and the independent word formatting CNN. Do not add secondary recognizers without a demonstrated net benefit and a reliable disagreement policy: confidently wrong characters cannot reliably trigger a second pass. Intrinsically identical glyphs remain ambiguous. Experiments favor 2x nearest-neighbor enlargement for images below 60 pixels and a configurable vertical-bar blacklist, not post-recognition substitution. Original defaults retained. Legitimate bars would be suppressed when enabled; other ambiguous characters remain allowed. Paired review_06 text results support the candidate; formatting effects not yet measured. Stop scaling experiments. User directs review_06 be used for training after checking entry106. Extract real word crops only when verified text and formatting can be mapped reliably to OCR regions; reject uncertain mappings and mixed words for binary training. Preserve original images and verified captions, use synthetic replay, retain existing models, and obtain fresh held-out evaluation before promotion. No automatic language correction, no additional recognizer, no unnecessary provenance machinery. Music symbols are a separate future investigation.

## Real-data formatting fine-tuning (Test 105)

Use verified original raster word crops, not predicted formatting labels. Initial extractor accepts exact text-aligned lines only; mixed words excluded. Fine-tune existing weights with fresh optimizer and synthetic replay (20% real,80% synthetic, learning rate .0001). Preserve original synthetic validation split and models. Review06 training; review05 verification excluding 13 shared paths, with shared comparison results separate. Run04 leading candidate after five epochs; six apparent formatting corrections (three nonoverlapping), no observed regressions in paired real comparison. Not blind validation or complete absolute formatting measurement. Do not repeatedly train on same real set without evidence. Next investigate music glyph recognition and segmentation separately from formatting; no blanket character substitutions or new recognition engine assumed.

## Full-track playback baseline (Test 116)

The earlier pending SRT integration is now implemented experimentally: rsdecode exports raster/manifest, wordpredict --srt reads the complete manifest and writes sequential timed UTF-8 SRT. Preserve source timestamps at millisecond precision; no timing correction, no automatic language correction. Single rectangle per cue required, multi-rectangle composition deferred; empty recognition explicitly marked. Word-level italics from Run04, partial-word formatting still unresolved. Standalone recognized music-only tokens forced regular in SRT mode; full neutral span handling and recognition of misread notes remain incomplete. Optional projection line detection tested, hybrid simulation improved segmentation on two captions but not exact caption count; retain PSM6 block baseline and human review. Full playback of The Orville S02E01 showed zero observed formatting or introduced timing errors; remaining reported errors concentrated in I ambiguity, spaces and music. Preserve baseline for a different previously troublesome series before further changes. No universal accuracy claim.

## Second playback and targeted recognition work (Test 119)

Freeze Run04 and current block OCR configuration as baseline. Two full episodes (PAL and NTSC VobSub) yielded one observed formatting error across1760 cues; no formatting retraining planned now. Preserve Haven cue106 as regression case. Character ambiguity remains primary, including I substitutions and insertions despite configured bar blacklist (actual codepoints unverified). Short-caption empty output is a reliable observable trigger for a bounded alternative segmentation experiment; six repeated No. failures provide useful test material. Do not generalize to secondary recognition of confidently wrong text. Investigate spacing, musical symbols and speaker punctuation using raster evidence, not blanket substitutions or linguistic correction. Original-track MPV visibility discrepancy unresolved and separate from OCR. No universal accuracy claim.

## Line-level text training and persistent review (Tests 121–125)

Third playback confirms character recognition, not formatting, is the primary remaining problem. Off-camera speech conventions in Battlestar Galactica demonstrate production-level variation. Do not use human-known errors as runtime retry triggers; confidence is not correctness. Freeze Run04 formatting and baseline OCR settings. Investigate line-level sequence recognition training, initially Tesseract LSTM fine-tuning, without requiring glyph segmentation or agreement with existing OCR. Preserve original caption raster and exact verified text; derive line images and plain text labels separately from formatting. Validate line boundaries and training pipeline on existing data before large human review. Include both synthetic and real samples in final training, with ratio determined experimentally; synthetic targeted ambiguity and rare-character coverage complements authentic subtitle rendering. Hold out entire productions, including existing playback benchmarks and fresh titles. No automatic linguistic correction.

Training collection prioritizes production diversity: initial 50 productions, 80 videos, 1000 captions, all VobSub resolutions represented in selected inventory. Sample across full tracks; current deterministic cue-index spacing is not random or targeted. Exact duplicate and prior-verification exclusion remain pending. Keep local images and labels, no database or elaborate provenance. RSReview managed mode derives progress from verified files and ordered executable-adjacent queue list; explicit queue mode retained for correction. Compile passed, runtime and extraction pending. No desktop shortcut yet.

## Training batch recovery and validation (Tests 126–137)

Separate successful decoding (.decoded) from successful sampling (.complete). Existing incomplete exports are preserved for inspection; do not automatically treat a decoder failure as an empty track. Insufficient eligible captions trigger preservation under rejected/ and selection of an unused same-production candidate. Good Eats exhausted candidates and was replaced by Fringe, retaining production count and NTSC resolution. Selection is frozen locally; changing the title list requires deliberate replanning and checking existing source identities. The sampling bug was a manifest schema mismatch: rect field9 is height, field10 is filename. Validate cached sample count, unique paths and existence before reuse; preserve invalid manifests and regenerate from existing rasters. Reject duplicate eligible filenames. Test137 independently verified 80 completed sources, ten 100-caption queues, 1000 unique existing PAM paths, exact sample/queue agreement and zero reported decoder/timing/export errors. No pixel-content deduplication or earlier-review overlap check yet; no elaborate provenance system. Current replacement selection is not persisted separately across interruption; actual source.tsv may differ from planned selection.tsv. Managed review runtime and training pipeline remain unvalidated. Preserve Run04 and original verified text; line extraction must not depend on OCR correctness. Synthetic plus real line training remains the direction, with independent production-level evaluation.

## Runtime, training and release policy (2026-12-03)

- Runtime and training are independent deliverables and build targets. Runtime consumes versioned exported models; it must not require training frameworks, datasets, review GUI, compilers or training utilities. Shared dependency-neutral code is permitted. Keep the existing repository layout until the experimental baseline is stable.
- Normal operation is a standalone command-line converter producing UTF-8 SRT from bitmap subtitles. No end-user GUI is planned. The review GUI is training-only. Preserve exact visible characters, punctuation, spacing, line breaks, mixed/partial-word italics and timing within SRT limitations; no linguistic or typographic normalization.
- Subtitle Edit integration is a long-term goal: a documented CLI and potentially a bitmap recognition interface. Native integration is not implemented or guaranteed by its maintainers.
- Initial public release requires tested native Windows x64 AND Linux Mint Cinnamon x64 runtime packages. Windows is release-blocking. Other Linux distributions are untested until verified; test as time/resources permit. Exact supported OS versions to be determined by testing. macOS and ARM are optional future targets.
- Provide downloadable portable archives (e.g. Windows ZIP and Linux tar.gz) with private application libraries, trained models, configuration and license notices. Resolve resources relative to executable, not working directory. No separately installed OCR software, training dependencies, mandatory GPU, network access, automatic downloads or administrator/root privileges. Avoid system OCR/model/config overrides; use controlled library loading. Fundamental OS libraries/kernel remain platform prerequisites.
- Test clean offline systems, conflicting installed OCR libraries, unrelated working directories, Unicode/space paths, read-only installation and unprivileged execution. Compare cross-platform SRT results; do not claim identical output or compatibility until verified. Audit redistribution rights and licenses. Automated native builds are desirable; compiler/runtime choices remain open.

These are agreed requirements, not implemented packaging or verified Windows support.

## Checkpoint: Tests 175–187 (2026-12-03)

- General synthetic LSTMF generation: 86,971/87,299 PSM 7 successes; 328 recovered with PSM 13, zero remaining. Ambiguity lines disproportionately represented among failures.
- Expanded alphabet: 173 entries; explicit membership audit found no missing characters among 151 synthetic and 70 real distinct characters. Reverse audit identified 20 single-character classes absent from both datasets.
- Commit 79fe056 adds opt-in RS_TARGETED_CORPUS mode to rsgen: exact unsplit corpus lines, supplemental characters, existing font coverage checks and rendering variation. Default generation unchanged. Test 180: 500 captions, seed 48, 55 corpus lines, all 20 classes represented; diagnostic only.
- Tests 181–184: synthetic_14_pilot_02 (5,000 captions, seed 49, weighted corpus 02) and synthetic_14_supplement (5,000 captions, seed 50, corpus 03). All accepted. Combined counts for missing classes range 339–2487; vertical bar 1882, Unicode hyphen 2487, opening single quote 551, quarter note 630, beamed notes 603, uppercase sharp S 447. Weighted batch alone covers each missing class in 48–106 base font faces, all profiles and regular/italic. Accept current coverage rather than chase provisional 500 count. Keep vertical bar in training; compare blacklist on/off experimentally, no production change.
- Tests 185–186: synthetic_lines_14_pilot_02 and synthetic_lines_14_supplement each exported 5000 lines, zero rejects. PSM 7 failures 92 and 88 respectively, all recovered with PSM 13. Total synthetic inventory 97,299 nonempty LSTMF files, 508 recovered overall.
- Test 187: experiments/tesseract_training_01/inventory_01/{general,targeted,supplement}.txt contains sorted absolute paths, counts 87299/5000/5000; zero missing PGM/GT/BOX companions and duplicate paths. SHA256 general 0907f9869a2ea4b0c2c31f4dfbb2fa45e5b8609b1346bac728a5c38b479bb80d; supplement 0ce36ffbfc18ce96118e2b60c85bc587f6ec6f5534d283dd050448240e53e3f4; targeted 16657f7fe315c9947c91f1b367f72e9d3b2e6ad6bcf3de14de04980d7c1ed674. These hash lists, not sample bytes. Corpus files and generated datasets remain local.
- Resume Test 188: inspect real source/production metadata and establish independent validation partitions before training. Keep synthetic caption siblings together and check content leakage; reserve independent real productions. Reconcile q1_6_2 label and LSTMF inventory; latest confirmed real review progress 300/1000, 459 exported lines. Start combined training from original floating-point eng network with expanded starter, not six-sample pilot. Controlled general/targeted/real sampling; ratio and schedule not fixed. Validate recoder compatibility, exact punctuation, character retention and PSM 7/13 recognition; compare blacklist on/off. Dictionary absence remains a confound. Nonempty files and explicit alphabet membership do not establish trainability. Production unchanged.
