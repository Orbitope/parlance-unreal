# Parlance for Unreal Engine

An Unreal Engine runtime for [Parlance](https://github.com/Orbitope/parlance), a git-native narrative design tool for story-driven games.

**Parlance is the authoring tool; this is the Unreal Engine runtime for what it produces.** You write your story in Parlance's visual editor — dialogue and quest canvases, a searchable reference index, live playtest — and it saves as human-readable JSON directly in your repo. No database, no import/export step, git as the single source of truth.

This plugin reads that JSON and runs it natively in Unreal: dialogues, conditions, effects, skill checks, character dialogue ladders, quests, endings. It is verified against Parlance's published conformance vectors rather than against its author's confidence.

## Compatibility

| parlance-unreal | Parlance spec | Families |
|---|---|---|
| `main` (unreleased) | v0.9.0 — pre-tag, pinned to [`1a4e657`](conformance/PIN) | 7 of 10 |

[`conformance/PIN`](conformance/PIN) is the authoritative record of which upstream ref the vectors came from.

## Install

This is a standard Unreal Engine Plugin.

1. Download or clone this repository into the `Plugins/` directory of your Unreal project (e.g., `MyProject/Plugins/Parlance`).
2. Regenerate your Visual Studio project files by right-clicking your `.uproject` file.
3. Open your project in Unreal Editor.
4. Go to **Edit > Plugins**, search for "Parlance", and ensure it is enabled.

## Use (Blueprints)

The runtime is fully exposed to Blueprints via a `UBlueprintFunctionLibrary`, meaning you can drive your entire narrative system without writing a line of C++.

State is strictly immutable. Every entry point returns a new `FParlanceState` struct and never mutates its input.

1. **Initialize State:** Create an `FParlanceState` variable in your blueprint.
2. **Present a node:** Call `Step Dialogue`. Pass in your parsed project JSON and your state. It will return the filtered visible choices and interpolated text.
3. **Apply Effects:** `Step Dialogue` *returns* an array of `onEnterEffects` rather than applying them for you automatically. Call `Apply Effects` to apply them to your state when you decide it's appropriate (e.g., on first arrival, but not on rewind/replay).
4. **Take a choice:** Call `Choose Choice` when the player selects an option. Pass a seeded RNG (via `Parlance Rng`) to ensure skill checks are reproducible. This will return a new `FParlanceState`.

### Important Notes
- **`onEnter` effects are not applied for you.** You must explicitly call `Apply Effects` when appropriate.
- **A node with no choices is not necessarily over.** If it has a `next` connection, call `Advance Node` — that's a listen-only beat. Treating it as the end silently truncates ambient chains.

## Use (C++)

You can also interact with the runtime directly in C++. 
Ensure you add `"Parlance"` to your `PublicDependencyModuleNames` in your `MyProject.Build.cs` file.

You can then include `ParlanceRuntime.h` and use the static `UParlanceRuntime` functions, passing in `FParlanceState` structs.

## Verify it yourself

You can verify the runtime against the exact same conformance vectors used by the GDScript and Unity implementations. The plugin includes an Unreal Automation Test suite that executes the JSON vectors natively.

1. Open **Tools > Session Frontend**.
2. Go to the **Automation** tab.
3. Check the **ParlanceConformance** test suite and click **Start Tests**.

Or run them via the command line or CI pipeline (see `.github/workflows/test.yml`).

## Licence

MIT, including the vendored spec files.
