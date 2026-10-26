# ofxOceanodeCustomGui

Optional custom panels, editor, widgets and GUI snapshots for
[ofxOceanode](https://github.com/PlaymodesStudio/ofxOceanode).
Requires the core version with `ofxOceanodeCustomGuiExtension`.
Dependencies: `ofxOceanode` and `ofxImGui`. Install beside them in the
openFrameworks `addons` folder, add `ofxOceanodeCustomGui` to `addons.make`, and
regenerate the application project.

```cpp
#include "ofxOceanodeCustomGui.h"

void ofApp::setup() {
    oceanode.setup();
    ofxOceanodeCustomGui::setup(oceanode);
    // Load presets after attachment.
}
```

Setup is explicit and idempotent. It registers **CustomGui Snapshots**, attaches
existing canvases and macros, and enables new macros through their shared node
registry. Linking the addon without attaching it leaves the feature disabled.
For a standalone container use `ofxOceanodeCustomGui::attach(container)`.

Access panel, widget and snapshot operations through the canvas's service:

```cpp
auto& gui = ofxOceanodeCustomGui::get(*oceanode.getContainer());
auto& panel = gui.createCustomGuiPanel("Performance");
gui.openCustomGuiPanel(panel.id, true);
```

Panel layouts, widget registration and snapshot storage live entirely in this
addon. Core retains generic parameter access, custom node drawing callbacks,
Scope and small lifecycle/menu/history hooks. The feature's original JSON
formats and identifiers remain compatible.

Without the addon, core still loads and runs the available graph. GUI documents
and unavailable snapshot-node metadata survive saves and Save As, so reloading
with this addon restores the feature. Snapshot recall is inactive while absent;
structural edits made without the addon do not remap its GUI references.

See `ofxOceanode/docs/custom-gui-addon.md` for migration notes and regression
commands. Programmatic GUI methods moved from the core container to
`ofxOceanodeCustomGuiService`. Widget contexts expose that service through
`context.container`; use `context.container.getContainer()` for core operations.

Snapshot morphing is available in each panel's **Snapshot Morph** section and
in the **CustomGui Snapshots** node/window. Select **Morph A** and **Morph B**,
then drive **Morph** from 0 to 1. Slots retain CustomGui's existing zero-based
parameter values (the UI labels start at 1); -1 means no selection.

Enable **Morph Glide** / **Glide** to make recalls from panels, snapshot matrices
and the node glide from the current values over **Morph Time**. Time is in
seconds or beats at the canvas tempo. A new recall starts from the current
intermediate values; changing the A/B morph takes over from a running glide.
**Morph Curve** offers Linear, Ease, Exp and Log, and **Morph Switch** chooses
when integers, toggles and text switch: start, middle or end. Float controls,
float vectors and colors interpolate; positive frequency/rate/time controls use
logarithmic interpolation, following the box synth snapshot behavior. Connected
inputs take precedence, and Scope widgets are excluded. A stored intermediate
blend becomes a regular snapshot.

Morph settings are saved with each panel's snapshot bank. Loading a preset
restores those settings and the preset's parameter values without starting a
morph. Existing banks default to immediate recall. This addon has no
SuperCollider dependency; synth-specific DSP crossfades remain in the synths.

Native checks (with sibling `ofxOceanode` and `ofxImGui` installed):

```sh
PYTHONDONTWRITEBYTECODE=1 python3 tests/snapshot_morph_regression.py
PYTHONDONTWRITEBYTECODE=1 python3 ../ofxOceanode/tests/custom_gui_addon_regression.py --with-addon
python3 ../ofxOceanode/tests/integration_compile.py --custom-gui "$PWD"
```
