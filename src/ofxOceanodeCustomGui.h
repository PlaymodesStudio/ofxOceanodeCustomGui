#pragma once
#include "ofxOceanodeCustomGuiService.h"

class ofxOceanode;

namespace ofxOceanodeCustomGui {
// Call after oceanode.setup(), before loading presets. Idempotent.
void setup(ofxOceanode& oceanode);
// Registers the snapshot node and enables this canvas, its existing macros,
// and future containers using the same registry.
void attach(ofxOceanodeContainer& container);
ofxOceanodeCustomGuiService& get(ofxOceanodeContainer& container);
}
