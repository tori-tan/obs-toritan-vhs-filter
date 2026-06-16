# VHS Filter for OBS

A single GPU-based **VHS-style real-time effect** filter for OBS Studio. Add one filter to any
source and apply chroma bleed, resolution degradation, jitter, noise, scanlines, tracking noise
and glitches — all at once, in real time.

- Author: **@toritan**
- Platform: **Windows** (built against OBS 31.1.1, runs on OBS 30.0+)
- Japanese README: [README.md](README.md)
- Spec: [docs/SPECIFICATION.md](docs/SPECIFICATION.md) · Build/Install: [docs/BUILD_AND_INSTALL.md](docs/BUILD_AND_INSTALL.md)

## Features

A single "VHS Filter" provides the following individually toggleable effects:

| Section | Effects |
|---------|---------|
| Resolution | Horizontal resolution degrade + blur |
| Chroma | Chroma bleed (YIQ-based color smear / shift) |
| Jitter | Line jitter, frame jitter (constant subtle wobble + occasional large jolt) |
| Noise | Random noise, scanlines (adjustable thickness) |
| VHS Effects | Bottom-edge tracking-noise band, probabilistic glitch |
| Color | Brightness / contrast / saturation |

A global **Intensity** scales every effect at once, and **0 returns the image to a clean passthrough**.

## Usage

1. Right-click a source → **Filters**
2. Under **Effect Filters**, click **+** → **VHS Filter**
3. Pick a **Preset**. To fine-tune, choose **Custom** from the dropdown.

### Interaction model

- **Preset selected**: sliders are hidden (a clean "just pick a preset" panel)
- **Custom selected**: all sliders and two buttons appear for free editing
  - **Random Set**: generates a VHS look weighted toward subtle results, occasionally bold (press repeatedly to explore)
  - **Reset**: returns everything to neutral with all effects enabled — a clean slate (effectively passthrough)

### Presets

Built-in: **Home Video** (light) / **Faded VHS** (standard, default) / **Worn-Out Tape** (heavy) / **Cursed Tape** (horror).

Drop a JSON file into `data/presets/` to add your own:

```json
{
  "name": "My Preset",
  "parameters": { "chroma_offset": 0.6, "noise_amount": 0.2 }
}
```

## Build & Install (Windows)

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64 --config RelWithDebInfo
```

Place the built `obs-toritan-vhs-filter.dll` and `data/` into your OBS installation.

> **Install location matters.** OBS 31 (Windows) loads plugins from the OBS install dir;
> `%APPDATA%\obs-studio\plugins\` is **not** scanned.
> DLL → `C:\Program Files\obs-studio\obs-plugins\64bit\`,
> data → `C:\Program Files\obs-studio\data\obs-plugins\obs-toritan-vhs-filter\`.

Full, verified step-by-step instructions (Windows SDK version fix, admin-PowerShell copy, etc.)
are in **[docs/BUILD_AND_INSTALL.md](docs/BUILD_AND_INSTALL.md)**.

## Layout

```
src/plugin-main.c        Module entry (registers the filter, loads presets)
src/vhs-filter.c/.h      obs_source_info: lifecycle / 2-pass render / UI
src/vhs-params.c/.h      Parameter table (drives defaults, UI and shader binding)
src/vhs-presets.c/.h     Presets (built-in + user JSON)
data/effects/vhs.effect  Shader (PreProcess / MainProcess techniques)
data/locale/*.ini        UI strings (ja-JP / en-US)
```

Rendering is two GPU passes (Pass1: resolution degrade + chroma bleed → intermediate texture,
Pass2: jitter / noise / scanlines / tracking / glitch / color → output). See spec §5.

## License

GPL-2.0-or-later (see `LICENSE`).

## Disclaimer

A hobby project by an individual. **No warranty, no support** (issues/requests may go unanswered). Use at your own risk.
