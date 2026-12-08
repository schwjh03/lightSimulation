# Light Lab 2D

A native C++17 optics sandbox for Windows and Linux. Aim a laser, draw mirrors and walls,
and place glass prisms to refract and disperse light. Includes a dark optical
bench, metal laser housings, glowing beams, glass faces, and editable hardware.
Measure spectra with detectors, compare materials, and divide light with beam splitters.
Uses the bundled raylib 5.5 library.

## Start

This repository contains source code. Follow **Build and Test** below to build
and launch it on 64-bit Windows, or use the **Native Linux** instructions below.
Generated executables are not committed.
After building, double-click `LightLab2D.exe` in this folder to run it again.
The build script also writes a copy to `build/LightLab2D.exe`; the built app
needs no separate raylib installation or downloaded runtime DLLs.
The **Scene** group in the left panel contains **Room**, **Relay**, **Blank**,
**Prism demo**, and **Splitter lab** together. Prism demo includes a spectrum
detector; Splitter lab includes a 50/50 splitter and two detectors.
Current work is preserved before switching scenes, and Undo can restore it.
The main window uses larger labels and high-contrast measurement badges.
Text is rendered at the current window resolution to stay sharp when resized.

## Saving and reopening scenes

- **Save / Ctrl+S:** save the active named scene. The first save asks for a name.
- **Save as / Ctrl+Shift+S:** create a separate scene file or choose a new location.
- **Open / Ctrl+O:** browse saved `.lightscene` files and reopen one later.
- The default folder is `%LOCALAPPDATA%\LightLab2D\scenes`. Each scene has its own
  file. The active name appears in the title/status bar; `*` indicates unsaved edits.
- Before a starter or saved scene replaces the workspace, edited unnamed work is
  automatically saved with a unique timestamped name. Changes to a named scene are
  saved back to that scene. If preserving the work fails, switching is cancelled.
- Normal exit preserves current work and restores the active scene next time.
- The old single-file save is imported as **Recovered scene** on the first start.
  `scene.txt` remains a recovery file, separate from your named scene collection.
- Cancelling Open or Save As leaves the workspace intact. Named saves use an
  atomic file replacement, keeping the previous file if replacement fails.

## Controls

- **Select:** drag the light, a surface, or either endpoint of a surface.
- **Add laser (L):** choose the placement tool, then click the canvas. Drag while
  placing to set the initial direction. Add up to 16 independent lasers.
- The sidebar lists your lasers and their colors. Click a laser on the canvas or
  in this list to open its own movable inspector. Scroll the list if it is long.
- Each laser has its own color, direction, spread, ray count, reflection limit,
  Laser/Point mode, and sweep setting. You can delete individual lasers and Undo
  placement, edits, or deletion. A scene can also contain no lasers.
- Double-clicking an object opens its own movable desktop inspector: laser, prism,
  splitter, mirror, wall, or detector. Drag its title bar outside the app or onto
  another monitor. Several inspectors can stay open while you edit the workspace.
  Closing an inspector keeps the object; double-click it again or use the selection
  area's **Open** button to reopen it. Changes from inspector controls support Undo.
- Drag the small dot in front of a beam source to aim it.
- **Laser wall:** choose **Laser wall** beside Laser in the sidebar, then click to
  place a bar of parallel beams. Drag while placing to aim it. Double-click for
  **Width (cm)**, direction, beam count and color. Drag the bar to move it; its aim
  handle rotates it. It counts as one source and supports Save, Delete and Undo.
  Place it before a converging lens; use a narrow width for a clear paraxial focus.
  Spherical aberration is retained for wider bundles. Existing laser inspectors
  also offer Laser wall mode. `make ARGS=--laser-wall` opens a focusing example.
- **Mirror / Wall:** drag on the canvas to add a reflective or absorbing segment.
- **Prism (P):** click to place a triangular glass prism, or drag from its center
  to one corner to choose its size and orientation. Placement returns to Select.
- Click a prism and drag its body to move it. Drag any of its three corner handles
  to resize and rotate it. Delete, Undo, and Save all work with prisms.
- Double-click a prism to open its object inspector: change its **apex angle**, rotation,
  size, and material (**flint**, **crown**, or an illustrative **water model**).
- **Metric dimensions:** all physical length controls (lens length and center thickness,
  prism radius, and mirror/wall/splitter/detector length) display **cm** with two decimal
  places. The bench is **100 × 70.4 cm**; 10 internal world units represent 1 cm.
  Pointer coordinates also display cm. The same scale applies to positions, curvature
  radii, and thickness throughout ray tracing; saved scenes retain their layouts.
  Angles display degrees, refractive index is dimensionless, and wavelengths remain
  in nm (converted to micrometers for the glass dispersion coefficients).
- **Lens dropdown:** to the right of Detector, choose Biconvex, Plano-Convex,
  Biconcave, Plano-Concave, or positive/negative Meniscus. Click to place; drag
  while placing to size and rotate. Drag the body to move it. Double-click the
  lens to open its inspector with **Length** (aperture), **Thickness** (center thickness), rotation,
  material and **Flip** controls. Thickness moves the spherical faces apart
  independently of aperture; its minimum keeps a finite glass rim.
  Material buttons show **n at 589 nm**. The **n** slider adjusts it from 1.000
  to 2.500; selecting a preset resets it to that material’s index. Custom indices
  retain the selected material’s dispersion and are saved with the lens.
  Flip reverses the actual glass geometry. Curved faces use exact spherical
  intersections and Snell refraction, with dispersion, Fresnel reflections and
  total internal reflection handled just like other glass objects.
- **Splitter (S):** draw a segment, then select it to adjust reflected/transmitted
  power with a slider or the 25%, 50%, and 75% presets. Its endpoints and body can
  be dragged like a mirror. The ideal splitter divides power without absorption.
- **Detector (D):** draw a receiving segment. It absorbs incoming light from both
  sides. Its badge reports received power as a percentage of the source. Double-click
  it to open a separate inspector window with the live spectrum, relative
  band heights, and peak or balanced bands. Drag its title bar anywhere on the
  desktop, including outside the main application or onto another monitor, and
  resize it using the window borders. Multiple detectors can stay open at once
  while you edit other objects. Closing a readings window leaves its detector
  intact; double-click that detector again or use **Open** in the selection area to
  reopen it. Window positions/sizes are remembered for the current app session.
  Hover a spectrum bar to read that band's wavelength and share of total emitted power.
- **Glass reflections:** in a glass object's inspector, toggle partial Fresnel reflections
  at all glass interfaces. Total internal reflection still works when disabled.
- **Grid:** show or hide the animated dot grid. The dots always move while the grid is visible.
- **Laser color:** choose among yellow, red, green, cyan, purple, white, and blue
  in that laser's inspector. The color label identifies the chosen spectrum.
- **Lense testing:** all six lens variants (including both meniscus types), with one fan-shaped laser beam.
- **Prism demo:** a narrow white beam, a glass prism, and a detector, ready to experiment with.
- **Room / Relay / Blank / Prism demo / Splitter lab:** choose a starter scene.
- **Laser / Point:** in a laser's inspector, switch between a beam and light emitted in all directions.
  Zero spread gives a sharp laser; increasing spread produces a fan of rays.
- Adjust direction, spread, ray count, reflections, color, and sweep in each laser's inspector.
- **Sweep** animates only that laser's direction. **Surface normals** shows sample hit normals.
- Select any object, then use the trash icon or Delete to remove it.
- Use the labeled **Open**, **Save**, and **Save as** buttons in the top toolbar.

| Key | Action |
| --- | --- |
| V / M / B / P / S / D | Select / Mirror / Wall / Prism / Splitter / Detector |
| L | Add laser |
| Ctrl+Z | Undo, up to 40 edits |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save as a separate scene |
| Ctrl+O | Open a saved scene |
| Delete / Backspace | Delete selected object, including a laser |
| G / N | Toggle grid / surface normals |
| Space | Toggle the selected laser's sweep |
| Escape | Cancel drawing and return to Select |
| F11 | Toggle borderless fullscreen |

Named scenes default to `%LOCALAPPDATA%\LightLab2D\scenes`, not the program folder.
You can also choose another folder in the file dialog. Recovery/session information
lives in `%LOCALAPPDATA%\LightLab2D`.
The scene supports 16 lasers, 64 segments (mirrors, walls, splitters, or detectors),
16 glass objects (prisms and lenses), and up to 240 initial ray directions / 12 reflections per laser. Version 9
saves preserve laser-wall width and mode, independent lens thickness, custom refractive indices, lens shapes and flipped orientations along with all laser settings.
Version 9 also preserves custom source wavelengths and up to 32 ruler/protractor measurements.
Existing versions 1 through 8 still load; versions 1 through 3 retain their original single laser. Tests and screenshot sessions do not
change your saved scene.

## Build and Test

The current app targets **64-bit Windows** and uses native Windows inspector
windows. Build it with the **MSYS2 UCRT64** C++17 compiler and GNU Make.
The raylib headers, license, and Windows x64 static library are included in
`vendor`; SFML is no longer required.

1. Install [Git for Windows](https://git-scm.com/downloads/win) and
   [MSYS2](https://www.msys2.org/) if needed.
2. Open the **MSYS2 UCRT64** terminal and install the tools:

   ```sh
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make
   ```

3. In PowerShell, clone the `test` branch and start the app:

   ```powershell
   git clone --branch test https://github.com/schwjh03/lightSimulation.git
   cd lightSimulation
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\make.ps1
   ```

The wrapper and build script find tools on PATH, then try the standard MSYS2
location `C:\msys64\ucrt64\bin`. For a custom MSYS2 location, add its `ucrt64\bin`
folder to PATH first. The execution policy option above applies only to that
PowerShell process. No permanent policy change or administrator rights are needed
to build. Package details: [GCC](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-gcc)
and [GNU Make](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-make).

With the tool folder on PATH, you can also run GNU Make directly from this folder.
MSYS2 calls it `mingw32-make`; installations named `make` use the same targets.

```powershell
mingw32-make                 # Build and launch
mingw32-make build           # Build only
mingw32-make test            # Build and run all checks
mingw32-make ARGS=--prism    # Build and launch the prism demo
```

### Native Linux

Install a C++17 compiler, Make, CMake, curl, pkg-config, OpenGL and X11 development
packages, plus Zenity for Open / Save As dialogs. On Debian/Ubuntu:

```sh
sudo apt install build-essential cmake curl pkg-config libgl1-mesa-dev libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev zenity
make build                 # Build ./LightLab2D
make                       # Build and launch natively
make ARGS=--prism          # Launch the prism demo
make test-core             # Optics and scene tests; no display required
make test                  # Also run the rendered UI checks; requires a desktop
```

For faster Linux builds:

```bash
make full                  # Incremental parallel build and launch (4 jobs)
make full JOBS=8            # Use 8 parallel jobs
make -j4 build             # Incremental build without launching
make rebuild               # Delete saved app data, rebuild and launch
make clean                 # Remove app/test objects and binaries; keep raylib/results
```

`make rebuild` resets the app's local data before rebuilding: this deletes saved
scenes, recovery/session files, and notebook observations in
`$XDG_DATA_HOME/LightLab2D` (when absolute) or `~/.local/share/LightLab2D` on Linux,
and `%LOCALAPPDATA%\LightLab2D` on Windows. It then launches a fresh session.
Use `make full` to keep saved work. The raylib build cache is retained on Linux.

Linux builds compile each changed `.cpp` file separately and track its included
headers automatically. Unchanged objects are reused across the app and test
executables. Compiler/linker flag changes invalidate the relevant outputs, and
the root executable is copied only when it changes. `make full` no longer cleans
first. The Windows branch retains its PowerShell build workflow; its compilation
is still a full application build.

The Makefile uses an installed raylib from `pkg-config` when available. Otherwise,
it downloads raylib 5.5 on the first build and builds a native static library under
`build/`; this first build needs internet access. The bundled Windows archive is
only used on Windows. Compiler and linker flags can be overridden as usual.
Linux inspectors use independent X11 windows with clickable controls and live
detector spectra. An X11 desktop or XWayland is required. The Win32-specific
window checks run only on Windows; Linux runs X11 inspector lifecycle checks
alongside the shared UI checks.
Scenes and session data live under `$XDG_DATA_HOME/LightLab2D`, defaulting to
`~/.local/share/LightLab2D`. Open and Save As launch Zenity; cancelling keeps the
current scene intact.

On Windows, the Makefile uses the build script below. Close the app before rebuilding its
executable; the test target leaves the published executable alone so it can stay open.
You can also call the script directly:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test -NoPublish
```

### Running the test suite

Install Python 3.8 or newer, then run from the repository root:

```bash
python3 scripts/run_tests.py                   # Build and run everything
python3 scripts/run_tests.py --suite core      # Optics and save/load; no display
python3 scripts/run_tests.py --suite gui       # UI, native windows and notebook
python3 scripts/run_tests.py --no-build        # Reuse existing test executables
python3 scripts/run_tests.py --headless        # Linux virtual display via Xvfb
python3 -m unittest discover -s tests -p 'test_*.py'  # Check runner and incremental builds
```

On Windows, use `python` instead of `python3`; the runner invokes `build.ps1`
with the existing MinGW toolchain. Windows graphical tests require a desktop
session. Linux headless tests require `xvfb` and `xauth` (for example,
`sudo apt install xvfb xauth` on Ubuntu/Debian), plus the normal build/OpenGL
prerequisites. If `DISPLAY` is absent, the runner automatically tries Xvfb.
An inaccessible desktop produces a failure; tests are never silently skipped.

`make test` uses the same runner. On Linux, `make test-core` and `make test-gui`
run individual groups. The suite builds into `build/` without replacing the
published app, and uses test sessions and temporary scene libraries rather
than your saved experiments. Each run has its own directory under
`build/test-results/`, containing console logs, graphical check reports,
`summary.json`, and a CI-compatible `junit.xml`. The final console line gives
that directory. Old reports cannot make a new run pass.

The runner returns exit code 0 only when every requested group passes. Build
failures stop the run; other failed groups do not prevent independent groups
from running. Each test process has a 180-second timeout; override it with
`--timeout 300`. Builds have a separate 900-second limit (`--build-timeout`).
Notebook coverage includes autosaving, clear/delete behavior, clearing the last
observation, independent notebook undo, preserving captured data, and report
export. Linux and Windows run their respective native-window checks; Windows
also checks the floating Study/Notebook panels.

The test command checks optical geometry and save/load, then drives the actual
rendered UI with simulated pointer input. Its `gui/` results folder contains
`ui-checks.txt`, `detector-window-checks.txt`, and `education-checks.txt`.
The tests cover Snell's law, wavelength-dependent bending, total internal
reflection, spectral mixtures, mirror/wall interactions, old and new save files,
and prism placement, moving, sizing, rotation, deletion, and undo through the UI.
They also check detector power normalization, cascaded splitter conservation,
Fresnel reflections, material/apex controls, and animated-grid visibility.
Native object window checks cover desktop movement, negative monitor coordinates,
resizing, live updates, close/reopen, multiple windows, deletion, Undo, and editing
all object types. Named-scene tests cover independent files, auto-save on switching,
Save As copies, reopening, migration, invalid files, and restoring save destinations.
Their report is included in each suite run’s `gui/` results folder.

For reproducible previews without loading or replacing your saved scene:

```powershell
.\LightLab2D.exe --prism --capture build/prism.png
.\LightLab2D.exe --prism --color 4 --capture build/purple.png
.\LightLab2D.exe --prism --small --capture build/small-prism.png
.\LightLab2D.exe --prism --inspect-detector --capture build/detector.png
.\LightLab2D.exe --splitter --inspect-splitter --capture build/splitter.png
.\LightLab2D.exe --multi --inspect-laser --capture build/multiple-lasers.png
```

`--color` accepts the swatch index (0 yellow, 1 red, 2 green, 3 cyan, 4 purple,
5 white, 6 blue). `--prism` starts an isolated demo session; close it without
changing the normal saved scene.
`--splitter` selects the splitter lab. `--inspect-prism`, `--inspect-detector`,
and `--inspect-splitter` open the corresponding object inspector for previews.
`--multi` creates an isolated three-laser preview; `--inspect-laser` opens the first laser's inspector.
Inspector captures also write a `.object.bmp` companion image for the separate window.
`--background-time 10` starts the moving dots ten seconds into their animation.

## Study tools and experiments

- **Duplicate / Ctrl+D:** copy the selected source, lens, prism, mirror, wall,
  splitter, detector, or measurement. The copy keeps its settings and receives
  its own identity. Drag it to position it. Scene capacity limits still apply.
- **Redo / Ctrl+Y / Ctrl+Shift+Z:** redo an undone edit, including scene changes.
  A new edit clears the redo branch. Undo and Redo restore the correct named
  scene destination as well as the scene itself.
- **Study** opens three tabs in its own resizable desktop window. Move its
  title bar anywhere on your desktop, including another monitor. The canvas
  stays usable while the window is open. **Dock** returns it to the main app;
  **Pop out** makes it a separate window again. Docked Study panels can also
  be moved by dragging their heading.
  **Source** selects an individual laser's wavelength from 400 to 700 nm,
  including 1 nm adjustment buttons. Its color and refraction use that actual
  wavelength. Color swatches restore the original single or mixed spectrum.
  The separate laser inspector also has a wavelength control.
- In **Ray**, choose **Pick a ray** and click a visible beam. Its endpoint is
  the selected interaction. The panel displays the actual indices, angles,
  power split, and calculation from the traced path. **Back** follows the
  parent, **Next** follows the main or transmitted child, **Branch** follows
  the reflected child when present, and **Start** returns to the source.
  Numbered highlights show the route to the current interaction. Total internal
  reflection, absorption, detector hits, and bench exits have explanations too.
  Scroll over the physics explanation to read the full calculation. Floating
  panels render text at the window's actual resolution for sharper resizing.
- In **Measure**, drag to draw a ruler. A protractor needs three clicks:
  vertex, first arm, second arm. Return to **Select** to move a measurement or
  drag its endpoints. Duplicate, Delete, Undo, Redo, Save and Open all work with
  measurements. Rulers use cm and protractors show the smaller 0–180 degree angle.
- **Focal-point markers** show the front and back focal points for isolated
  lenses in air. They use the thick-lens model, actual orientation, and the
  selected single source wavelength, or 589 nm for a mixed source. Diverging
  lenses have virtual focal points. These are paraxial predictions; wide beams
  can miss them because of spherical aberration. Off-bench markers are clipped.
- **Notebook** records an experiment title, hypothesis, notes and conclusion.
  It also opens in a separate resizable window, with **Dock** / **Pop out**.
  Both windows remember their desktop position when reopened during a session.
  **Capture screen** attaches a clean screenshot, a restorable scene,
  exact settings, ruler/protractor values, focal data when enabled, the selected
  ray explanation, and detector spectrum CSV. Later scene changes do not alter
  captured data. Up to 40 observations are retained.
  Capturing or selecting an observation with numbered tabs loads its text
  into the fields. Changes save automatically as you type, including deletions
  within a text field. Screenshots and captured readings stay unchanged.
  **New observation** creates and selects a blank tab immediately. Write its text
  and use **Capture screen** to attach the current bench.
  **Delete** removes the selected record, including its attachments. When only
  one observation remains, Delete clears its text instead. **Clear** empties the
  title, hypothesis, notes and conclusion while keeping the observation and its
  captured data. **Undo** reverses the last clear or delete, supporting the last
  10 actions in this session independently of simulation undo. At the
  40-observation limit, delete a record before restoring a deleted record.
- Drafts and observations are stored beside the scene library in
  `experiments.labbook` and restored on the next launch. Text fields support
  Tab, arrow keys, Home/End, selection with Ctrl+A, and clipboard shortcuts.
  **Capture screen** attaches the current bench screenshot, scene and readings to
  the selected note. Clicking it again replaces that note's capture while keeping
  its text. Use **New observation** then **Capture screen** for another note.
  **Export class report** uses each note's attached screen and captured data;
  changing the live bench later does not change the exported note's capture.
  Open it in a browser and use Print to save a PDF for a class report.

`--study`, `--study-tools`, `--study-source`, and `--notebook` open the
corresponding panels at startup. They can be combined with an isolated demo and
`--capture` for reproducible previews. Education checks run with `make test` and
write `education-checks.txt` in the suite run’s `gui/` results folder.

## Source Map

| File | Responsibility |
| --- | --- |
| `src/main.cpp` | Entry point; hands control to the window runner. |
| `src/runtime.cpp` | Opens the window, scales mouse coordinates, runs frames, and cleans up. |
| `src/scene.hpp` | Plain data types for the light, surfaces, prisms, presets, and scene. |
| `src/scene.cpp` | Creates starter scenes and validates scene files when loading. |
| `src/optics.hpp` | Describes a traced ray segment and the tracing API. |
| `src/optics.cpp` | Wavelength spectra, glass dispersion, Snell refraction, and nearest-hit tracing. |
| `src/app.hpp` | Declares application state and editing operations. |
| `src/app.cpp` | Handles dragging, drawing, keyboard input, undo, and saving. |
| `src/ui.hpp` / `src/ui.cpp` | Small reusable buttons, sliders, checkboxes, fonts, and tooltips. |
| `src/renderer.cpp` | Draws the toolbar, inspector, optical canvas, and status bar. |
| `src/study.cpp` | Study controls, ray walkthrough, measurements, duplication, redo, and notebook editing. |
| `src/education.hpp` / `src/education.cpp` | Focal predictions, interaction explanations, notebook storage and report export. |
| `src/education_windows.cpp` | Independent desktop Study and Notebook windows with shared live controls. |
| `src/detector_windows.cpp` | Independent native inspectors for every object type, editable controls, and detector spectra. |
| `src/scene_library.cpp` | Named scene files, protected scene switching, recovery migration, and save contexts. |
| `src/scene_dialogs.cpp` | Native Open / Save As file dialogs. |
| `src/native_windows.hpp` | Isolates Windows declarations from raylib's API names. |
| `tests/optics_tests.cpp` | Deterministic reflection and scene-file tests. |
| `tests/ui_checks.hpp` / `tests/ui_checks.cpp` | Scripted interaction checks through the UI. |
| `tests/detector_window_checks.cpp` | Tests actual desktop detector windows and their lifecycle. |
| `tests/scene_library_tests.cpp` | Tests named saves, reopening, migration, recovery protection, and scene switching. |
| `tests/education_checks.cpp` | Tests educational physics, history, reports, measurements, and floating panels. |
| `build.ps1` | Compiles and links the program; optionally runs the tests. |
| `Makefile` | Incremental Linux compilation, parallel full builds, and build/test/clean targets. |
| `tests/test_build.py` | Checks incremental builds, dependency tracking, flag changes, and cache preservation. |
| `make.ps1` | Finds GNU Make on PATH or in the standard MSYS2 installation. |

## How a Frame Works

1. `runtime.cpp` reads the mouse and converts window coordinates to the logical
   1280 x 800 layout. The layout scales uniformly when you resize the window.
2. `App::update` processes editing input and advances the sweep and background animations.
3. `App::render` draws the controls, which apply changes to the scene.
4. `traceScene` emits directions and the selected source's wavelength bands.
   `traceRay` finds the nearest segment, prism face, or canvas boundary.
5. Walls, detectors, and boundaries stop a ray. Mirrors reflect it. Splitters spawn
   reflected and transmitted branches. A prism refracts each
   wavelength at entry and exit using Snell's law and a wavelength-dependent
   glass index, with optional unpolarized Fresnel reflection branches. Above the
   critical angle, glass reflects all power internally.
6. The ray advances a tiny distance past the hit to avoid hitting the same surface
   repeatedly through floating-point rounding. Mirror and internal reflections
   share the reflection limit; ordinary transmission has its own 64-step limit.
   When prisms overlap, the last placed prism determines the medium in the overlap.
7. The renderer draws one unsplit input beam, the transmitted spectral components,
   transparent prisms, metal laser and mirror hardware, and editing handles.
8. Detector readings sum arriving spectral power before display gain is applied.
   Each laser contributes equal emitted power. Detector percentages are relative
   to the combined emitted power of all lasers, and spectra sum arriving bands.

## Academic experiments

See [ACADEMIC_GUIDE.md](ACADEMIC_GUIDE.md) for unit conventions, signed lens
curvatures, thick-lens focal formulas, reproducible experiment setup, analytical
validation coverage and model limitations. Lens inspectors show R1/R2 and the
signed effective paraxial focal length at 589 nm; this differs from back focal
distance. This educational geometric-optics model is not a calibrated instrument.

## Spectral model

Flint and crown glass use the Sellmeier coefficients for **SCHOTT N-SF11** and
**N-BK7**. The water option uses an approximate Cauchy model. Refraction angles
depend on wavelength, material, and the prism's actual apex geometry. Sources contain:

| Source | Wavelengths in the simulation |
| --- | --- |
| Yellow / red / green / blue laser | A single band at 589 / 650 / 532 / 460 nm |
| Cyan mixture | Blue (485 nm) + green (532 nm) |
| Purple mixture | Violet (440 nm) + red (650 nm) |
| White light | 15 equal-weight samples, 420-700 nm |

A prism separates wavelengths already present; it does not turn a red laser
into a rainbow. Cyan and purple are explicitly modeled mixtures. A display
color alone does not uniquely determine a real light source's spectrum.

Reference: [SCHOTT N-SF11 glass data](https://us.shop.schott.com/advanced-optics/en/Optical-Glass/N-SF11/c/glass-N-SF11),
[SCHOTT N-BK7 glass data](https://us.shop.schott.com/advanced-optics/en/Optical-Glass/SCHOTT-N-BK7/c/glass-SCHOTT%20N-BK7%C2%AE),
[Fresnel equations](https://www.rp-photonics.com/fresnel_equations.html),
[UCSB prism dispersion demonstration](https://web.physics.ucsb.edu/~lecturedemonstrations/Composer/Pages/80.21.html).

This is sampled geometric optics: displayed RGB hues, beam glow, and brightness
are illustrative and use display gain for legibility. Mirror reflection loses 18%
power; glass interfaces divide power using the unpolarized Fresnel equations when
enabled. Detector values use the underlying power, not displayed brightness.
The solver prunes branches below 0.05% of an individual wavelength's initial power,
limits each wavelength/direction to 256 segments, and bounds the scene to about
120,000 segments. Dense setups can undercount weak or truncated paths. The model
does not simulate diffraction, interference, or evolving polarization. Mirrors
reflect on both sides; detectors and splitters also work from either side.

For an easy code-reading order, start with `scene.hpp`, then `optics.cpp`, then
`app.cpp`. The window and drawing code are separate from the optical calculations.
