# three-body

<img src="docs/icon.png" width="112" align="right" alt="Application icon">

[![build](https://github.com/nanamitm/three-body/actions/workflows/build.yml/badge.svg)](https://github.com/nanamitm/three-body/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A Qt 6 / C++17 desktop application that integrates gravitational N-body systems —
the three-body problem in particular — and draws their trajectories in real time.

![Screenshot](docs/screenshot.png)

## Features

- **N bodies** — the classic three-body solutions, plus anything up to 200 bodies.
- **Three integrators** — two symplectic schemes (Velocity Verlet, Yoshida 4th order)
  and RK4, switchable while the simulation runs.
- **Adaptive step size** — derived from the closest approach distance, the maximum speed
  and the maximum acceleration, then used to split one frame's worth of time into
  substeps. Close encounters stay stable.
- **Conserved quantities on screen** — total energy, angular momentum and `|ΔE/E₀|`,
  so integration accuracy is visible at a glance.
- **Six presets** — from famous periodic solutions to chaotic scattering.
- **Interactive view** — zoom with the wheel, pan by dragging, optionally lock the
  center of mass to the middle of the screen.
- **English and Japanese UI** — follows the system locale by default and can be switched
  while the application is running.

## Physics

Units are dimensionless with `G = 1`. The equation of motion is

```
d²rᵢ/dt² = Σ_{j≠i} m_j (r_j − r_i) / (|r_j − r_i|² + ε²)^{3/2}
```

`ε` is a softening length that removes the singularity as r → 0. Every initial state is
translated so that the center of mass sits at the origin and the total momentum is zero.

### Integrators

| Integrator | Key | Order | Notes |
| --- | --- | --- | --- |
| Yoshida 4th order | `yoshida4` | 4 | Symplectic; three composed leapfrog stages. Default |
| Velocity Verlet | `verlet` | 2 | Symplectic; one force evaluation per step, the cheapest |
| Runge–Kutta 4 | `rk4` | 4 | Not symplectic; four force evaluations per step |

A symplectic scheme keeps its energy error bounded rather than accumulating, provided the
step size is held constant. The step size is therefore only revisited **per block** of 16
steps and stays fixed within a block. Recomputing it every step would be more accurate but
would destroy the symplectic property; holding it fixed for a whole frame — as an earlier
version did — fails to track a close encounter that begins mid-frame. The block is the
middle ground.

Measured `|ΔE/E₀|` on the Pythagorean problem, integrated to t ≈ 22:

| Integrator | Error |
| --- | --- |
| `rk4` | 1.3 × 10⁻⁵ |
| `yoshida4` | 3.0 × 10⁻⁵ |
| `verlet` | 3.9 × 10⁻³ |

Close encounters dominate this system, which is why the higher-order RK4 comes out ahead
over a short integration. The advantage of the symplectic schemes is that their error does
not grow systematically over long runs.

### Presets

| Preset | Key | Bodies | Description |
| --- | --- | --- | --- |
| Figure eight | `figure8` | 3 | The Chenciner–Montgomery periodic solution; three equal masses chase each other around a single figure eight |
| Lagrange triangle | `lagrange` | 3 | Circular orbits that preserve an equilateral triangle |
| Pythagorean problem | `pythagorean` | 3 | Masses 3:4:5 at rest on the vertices of a right triangle; chaotic scattering eventually ejects one body |
| Binary + third body | `hierarchical` | 3 | An inner binary with a light body on a wide outer orbit |
| Central star + ring | `ring` | variable | Many light bodies on circular orbits around a heavy star |
| Random | `random` | variable | Randomized initial conditions |

`ring` and `random` accept a body count between 2 and 200.

## Controls

### View

| Action | Effect |
| --- | --- |
| Wheel | Zoom |
| Drag the background | Pan |
| Double-click the background | Reset the view |

### Editing initial conditions

Bodies can be edited with the mouse even while the simulation runs. Time pauses during an
edit, and the state at the moment you let go becomes the new baseline for `|ΔE/E₀|`.

| Action | Effect |
| --- | --- |
| Drag a body | Move it |
| `Shift` + drag | Set its velocity (the vector you pull out becomes the velocity) |
| `Ctrl` + drag | Create a body and give it an initial velocity |
| Right-click a body | Delete it |

### Keyboard

| Key | Effect |
| --- | --- |
| `Space` | Play / pause |
| `R` | Reset |

## Language

The UI ships in English and Japanese. On startup the application uses the language last
picked in the **Language** selector; with no saved choice it follows the system locale and
falls back to English for anything it has no translation for.

`--lang` overrides the language for a single run without changing the saved preference:

```bash
three-body --lang ja
three-body --lang system
```

## Command line options

```
three-body [--preset <name>] [--bodies <count>] [--integrator <name>] [--lang <code>]
```

```bash
three-body --preset ring --bodies 40
three-body -p pythagorean -i rk4
```

## Web version (Qt for WebAssembly)

The same application, compiled to WebAssembly and published on GitHub Pages:
**https://nanamitm.github.io/three-body/**

Everything the desktop build does works there; the language choice is kept in the
browser's `localStorage` instead of `QSettings`, and the window follows the browser
window as it is resized. The first load downloads about 5 MB (gzipped).

The simulation runs on the main thread, so the single-threaded Qt for WebAssembly is
enough — no `SharedArrayBuffer`, and therefore no COOP/COEP headers, which GitHub Pages
cannot send anyway.

**Requirements**

- Qt 6.11.1 for WebAssembly (`wasm_singlethread`) plus the matching host Qt
- Emscripten 4.0.7 — the version this Qt was built with; others are rejected

```bash
source /path/to/emsdk/emsdk_env.sh
/path/to/Qt/6.11.1/wasm_singlethread/bin/qt-cmake -S . -B build-wasm   -DCMAKE_BUILD_TYPE=Release   -DQT_HOST_PATH=/path/to/Qt/6.11.1/gcc_64
cmake --build build-wasm
python -m http.server 8080 --directory build-wasm   # then open /index.html
```

`.github/workflows/pages.yml` builds and deploys this on every push to `main`.
What is published is assembled by `wasm/make-dist.py`, which puts the content hash in
each asset's name — GitHub Pages serves everything with `Cache-Control: max-age=600`,
so without that a browser could pair a fresh `index.html` with a stale wasm.

### Japanese font

Qt for WebAssembly bundles DejaVu only, so the Japanese UI would render as tofu.
`resources/fonts/NotoSansJP-subset.ttf` is a Regular instance of Noto Sans JP subset to
the ~465 characters the UI and the translations use (94 KB, SIL Open Font License 1.1).
Regenerate it after adding Japanese strings:

```bash
python -m pip install fonttools
python tools/subset_font.py path/to/NotoSansJP.ttf
```

## Building

Requirements: **Qt 6.5+**, **CMake 3.21+**, **Ninja**, and a C++17 compiler.

### Windows (easiest)

Detects the Qt installation, builds, and launches:

```powershell
.\run.ps1
```

To point at a specific Qt or build in Debug:

```powershell
.\run.ps1 -QtDir C:\Qt\6.11.1\msvc2022_64 -BuildType Debug
```

### CMake presets (any platform)

Tell CMake where Qt lives, then:

```bash
export CMAKE_PREFIX_PATH=/path/to/Qt/6.8.1/gcc_64   # on Windows: $env:CMAKE_PREFIX_PATH="C:/Qt/6.11.1/mingw_64"
cmake --preset release
cmake --build --preset release
./build/release/three-body
```

A `debug` preset is available as well.

### Tests

GitHub Actions builds and tests the application on Windows (MSVC) and Linux (GCC).

Qt Test covers the conserved quantities, integrator accuracy, the mouse editing and the
language switching.

```bash
ctest --test-dir build/release --output-on-failure
```

On machines without a display, `QT_QPA_PLATFORM=offscreen` is set automatically.

### Translations

Source strings are English; translations live in `i18n/*.ts` and are compiled to `.qm`
and embedded into the binary at build time. After changing or adding a `tr()` string,
refresh the `.ts` files:

```bash
cmake --build build/release --target update_translations
```

Then edit the translations (Qt Linguist, or any text editor — the format is XML) and
rebuild. To add a language, list its `.ts` file in `qt_add_translations` in
`CMakeLists.txt` and add the code to `i18n::supportedLanguages()` in `src/i18n.cpp`.

If Qt's LinguistTools component is missing, the build still succeeds but the UI is
English only.

### Packaging

Produce a directory with the Qt runtime bundled alongside the executable:

```bash
cmake --install build/release --prefix dist
```

## Layout

```
.
├── CMakeLists.txt          # Build definition (Qt6::Widgets / AUTOMOC / deploy / tests)
├── CMakePresets.json       # release and debug presets
├── run.ps1                 # Build & launch script for Windows
├── src/
│   ├── main.cpp            # Entry point and command line parsing
│   ├── body.h              # Data for a single body
│   ├── simulation.h/.cpp   # Forces, integrators, presets, conserved quantities
│   ├── simulationview.h/.cpp  # Rendering, plus mouse control of the view and the bodies
│   ├── mainwindow.h/.cpp   # UI and the timer-driven frame update
│   └── i18n.h/.cpp         # Loading and switching translations
├── i18n/                   # Translation sources (.ts)
├── resources/              # Icon (app.ico) and the Windows resource script
├── tools/make_icon.ps1     # Icon generator
├── tests/                  # Qt Test suite
└── .github/workflows/      # Build & test CI for Windows and Linux
```

Everything except the entry point lives in a static library, `three-body-core`, which both
the application and the tests link against. `Simulation` itself has no GUI dependency.

## Icon

`resources/app.ico` is generated from code (`tools/make_icon.ps1`) rather than checked in
as an opaque binary. It draws the figure-eight motif — a Gerono lemniscate
`x = cos t, y = sin(2t)/2` with three bodies on it — at six resolutions from 16 to 256 px
and packs them into a single ICO. To regenerate it:

```powershell
pwsh tools/make_icon.ps1
```

It is used as the executable icon on Windows (via `resources/app.rc`) and as the window
icon on every platform (via the Qt resource system).

## License

[MIT](LICENSE)
