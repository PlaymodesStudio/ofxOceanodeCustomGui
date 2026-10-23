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
