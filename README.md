# Local Counter Adapter — Android ARM64 trial

Target: Geometry Dash 2.2091, Geode 6.0.0. This is a new independent experimental mod, not an exact Jade engine transplant. It does not load or modify the original Jade binary, use its private server, or bypass its authorization. The previous independently written C++ candidate-search prototype is linked to a new full-reset game adapter. Jade's internal functions have no public ABI; original checkpoint restoration, collision caches, sub-tick timing, and complete algorithm were not recovered.

## Build (you provide SDK/NDK)

Use the matching Geode CLI, SDK 6.0.0 and Android NDK. At the root of this project (where mod.json is), run:

```sh
geode build -p android64
```

Alternatively push the whole directory, including `.github`, to a repository and run **Actions → Android64 test build → Run workflow**. The official Geode build action is configured for Android64 and the SDK in mod.json. Retrieve the artifact from the run if successful. This workflow and the Android build have not been executed here. Local portable tests:

```sh
cmake -S . -B host-build -DLOCAL_COUNTER_HOST_TESTS=ON
cmake --build host-build
ctest --test-dir host-build --output-on-failure
```

## First device test

Disable other replay/input/TPS mods for this test. Use a short simple level, practice mode, without start positions or checkpoints. This is not a bot for submitting completions. Only practice mode is enabled in the adapter.

1. Tap REC; the game resets to the beginning. Record several inputs.
2. Tap STOP before the end of the level, leaving ample room after the last input; the next command step saves `route.txt` under the mod's save directory.
3. NEXT selects one input (including releases); SCAN scans that input. The baseline must reproduce the recorded endpoint before offsets are tested. STOP cancels the scan.
4. LOAD reads `route.txt` from the mod's save directory. Use the same level and settings; the file does not include a level fingerprint. You can replace the file with a valid recording from this mod before LOAD. Jade/XDBot/Antic's native macro formats are **not** implemented.
5. Results are appended to `results.tsv`: zero-based input index, earlier count, later count, inclusive width, exact flag (1/0). An exact flag only means the reconstructed search found bounded offsets under this prototype's criterion, not verified Jade equivalence. Partial results are explicitly labeled.

## Source map

- `src/classic.hpp`: previous independently implemented candidate window search, input order and queue; inspired by observed `nextCandidateOffset`, `isLegalEventOrder`, and `CentralWindow`. Not exact machine-code translation.
- `src/replay.hpp`: independent recording format, recorded command-call cadence checking, input dispatch, endpoint comparison.
- `src/main.cpp`: Geode source adapter: `PlayLayer` lifecycle + resets/death/completion, `GJBaseGameLayer::handleButton` and `processCommands`, overlay buttons, result saving, deferred trial scheduling on the main thread.
- `tests`: portable core and replay tests. No Geode symbols tested here.

## Important limits

* Build source only; no compiled `.so` or `.geode` included. Hook signatures were checked against the publicly available 2.2091 bindings, but compiler, generated binding availability and Android runtime behavior have not been verified. Report the first build error or Geode crash log if one occurs.
* No TPS bypass; the adapter counts command calls, rejects half steps, and checks recorded dt and last-step flags. A command call is not necessarily a 240 Hz physics tick. Results are labeled steps, not guaranteed frames.
* Inputs observed inside a command call are replayed at the beginning of a command call. This is an approximation; the baseline may fail. No checkpoint restoration, RNG/object snapshot, dual-player endpoint comparison, or other full deterministic state reconstruction. Full resets make this much slower than a cached engine.
* Endpoint position tolerance is 2 units for player 1, an independent approximation. Mismatch is reported as Unknown; confirmed player death is Fail. A matching endpoint is not proof of an identical route. Results are experimental and should not be used as a definitive frame count.
* No Server Numbers backend, no online comparison, no original Jade engine or private code, no native external macro formats. The new mod has its own ID and save path.

References: https://github.com/geode-sdk/bindings/blob/main/bindings/2.2091/GeometryDash.bro and https://github.com/geode-sdk/build-geode-mod . The uploaded Jade v1.0.5 mod.json confirms Android 2.2091 / Geode 6.0.0; symbol table confirms local scope of the original startBaseline/startAnalysis/finishRun functions. No original assets are redistributed.
