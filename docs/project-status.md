# Umineko Persian localization status

## Baseline

- Engine repository is at `C:\dev\ONScripter-NEW` on `persian-rtl`, based on upstream commit `776ed4ec5bf92a3574f1f1a1ba3c41defea15416`.
- The Phase 1 baseline built ONScripter-NEW `20261201-new` (Chamerion, NSC 300, API 2.2.0) with GCC 16.2.0 in MSYS2 UCRT64. All five baseline CTest suites passed.
- Phase 2 traced dialogue from UTF-8 and inline command parsing through layout, FreeType, the glyph atlas, and typewriter timing. Saves do not serialize the language enum. Script byte offsets matter to saved positions and read history.
- The engine reuses its pinned FreeType 2.14.3, HarfBuzz 14.2.1, and FriBidi 1.0.16 dependencies. The handoff and local baseline logs are available with the session and under `C:\dev\handoff`, respectively.

## Phase 4 Persian RTL proof of concept

- `language persian` selects Persian layout. FriBidi resolves paragraph embedding levels and visual line order. HarfBuzz shapes Arabic-script runs with Persian language features and OpenType mirroring. The existing FreeType rasterizer and glyph atlas accept shaped glyph indices.
- Color and preset changes that keep the same face and size share a shaping run. Each glyph inherits the style at its logical cluster. Mid-line inline commands keep their dialogue segments and share line layout. Typewriter timing follows logical cluster order and shares one fade window per cluster.
- Persian lines default to right alignment with support for `{ar:...}`, centering, fit-to-width, explicit breaks, and basic automatic wrapping. The Persian decoder retains the full bounded text span and supplementary characters. The shared legacy decoders stop safely on malformed input while retaining their existing valid-text semantics.

## Verification

- MSYS2 UCRT64 `./configure --release-build --std=gnu++23 --with-werror && make -j"$(nproc)"` completed successfully and linked `DerivedData/MinGW-x86_64/onscripter-new.exe`. The build log is at `C:\dev\handoff\phase4_build.log`.
- CTest passed 6/6 in UCRT64, including all five existing suites and `rtl_shaper_tests`. The shaping suite covers BiDi ordering, bracket mirroring, ZWNJ, mark and ligature clusters, wrapping, and character spacing. It uses the bundled Vazirmatn fixture. Set `ONS_RTL_TEST_DEPS` if HarfBuzz and FriBidi are installed in a separate prefix. The standalone Unicode suite covers malformed UTF-8.
- The first smoke page was visually confirmed in the user's screenshot. It shows right alignment, joined Persian, ZWNJ and diacritics, Latin and Persian digits, embedded Latin, parentheses and guillemets, and explicit breaks. The later pages were checked in the isolated smoke game as described below.

### Later smoke pages

- **Truth colors passed visually.** Red, blue, gold, and purple appeared on the expected spans. The mid-word color sample remained joined.
- **Wrapping passed visually.** The centered heading, right-aligned line, and long mixed Persian/English paragraph wrapped within the test window.
- **Pauses passed the runtime probe.** Inline delay, wait, and voice-wait commands completed and the dialogue advanced. A separate slow-reveal window showed click-to-complete filling the remaining text immediately.
- **Skip and auto passed.** Alt+S completed the slow dialogue and the script reported normal skip active. The auto probe reported automode active and advanced through the click wait.
- **Backlog passed visually.** A synthetic log entry rendered in the scrollable view after the fixture marked its label read.
- **Save/load passed.** The probe wrote slot 1, entered the load handler, and reached its loaded label. The combined probe uses an explicit return label in the load handler. The synthetic folder lacks the optional `graphics/system/loading_en.png` loading artwork, so the engine logged an asset warning during load.

The isolated folder includes `probe.txt` and `probe.file` for the combined run, plus individual `truth`, `wrap`, `pause`, `auto`, `skip`, `backlog`, and `save` fixtures and logs. Run the combined release probe with `--game-script probe.file` alongside the existing root and save arguments. The combined probe exited with code 0. The release rebuild and all six CTest suites passed after correcting the Persian click-wait completion path.

### Centering and CI follow-up

- The single-line centered Persian `lsp` smoke passed. Its line was centered within the positive `wrap_limit`, and the compact button dimensions and click activation matched the updated assertion.
- The tags-only segment before an inline command reported cursor position `(691, 115)`, matching the preceding pen position.
- Local UCRT64 CTest passed 7/7.
- All three CI jobs now configure with `ONS_REQUIRE_RTL_TESTS=ON`, making missing RTL test dependencies a configuration error. The Linux sanitizers and fuzz job also installs the HarfBuzz and FriBidi development packages.
- Hosted CI and sanitizer/fuzz runs were not run for this follow-up.

## Isolated smoke game

`C:\dev\persian_smoke` contains the synthetic UTF-8 `0.txt`, Vazirmatn Regular v33.003 as `fonts\default.ttf`, its SIL OFL 1.1 license, and a separate `saves` directory. The release executable reads `script.file` generated from `0.txt` with the repository's `nscmake` tool. Repack after editing the text.

From the checkout in UCRT64 Bash:

```bash
g++ -std=c++23 Tools/nscmake/nscmake.cpp -o /c/dev/handoff/nscmake.exe -lz
/c/dev/handoff/nscmake.exe -o /c/dev/persian_smoke/script.file /c/dev/persian_smoke/0.txt
DerivedData/MinGW-x86_64/onscripter-new.exe --root C:/dev/persian_smoke --save C:/dev/persian_smoke/saves --use-logfile
```

The PoC wraps using spaces and HarfBuzz clusters. Full Unicode line breaking, broader fallback font coverage, and parallel text runs are follow-up work. No real game install was used.

## Phase 5 hardening

- In Persian mode, FriBidi resolves each paragraph from its first strong directional character and uses RTL when none is present. Wrapped lines retain the paragraph's direction. The shaping tests cover Persian, English, both mixed directions, and digit-only and neutral text. The smoke game displayed `Hello.` in LTR order.
- Persian ruby tags (`{h:...}` and `{ruby:...}`) drop the annotation and keep the base text in the shaping input. The `بب` control and `ب{h:ignored annotation:ب}` both rendered as joined letters and reached their inline wait callbacks. Their rendered bounds matched after accounting for line height, and the cursor x coordinate was 709 on both lines (y was 115 and 185).
- The Persian wait cursor anchor sits 3 px beyond the last logical cluster's advance and ink edge. The isolated `ب` had visible ink at x=725–750 and y=384–401. A centered 4 × 23 px marker rectangle intersected one ink pixel at the old anchor `(724, 395)` and none at the new anchor `(721, 395)`. In the LTR `Hello.` probe, the period's visible ink was x=741–745 and y=251–254, with the anchor to its right at `(755, 255)`.
- Isolated `language english` and `language japanese` GUI probes displayed complete text and punctuation and logged that dialogue advanced. Scripts, screenshots and cursor measurements are under `C:\dev\persian_smoke`.
- The UCRT64 release build with `--with-werror` succeeded and CTest passed all seven suites.
