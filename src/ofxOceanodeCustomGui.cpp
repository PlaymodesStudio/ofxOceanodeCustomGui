#include "ofxOceanodeCustomGui.h"
#include "ofxOceanode.h"
#include "ofxOceanodeNodeRegistry.h"
#include "ofxOceanodeNodeMacro.h"
#include "customGuiSnapshots.h"
#include <stdexcept>

namespace ofxOceanodeCustomGui {
void attach(ofxOceanodeContainer& container) {
    auto registry = container.getRegistry();
    registry->registerModel<customGuiSnapshots>("Custom GUI");
    registry->customGuiFactory = [](ofxOceanodeContainer& owner) {
        return std::make_unique<ofxOceanodeCustomGuiService>(owner);
    };
    if(!container.getCustomGuiExtension()) {
        auto service = std::make_unique<ofxOceanodeCustomGuiService>(container);
        if(!container.getPresetStoragePath().empty()) service->loadPreset(container.getPresetStoragePath());
        container.setCustomGuiExtension(std::move(service));
    }
    for(auto* node : container.getAllModules())
        if(auto* macro = dynamic_cast<ofxOceanodeNodeMacro*>(&node->getNodeModel()))
            attach(*macro->getContainer());
}
void setup(ofxOceanode& oceanode) { attach(*oceanode.getContainer()); }
ofxOceanodeCustomGuiService& get(ofxOceanodeContainer& container) {
    auto* service = dynamic_cast<ofxOceanodeCustomGuiService*>(container.getCustomGuiExtension());
    if(!service) throw std::logic_error("Custom GUI is not attached. Call ofxOceanodeCustomGui::setup(oceanode) before loading presets.");
    return *service;
}
}
