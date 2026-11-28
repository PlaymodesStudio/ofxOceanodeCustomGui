#include "ofxOceanodeCustomGuiService.h"
#include "CustomGui/ofxOceanodeCustomGuiWidgetRegistry.h"
#include "CustomGui/ofxOceanodeCustomGuiWidgets.h"
#include "Nodes/MacroRouterValueDispatch.h"
#include "Nodes/MacroSnapshotSystem.h"
#include "Nodes/ofxOceanodeNodeModel.h"
#include "PresetSaveCleanup.h"
#include "imgui.h"
#include "CustomGui/ofxOceanodeCustomGuiSnapshotMorph.h"
#include "ofxOceanodeShared.h"
#include <algorithm>
#include <set>
#include <cstdio>

ofxOceanodeCustomGuiService::ofxOceanodeCustomGuiService(ofxOceanodeContainer& owner) : owner(owner)
{
    snapshotUpdateListener = ofEvents().update.newListener([this](ofEventArgs&) {
        updateSnapshotMorphs(ofGetElapsedTimef());
    });
}

void ofxOceanodeCustomGuiService::invalidateCustomGuiMembershipIndex()
{
    customGuiMembershipIndexDirty = true;
}

void ofxOceanodeCustomGuiService::invalidateCustomGuiParameterPathCache()
{
    customGuiParameterPathCache.clear();
}


ofJson ofxOceanodeCustomGuiService::getCustomGuisJsonForReview() const{
    return customGuiPanelsToJson(customGuiPanelsData);
}

ofJson ofxOceanodeCustomGuiService::getCustomGuiSnapshotsJsonForReview() const{
    std::vector<CustomGuiSnapshotBank> sanitizedBanks;
    for(auto bank : customGuiSnapshotBanks){
        if(bank.customGuiId.empty()) continue;
        const CustomGuiPanelData* panel = getCustomGuiPanelData(bank.customGuiId);
        if(panel == nullptr) continue;
        bank.customGuiName = panel->name;
        bank.snapshots.erase(std::remove_if(bank.snapshots.begin(), bank.snapshots.end(), [](const CustomGuiSnapshotData& snapshot){
            return snapshot.id.empty() || snapshot.parameterValues.empty();
        }), bank.snapshots.end());
        for(size_t i = 0; i < bank.snapshots.size(); ++i){
            if(bank.snapshots[i].slot < 0) bank.snapshots[i].slot = static_cast<int>(i);
        }
        std::sort(bank.snapshots.begin(), bank.snapshots.end(), [](const CustomGuiSnapshotData& a, const CustomGuiSnapshotData& b){
            return a.slot < b.slot;
        });
        if(!bank.snapshots.empty()) sanitizedBanks.push_back(std::move(bank));
    }
    return customGuiSnapshotBanksToJson(sanitizedBanks);
}


void ofxOceanodeCustomGuiService::saveCustomGuis(const std::string& presetPath)
{
    pruneCustomGuiParameters();
    customGuiStoragePath = presetPath;
    customGuisDirty = !oceanodePresetSave::saveJson(getCustomGuiFilePath(presetPath), customGuiPanelsToJson(customGuiPanelsData));
}

void ofxOceanodeCustomGuiService::saveCustomGuiSnapshots(const std::string& presetPath)
{
    customGuiStoragePath = presetPath;
    std::string filePath = getCustomGuiSnapshotsFilePath(presetPath);

    std::vector<CustomGuiSnapshotBank> sanitizedBanks;
    sanitizedBanks.reserve(customGuiSnapshotBanks.size());
    for(auto bank : customGuiSnapshotBanks){
        if(bank.customGuiId.empty()) continue;
        const CustomGuiPanelData* panel = getCustomGuiPanelData(bank.customGuiId);
        if(panel == nullptr) continue;

        bank.customGuiName = panel->name;
        bank.snapshots.erase(std::remove_if(bank.snapshots.begin(), bank.snapshots.end(), [](const CustomGuiSnapshotData& snapshot){
            return snapshot.id.empty() || snapshot.parameterValues.empty();
        }), bank.snapshots.end());
        for(size_t i = 0; i < bank.snapshots.size(); i++){
            if(bank.snapshots[i].slot < 0) bank.snapshots[i].slot = (int)i;
        }
        std::sort(bank.snapshots.begin(), bank.snapshots.end(), [](const CustomGuiSnapshotData& a, const CustomGuiSnapshotData& b){
            return a.slot < b.slot;
        });

        if(bank.snapshots.empty()) continue;
        sanitizedBanks.push_back(std::move(bank));
    }
    customGuiSnapshotBanks = sanitizedBanks;

    if(customGuiSnapshotBanks.empty()){
        if(ofFile::doesFileExist(filePath)) oceanodePresetSave::record(ofFile::removeFile(filePath));
        customGuiSnapshotsDirty = false;
        return;
    }

    customGuiSnapshotsDirty = !oceanodePresetSave::saveJson(filePath, customGuiSnapshotBanksToJson(customGuiSnapshotBanks));
}

void ofxOceanodeCustomGuiService::saveCustomGuis()
{
    if(customGuiStoragePath.empty()) return;
    saveCustomGuis(customGuiStoragePath);
}

void ofxOceanodeCustomGuiService::saveCustomGuiSnapshots()
{
    if(customGuiStoragePath.empty()) return;
    saveCustomGuiSnapshots(customGuiStoragePath);
}

void ofxOceanodeCustomGuiService::markCustomGuisDirty()
{
    customGuisDirty = true;
    invalidateCustomGuiMembershipIndex();
}

void ofxOceanodeCustomGuiService::markCustomGuiSnapshotsDirty()
{
    customGuiSnapshotsDirty = true;
}

void ofxOceanodeCustomGuiService::loadCustomGuis(const std::string& presetPath)
{
    customGuiStoragePath = presetPath;
    std::string filepath = getCustomGuiFilePath(presetPath);
    ofFile file(filepath);
    customGuiPanelsData.clear();
    invalidateCustomGuiMembershipIndex();
    if(!file.exists()){
        rebuildCustomGuiPanels();
        customGuisDirty = false;
        return;
    }

    ofJson json;
    try {
        json = ofLoadJson(filepath);
    } catch(const std::exception& e) {
        ofLogError("ofxOceanodeContainer") << "Error loading custom GUIs: " << e.what();
        rebuildCustomGuiPanels();
        return;
    }

    try {
        customGuiPanelsData = customGuiPanelsFromJson(json);
    } catch(const std::exception& e) {
        ofLogError("ofxOceanodeContainer") << "Error parsing custom GUIs: " << e.what();
        customGuiPanelsData.clear();
    }

    // Widgets without a parameter: kept as they are (Line, Snapshot Matrix and
    // Randomizer used to be dropped here on every load)
    auto isStaticWidgetType = [](CustomGuiWidgetType type){
        return type == CustomGuiWidgetType::Label ||
               type == CustomGuiWidgetType::BackgroundPanel ||
               type == CustomGuiWidgetType::Text ||
               type == CustomGuiWidgetType::Image ||
               type == CustomGuiWidgetType::Line ||
               type == CustomGuiWidgetType::SnapshotMatrix ||
               type == CustomGuiWidgetType::Randomizer;
    };

    std::vector<CustomGuiPanelData> sanitizedPanels;
    sanitizedPanels.reserve(customGuiPanelsData.size());
    for(auto panel : customGuiPanelsData){
        std::set<std::string> widgetNodeNames;
        int parameterWidgetCount = 0;
        int staticWidgetCount = 0;
        std::vector<CustomGuiWidget> sanitizedWidgets;
        sanitizedWidgets.reserve(panel.layout.widgets.size());

        for(auto widget : panel.layout.widgets){
            if(isStaticWidgetType(widget.type)){
                staticWidgetCount++;
                sanitizedWidgets.push_back(std::move(widget));
                continue;
            }

            if(widget.parameterRef.parameterPath.empty()) continue;
            ofxOceanodeAbstractParameter* parameter = findCustomGuiParameter(widget.parameterRef.parameterPath);
            if(parameter == nullptr) continue;

            parameterWidgetCount++;
            if(!widget.parameterRef.nodeDisplayName.empty()){
                widgetNodeNames.insert(widget.parameterRef.nodeDisplayName);
            }else{
                auto* node = owner.getNodeFromParameter(*parameter);
                if(node != nullptr){
                    widget.parameterRef.nodeDisplayName = node->getParameters().getName();
                    widgetNodeNames.insert(widget.parameterRef.nodeDisplayName);
                }
            }
            widget.parameterRef.parameterDisplayName = parameter->getName();
            sanitizedWidgets.push_back(std::move(widget));
        }

        panel.layout.widgets = std::move(sanitizedWidgets);
        if(panel.layout.widgets.empty()) continue;

        const bool looksLikeLegacySingleNodePanel =
            parameterWidgetCount > 0 &&
            staticWidgetCount == 0 &&
            widgetNodeNames.size() == 1 &&
            panel.name == *widgetNodeNames.begin();

        if(looksLikeLegacySingleNodePanel) continue;

        panel.designMode = false;
        sanitizedPanels.push_back(std::move(panel));
    }

    customGuiPanelsData = std::move(sanitizedPanels);
    rebuildCustomGuiPanels();
    customGuisDirty = false;
}

void ofxOceanodeCustomGuiService::loadCustomGuiSnapshots(const std::string& presetPath)
{
    snapshotGlides.clear();
    customGuiStoragePath = presetPath;
    customGuiSnapshotBanks.clear();

    std::string filepath = getCustomGuiSnapshotsFilePath(presetPath);
    ofFile file(filepath);
    if(!file.exists()){
        customGuiSnapshotsDirty = false;
        return;
    }

    ofJson json;
    try {
        json = ofLoadJson(filepath);
    } catch(const std::exception& e) {
        ofLogError("ofxOceanodeContainer") << "Error loading custom GUI snapshots: " << e.what();
        return;
    }

    try {
        customGuiSnapshotBanks = customGuiSnapshotBanksFromJson(json);
    } catch(const std::exception& e) {
        ofLogError("ofxOceanodeContainer") << "Error parsing custom GUI snapshots: " << e.what();
        customGuiSnapshotBanks.clear();
    }

    std::vector<CustomGuiSnapshotBank> sanitizedBanks;
    sanitizedBanks.reserve(customGuiSnapshotBanks.size());
    for(auto bank : customGuiSnapshotBanks){
        if(bank.customGuiId.empty()) continue;
        const CustomGuiPanelData* panel = getCustomGuiPanelData(bank.customGuiId);
        if(panel == nullptr) continue;

        bank.customGuiName = panel->name;
        bank.snapshots.erase(std::remove_if(bank.snapshots.begin(), bank.snapshots.end(), [](const CustomGuiSnapshotData& snapshot){
            return snapshot.id.empty() || snapshot.parameterValues.empty();
        }), bank.snapshots.end());
        for(size_t i = 0; i < bank.snapshots.size(); i++){
            if(bank.snapshots[i].slot < 0) bank.snapshots[i].slot = (int)i;
        }
        std::sort(bank.snapshots.begin(), bank.snapshots.end(), [](const CustomGuiSnapshotData& a, const CustomGuiSnapshotData& b){
            return a.slot < b.slot;
        });
        if(bank.snapshots.empty()) continue;

        bool currentExists = false;
        for(const auto& snapshot : bank.snapshots){
            if(snapshot.id == bank.currentSnapshotId){
                currentExists = true;
                break;
            }
        }
        if(!currentExists){
            bank.currentSnapshotId = bank.snapshots.front().id;
        }

        sanitizedBanks.push_back(std::move(bank));
    }

    customGuiSnapshotBanks = std::move(sanitizedBanks);
    customGuiSnapshotsDirty = false;
}


namespace {
    bool isCustomGuiSnapshotSupportedType(const std::string& type)
    {
        return type == typeid(float).name() ||
               type == typeid(std::vector<float>).name() ||
               type == typeid(int).name() ||
               type == typeid(std::vector<int>).name() ||
               type == typeid(bool).name() ||
               type == typeid(std::vector<bool>).name() ||
               type == typeid(std::string).name() ||
               type == typeid(std::vector<std::string>).name() ||
               type == typeid(ofColor).name() ||
               type == typeid(ofFloatColor).name();
    }

    std::string trimCustomGuiSnapshotName(const std::string& name, const std::string& fallback)
    {
        std::string trimmed = name;
        auto begin = trimmed.find_first_not_of(" \t\n\r");
        auto end = trimmed.find_last_not_of(" \t\n\r");
        if(begin == std::string::npos) trimmed.clear();
        else trimmed = trimmed.substr(begin, end - begin + 1);
        return trimmed.empty() ? fallback : trimmed;
    }
}

std::string ofxOceanodeCustomGuiService::getCustomGuiFilePath(const std::string& presetPath) const
{
    return presetPath + "/custom_guis.json";
}

std::string ofxOceanodeCustomGuiService::getCustomGuiSnapshotsFilePath(const std::string& presetPath) const
{
    return presetPath + "/custom_gui_snapshots.json";
}

std::string ofxOceanodeCustomGuiService::makeUniqueCustomGuiName(const std::string& baseName) const
{
    std::string candidate = baseName.empty() ? "Custom GUI" : baseName;
    auto nameExists = [&](const std::string& name){
        return std::any_of(customGuiPanelsData.begin(), customGuiPanelsData.end(), [&](const CustomGuiPanelData& panel){
            return panel.name == name;
        });
    };

    if(!nameExists(candidate)) return candidate;
    for(int i = 2; ; i++){
        std::string numbered = candidate + " " + ofToString(i);
        if(!nameExists(numbered)) return numbered;
    }
}

std::string ofxOceanodeCustomGuiService::makeCustomGuiId() const
{
    return "custom_gui_" + ofGetTimestampString("%Y%m%d%H%M%S") + "_" + ofToString(ofGetElapsedTimeMicros()) + "_" + ofToString(customGuiPanelsData.size() + 1);
}

std::string ofxOceanodeCustomGuiService::makeCustomGuiSnapshotId() const
{
    return "custom_gui_snapshot_" + ofGetTimestampString("%Y%m%d%H%M%S") + "_" + ofToString(ofGetElapsedTimeMicros());
}

std::string ofxOceanodeCustomGuiService::makeUniqueCustomGuiSnapshotName(const CustomGuiSnapshotBank& bank, const std::string& baseName) const
{
    const std::string candidateBase = baseName.empty() ? "Snapshot" : baseName;
    auto nameExists = [&](const std::string& name){
        return std::any_of(bank.snapshots.begin(), bank.snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
            return snapshot.name == name;
        });
    };

    if(!nameExists(candidateBase)) return candidateBase;
    for(int i = 2; ; i++){
        const std::string numbered = candidateBase + " " + ofToString(i);
        if(!nameExists(numbered)) return numbered;
    }
}

int ofxOceanodeCustomGuiService::getNextAvailableCustomGuiSnapshotSlot(const CustomGuiSnapshotBank& bank) const
{
    int slot = 0;
    while(true){
        bool used = false;
        for(const auto& snapshot : bank.snapshots){
            if(snapshot.slot == slot){
                used = true;
                break;
            }
        }
        if(!used) return slot;
        slot++;
    }
}

void ofxOceanodeCustomGuiService::rebuildCustomGuiPanels()
{
    customGuiPanels.clear();
    for(const auto& panelData : customGuiPanelsData){
        customGuiPanels.push_back(std::make_unique<ofxOceanodeCustomGuiPanel>(*this, panelData.id));
    }
}

CustomGuiPanelData* ofxOceanodeCustomGuiService::getCustomGuiPanelData(const std::string& panelId)
{
    for(auto& panel : customGuiPanelsData){
        if(panel.id == panelId) return &panel;
    }
    return nullptr;
}

const CustomGuiPanelData* ofxOceanodeCustomGuiService::getCustomGuiPanelData(const std::string& panelId) const
{
    for(const auto& panel : customGuiPanelsData){
        if(panel.id == panelId) return &panel;
    }
    return nullptr;
}

CustomGuiSnapshotBank* ofxOceanodeCustomGuiService::getCustomGuiSnapshotBank(const std::string& panelId)
{
    for(auto& bank : customGuiSnapshotBanks){
        if(bank.customGuiId == panelId) return &bank;
    }
    return nullptr;
}

const CustomGuiSnapshotBank* ofxOceanodeCustomGuiService::getCustomGuiSnapshotBank(const std::string& panelId) const
{
    for(const auto& bank : customGuiSnapshotBanks){
        if(bank.customGuiId == panelId) return &bank;
    }
    return nullptr;
}

CustomGuiSnapshotBank* ofxOceanodeCustomGuiService::getOrCreateCustomGuiSnapshotBank(const std::string& panelId)
{
    if(panelId.empty()) return nullptr;
    if(auto* existing = getCustomGuiSnapshotBank(panelId)) return existing;

    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(panel == nullptr) return nullptr;

    CustomGuiSnapshotBank bank;
    bank.customGuiId = panelId;
    bank.customGuiName = panel->name;
    customGuiSnapshotBanks.push_back(std::move(bank));
    return &customGuiSnapshotBanks.back();
}

CustomGuiSnapshotData* ofxOceanodeCustomGuiService::getCustomGuiSnapshotBySlot(const std::string& panelId, int slot)
{
    if(slot < 0) return nullptr;
    CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    if(bank == nullptr) return nullptr;
    for(auto& snapshot : bank->snapshots){
        if(snapshot.slot == slot) return &snapshot;
    }
    return nullptr;
}

const CustomGuiSnapshotData* ofxOceanodeCustomGuiService::getCustomGuiSnapshotBySlot(const std::string& panelId, int slot) const
{
    if(slot < 0) return nullptr;
    const CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    if(bank == nullptr) return nullptr;
    for(const auto& snapshot : bank->snapshots){
        if(snapshot.slot == slot) return &snapshot;
    }
    return nullptr;
}

CustomGuiPanelData& ofxOceanodeCustomGuiService::createCustomGuiPanel(const std::string& requestedName)
{
    CustomGuiPanelData panel;
    panel.id = makeCustomGuiId();
    panel.name = makeUniqueCustomGuiName(requestedName.empty() ? "Custom GUI" : requestedName);
    panel.windowState.isOpen = true;
    panel.windowState.hasConfig = false;
    customGuiPanelsData.push_back(panel);
    rebuildCustomGuiPanels();
    markCustomGuisDirty();
    return customGuiPanelsData.back();
}

bool ofxOceanodeCustomGuiService::deleteCustomGuiPanel(const std::string& panelId)
{
    snapshotGlides.erase(panelId);
    const std::string removedPanelId = panelId;
    const auto* removedPanel = getCustomGuiPanelData(removedPanelId);
    if(removedPanel == nullptr) return false;
    const auto removedWidgets = removedPanel->layout.widgets;
    auto it = std::remove_if(customGuiPanelsData.begin(), customGuiPanelsData.end(), [&](const CustomGuiPanelData& panel){
        return panel.id == removedPanelId;
    });
    if(it == customGuiPanelsData.end()) return false;
    customGuiPanelsData.erase(it, customGuiPanelsData.end());
    for(const auto& widget : removedWidgets){
        if(const auto* definition = ofxOceanodeCustomGuiWidgetRegistry::instance().getWidget(widget.type)){
            if(definition->cleanup) definition->cleanup(removedPanelId, widget.parameterRef.parameterPath);
        }
        restoreCustomGuiVectorSize(widget);
    }
    customGuiSnapshotBanks.erase(std::remove_if(customGuiSnapshotBanks.begin(), customGuiSnapshotBanks.end(), [&](const CustomGuiSnapshotBank& bank){
        return bank.customGuiId == removedPanelId;
    }), customGuiSnapshotBanks.end());
    rebuildCustomGuiPanels();
    markCustomGuisDirty();
    markCustomGuiSnapshotsDirty();
    return true;
}

void ofxOceanodeCustomGuiService::requestDeleteCustomGuiPanel(const std::string& panelId)
{
    pendingDeletedCustomGuiPanelId = panelId;
}

void ofxOceanodeCustomGuiService::openCustomGuiPanel(const std::string& panelId, bool designMode)
{
    CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(panel == nullptr) return;
    panel->designMode = designMode;
    panel->windowState.isOpen = true;
    markCustomGuisDirty();
}

bool ofxOceanodeCustomGuiService::renameCustomGuiPanel(const std::string& panelId, const std::string& requestedName)
{
    CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(panel == nullptr) return false;

    std::string trimmedName = requestedName;
    auto begin = trimmedName.find_first_not_of(" \t\n\r");
    auto end = trimmedName.find_last_not_of(" \t\n\r");
    if(begin == std::string::npos) trimmedName.clear();
    else trimmedName = trimmedName.substr(begin, end - begin + 1);
    if(trimmedName.empty()) trimmedName = "Custom GUI";

    if(panel->name == trimmedName) return true;
    panel->name = makeUniqueCustomGuiName(trimmedName);
    if(auto* bank = getCustomGuiSnapshotBank(panelId)){
        bank->customGuiName = panel->name;
        markCustomGuiSnapshotsDirty();
    }
    markCustomGuisDirty();
    return true;
}

bool ofxOceanodeCustomGuiService::customGuiPanelHasSnapshotEligibleParameters(const std::string& panelId) const
{
    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(panel == nullptr) return false;

    for(const auto& widget : panel->layout.widgets){
        if(widget.type == CustomGuiWidgetType::Scope) continue;
        if(widget.parameterRef.parameterPath.empty()) continue;
        auto* parameter = findCustomGuiParameter(widget.parameterRef.parameterPath);
        if(parameter == nullptr) continue;
        if(isCustomGuiSnapshotSupportedType(parameter->valueType())) return true;
    }
    return false;
}

std::vector<CustomGuiWidgetType> ofxOceanodeCustomGuiService::getCompatibleCustomGuiWidgetTypes(ofxOceanodeAbstractParameter& parameter) const
{
    ofxOceanodeCustomGuiPanel tempPanel(const_cast<ofxOceanodeCustomGuiService&>(*this), "");
    return tempPanel.getCompatibleWidgetTypes(parameter);
}

CustomGuiWidgetType ofxOceanodeCustomGuiService::getDefaultCustomGuiWidgetType(ofxOceanodeAbstractParameter& parameter) const
{
    ofxOceanodeCustomGuiPanel tempPanel(const_cast<ofxOceanodeCustomGuiService&>(*this), "");
    return tempPanel.getDefaultWidgetType(parameter);
}

std::string ofxOceanodeCustomGuiService::getCustomGuiParameterPath(ofxOceanodeAbstractParameter& parameter) const
{
    auto it = customGuiParameterPathCache.find(&parameter);
    if(it != customGuiParameterPathCache.end()) return it->second;

    auto* model = parameter.getNodeModel();
    std::string path =
        (model == nullptr)
            ? parameter.getEscapedName()
            : model->getParameterGroup().getEscapedName() + "/" + parameter.getEscapedName();
    customGuiParameterPathCache[&parameter] = path;
    return path;
}


bool ofxOceanodeCustomGuiService::addParameterToCustomGui(const std::string& panelId, ofxOceanodeAbstractParameter& parameter, CustomGuiWidgetType type)
{
    ofxOceanodeCustomGuiPanel tempPanel(*this, panelId);
    return tempPanel.addParameter(parameter, type);
}

namespace {
    template<typename T>
    ofJson customGuiVectorShape(ofxOceanodeAbstractParameter& parameter)
    {
        const auto& value = parameter.cast<std::vector<T>>().getParameter();
        return {{"size", value.get().size()}, {"min", value.getMin()}, {"max", value.getMax()}};
    }

    template<typename T>
    void applyCustomGuiVectorSize(ofxOceanodeAbstractParameter& parameter, size_t size,
                                 const ofJson* originalShape = nullptr)
    {
        auto& param = parameter.cast<std::vector<T>>().getParameter();
        auto values = param.get();
        auto mins = param.getMin();
        auto maxs = param.getMax();
        values.resize(size, values.empty() ? T(0) : values.back());
        if(originalShape != nullptr){
            mins = originalShape->at("min").get<std::vector<T>>();
            maxs = originalShape->at("max").get<std::vector<T>>();
        }else{
            mins.resize(size, mins.empty() ? T(0) : mins.back());
            maxs.resize(size, maxs.empty() ? T(1) : maxs.back());
        }
        param.setMin(mins);
        param.setMax(maxs);
        param.set(values);
    }
}

void ofxOceanodeCustomGuiService::resizeCustomGuiParameterVector(ofxOceanodeAbstractParameter& parameter, int size)
{
    const bool isFloat = parameter.valueType() == typeid(std::vector<float>).name();
    const bool isInt = parameter.valueType() == typeid(std::vector<int>).name();
    if(!isFloat && !isInt) return;
    ofJson originalShape = isFloat ? customGuiVectorShape<float>(parameter) : customGuiVectorShape<int>(parameter);
    const size_t targetSize = static_cast<size_t>(std::max(1, size));
    if(originalShape["size"].get<size_t>() == targetSize) return;
    const std::string path = getCustomGuiParameterPath(parameter);
    for(const auto& panel : customGuiPanelsData){
        for(const auto& widget : panel.layout.widgets){
            if(widget.parameterRef.parameterPath == path && widget.config.contains("vectorSizeRestore")){
                originalShape = widget.config["vectorSizeRestore"];
            }
        }
    }
    for(auto& panel : customGuiPanelsData){
        for(auto& widget : panel.layout.widgets){
            if(widget.parameterRef.parameterPath == path && ofxOceanodeCustomGuiWidgets::canResizeVector(widget.type)){
                widget.config["vectorSizeRestore"] = originalShape;
            }
        }
    }
    if(isFloat) applyCustomGuiVectorSize<float>(parameter, targetSize);
    else applyCustomGuiVectorSize<int>(parameter, targetSize);
    markCustomGuisDirty();
}

void ofxOceanodeCustomGuiService::inheritCustomGuiVectorSize(CustomGuiWidget& widget) const
{
    if(!ofxOceanodeCustomGuiWidgets::canResizeVector(widget.type)) return;
    for(const auto& panel : customGuiPanelsData){
        for(const auto& existing : panel.layout.widgets){
            if(existing.parameterRef.parameterPath == widget.parameterRef.parameterPath &&
               existing.config.contains("vectorSizeRestore")){
                widget.config["vectorSizeRestore"] = existing.config["vectorSizeRestore"];
                return;
            }
        }
    }
}

void ofxOceanodeCustomGuiService::restoreCustomGuiVectorSize(const CustomGuiWidget& removedWidget)
{
    if(!removedWidget.config.contains("vectorSizeRestore")) return;
    const std::string& path = removedWidget.parameterRef.parameterPath;
    for(const auto& panel : customGuiPanelsData){
        for(const auto& widget : panel.layout.widgets){
            if(widget.parameterRef.parameterPath == path && widget.config.contains("vectorSizeRestore")) return;
        }
    }
    auto* parameter = findCustomGuiParameter(path);
    if(parameter == nullptr) return;
    const auto& shape = removedWidget.config["vectorSizeRestore"];
    if(!shape.is_object() || !shape.contains("size") || !shape.contains("min") || !shape.contains("max")) return;
    const int size = shape.value("size", -1);
    if(size < 0 || !shape["min"].is_array() || !shape["max"].is_array()) return;
    if(parameter->valueType() == typeid(std::vector<float>).name()){
        applyCustomGuiVectorSize<float>(*parameter, static_cast<size_t>(size), &shape);
    }else if(parameter->valueType() == typeid(std::vector<int>).name()){
        applyCustomGuiVectorSize<int>(*parameter, static_cast<size_t>(size), &shape);
    }
}

void ofxOceanodeCustomGuiService::pruneCustomGuiParameters()
{
    if(!customGuiParametersNeedPruning) return;
    customGuiParametersNeedPruning = false;
    for(auto& panel : customGuiPanels){
        if(panel) panel->removeUnavailableParameters();
    }
}

bool ofxOceanodeCustomGuiService::canAddParameterToCustomGui(const std::string& panelId,
                                                    ofxOceanodeAbstractParameter& parameter,
                                                    CustomGuiWidgetType type,
                                                    int ignoredWidgetIndex) const
{
    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(panel == nullptr) return false;
    const auto* definition = ofxOceanodeCustomGuiWidgetRegistry::instance().getWidget(type);
    if(definition == nullptr || !definition->supportsParameter || !definition->supportsParameter(parameter)) return false;

    // Keep one ordinary widget and one Scope per parameter. Stateful signal
    // widgets retain their existing panel + parameter resource identity.
    const std::string path = getCustomGuiParameterPath(parameter);
    for(size_t i = 0; i < panel->layout.widgets.size(); ++i){
        if(static_cast<int>(i) == ignoredWidgetIndex) continue;
        const auto& widget = panel->layout.widgets[i];
        if(widget.parameterRef.parameterPath == path &&
           (widget.type == CustomGuiWidgetType::Scope) == (type == CustomGuiWidgetType::Scope)){
            return false;
        }
    }
    return true;
}

bool ofxOceanodeCustomGuiService::removeParameterFromCustomGui(const std::string& panelId, ofxOceanodeAbstractParameter& parameter)
{
    for(auto& panel : customGuiPanels){
        if(panel && panel->getId() == panelId){
            return panel->removeParameter(getCustomGuiParameterPath(parameter));
        }
    }
    return false;
}

bool ofxOceanodeCustomGuiService::customGuiContainsParameter(const std::string& panelId, ofxOceanodeAbstractParameter& parameter) const
{
    if(panelId.empty()) return false;

    rebuildCustomGuiMembershipIndexIfNeeded();
    auto panelIt = customGuiPanelParameterIndex.find(panelId);
    if(panelIt == customGuiPanelParameterIndex.end()) return false;

    const std::string parameterPath = getCustomGuiParameterPath(parameter);
    return panelIt->second.find(parameterPath) != panelIt->second.end();
}

bool ofxOceanodeCustomGuiService::customGuiContainsParameterAnywhere(ofxOceanodeAbstractParameter& parameter) const
{
    rebuildCustomGuiMembershipIndexIfNeeded();
    const std::string parameterPath = getCustomGuiParameterPath(parameter);
    return customGuiPublishedParameterIndex.find(parameterPath) != customGuiPublishedParameterIndex.end();
}

void ofxOceanodeCustomGuiService::rebuildCustomGuiMembershipIndexIfNeeded() const
{
    if(!customGuiMembershipIndexDirty) return;

    customGuiPanelParameterIndex.clear();
    customGuiPublishedParameterIndex.clear();
    customGuiPanelParameterIndex.reserve(customGuiPanelsData.size());

    for(const auto& panel : customGuiPanelsData){
        auto& indexedParameters = customGuiPanelParameterIndex[panel.id];
        for(const auto& widget : panel.layout.widgets){
            if(widget.parameterRef.parameterPath.empty()) continue;
            indexedParameters.insert(widget.parameterRef.parameterPath);
            customGuiPublishedParameterIndex.insert(widget.parameterRef.parameterPath);
        }
    }

    customGuiMembershipIndexDirty = false;
}

std::string ofxOceanodeCustomGuiService::createCustomGuiSnapshot(const std::string& panelId, const std::string& requestedName)
{
    CustomGuiSnapshotBank* bank = getOrCreateCustomGuiSnapshotBank(panelId);
    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(bank == nullptr || panel == nullptr) return "";

    CustomGuiSnapshotData snapshot;
    snapshot.id = makeCustomGuiSnapshotId();
    snapshot.name = makeUniqueCustomGuiSnapshotName(*bank, trimCustomGuiSnapshotName(requestedName, "Snapshot"));
    snapshot.slot = getNextAvailableCustomGuiSnapshotSlot(*bank);

    for(const auto& widget : panel->layout.widgets){
        if(widget.type == CustomGuiWidgetType::Scope) continue;
        if(widget.parameterRef.parameterPath.empty()) continue;
        ofxOceanodeAbstractParameter* parameter = findCustomGuiParameter(widget.parameterRef.parameterPath);
        if(parameter == nullptr) continue;
        if(!isCustomGuiSnapshotSupportedType(parameter->valueType())) continue;

        CustomGuiSnapshotValue snapshotValue;
        RouterSnapshot routerSnapshot = MacroRouterValueDispatch::captureValue(parameter);
        snapshotValue.type = routerSnapshot.type;
        snapshotValue.value = routerSnapshot.value;
        snapshot.parameterValues[widget.parameterRef.parameterPath] = std::move(snapshotValue);
    }

    if(snapshot.parameterValues.empty()) return "";

    bank->customGuiName = panel->name;
    const auto createdId = snapshot.id;
    bank->snapshots.push_back(std::move(snapshot));
    std::sort(bank->snapshots.begin(), bank->snapshots.end(), [](const CustomGuiSnapshotData& a, const CustomGuiSnapshotData& b){
        return a.slot < b.slot;
    });
    bank->currentSnapshotId = createdId;
    markCustomGuiSnapshotsDirty();
    return bank->currentSnapshotId;
}

bool ofxOceanodeCustomGuiService::updateCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId)
{
    if(snapshotId.empty()) return false;
    CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(bank == nullptr || panel == nullptr) return false;

    auto it = std::find_if(bank->snapshots.begin(), bank->snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
        return snapshot.id == snapshotId;
    });
    if(it == bank->snapshots.end()) return false;

    std::map<std::string, CustomGuiSnapshotValue> capturedValues;
    for(const auto& widget : panel->layout.widgets){
        if(widget.type == CustomGuiWidgetType::Scope) continue;
        if(widget.parameterRef.parameterPath.empty()) continue;
        ofxOceanodeAbstractParameter* parameter = findCustomGuiParameter(widget.parameterRef.parameterPath);
        if(parameter == nullptr) continue;
        if(!isCustomGuiSnapshotSupportedType(parameter->valueType())) continue;

        RouterSnapshot routerSnapshot = MacroRouterValueDispatch::captureValue(parameter);
        capturedValues[widget.parameterRef.parameterPath] = {routerSnapshot.type, routerSnapshot.value};
    }

    if(capturedValues.empty()) return false;
    it->parameterValues = std::move(capturedValues);
    bank->customGuiName = panel->name;
    bank->currentSnapshotId = snapshotId;
    markCustomGuiSnapshotsDirty();
    return true;
}

std::string ofxOceanodeCustomGuiService::storeCustomGuiSnapshotToSlot(const std::string& panelId, int slot, const std::string& requestedName)
{
    if(slot < 0) return "";

    if(CustomGuiSnapshotData* existing = getCustomGuiSnapshotBySlot(panelId, slot)){
        std::string snapshotId = existing->id;
        if(!requestedName.empty()) renameCustomGuiSnapshot(panelId, snapshotId, requestedName);
        if(updateCustomGuiSnapshot(panelId, snapshotId)){
            return snapshotId;
        }
        return "";
    }

    std::string createdSnapshotId = createCustomGuiSnapshot(panelId, requestedName.empty() ? ("Snapshot " + ofToString(slot + 1)) : requestedName);
    if(createdSnapshotId.empty()) return "";

    CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    if(bank == nullptr) return createdSnapshotId;
    auto it = std::find_if(bank->snapshots.begin(), bank->snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
        return snapshot.id == createdSnapshotId;
    });
    if(it == bank->snapshots.end()) return createdSnapshotId;

    it->slot = slot;
    std::sort(bank->snapshots.begin(), bank->snapshots.end(), [](const CustomGuiSnapshotData& a, const CustomGuiSnapshotData& b){
        return a.slot < b.slot;
    });
    bank->currentSnapshotId = createdSnapshotId;
    markCustomGuiSnapshotsDirty();
    return createdSnapshotId;
}

bool ofxOceanodeCustomGuiService::recallCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId)
{
    if(snapshotId.empty() || applyingSnapshotBlend || ofxOceanodeShared::isPresetLoading()) return false;
    CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(bank == nullptr || panel == nullptr) return false;

    auto it = std::find_if(bank->snapshots.begin(), bank->snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
        return snapshot.id == snapshotId;
    });
    if(it == bank->snapshots.end()) return false;

    snapshotGlides.erase(panelId);
    const auto settings = bank->morph;
    const double bpm = std::max(1.0f, owner.getTransportState().bpm);
    const double duration = settings.beats ? settings.time * 60.0 / bpm : settings.time;
    if(settings.glide && duration > 0.001){
        snapshotGlides[panelId] = {captureSnapshotValues(panelId), *it, ofGetElapsedTimef(), duration};
        return true;
    }
    const auto snapshot = *it;
    const bool applied = applySnapshotBlend(panelId, snapshot, snapshot, 1.0f, true);
    if(applied){
        bank->currentSnapshotId = snapshot.id;
        markCustomGuiSnapshotsDirty();
    }
    return applied;
}

bool ofxOceanodeCustomGuiService::renameCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId, const std::string& requestedName)
{
    if(snapshotId.empty()) return false;
    CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    const CustomGuiPanelData* panel = getCustomGuiPanelData(panelId);
    if(bank == nullptr || panel == nullptr) return false;

    auto it = std::find_if(bank->snapshots.begin(), bank->snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
        return snapshot.id == snapshotId;
    });
    if(it == bank->snapshots.end()) return false;

    const std::string fallbackName = it->name.empty() ? "Snapshot" : it->name;
    std::string trimmedName = trimCustomGuiSnapshotName(requestedName, fallbackName);
    if(trimmedName == it->name) return true;

    auto baseName = trimmedName;
    auto nameExists = [&](const std::string& name){
        return std::any_of(bank->snapshots.begin(), bank->snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
            return snapshot.id != snapshotId && snapshot.name == name;
        });
    };

    if(nameExists(trimmedName)){
        for(int i = 2; ; i++){
            const std::string numbered = baseName + " " + ofToString(i);
            if(!nameExists(numbered)){
                trimmedName = numbered;
                break;
            }
        }
    }

    it->name = trimmedName;
    markCustomGuiSnapshotsDirty();
    return true;
}

bool ofxOceanodeCustomGuiService::deleteCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId)
{
    if(snapshotId.empty()) return false;
    CustomGuiSnapshotBank* bank = getCustomGuiSnapshotBank(panelId);
    if(bank == nullptr) return false;

    auto it = std::remove_if(bank->snapshots.begin(), bank->snapshots.end(), [&](const CustomGuiSnapshotData& snapshot){
        return snapshot.id == snapshotId;
    });
    if(it == bank->snapshots.end()) return false;

    const bool wasCurrent = bank->currentSnapshotId == snapshotId;
    bank->snapshots.erase(it, bank->snapshots.end());
    if(bank->snapshots.empty()){
        customGuiSnapshotBanks.erase(std::remove_if(customGuiSnapshotBanks.begin(), customGuiSnapshotBanks.end(), [&](const CustomGuiSnapshotBank& candidate){
            return candidate.customGuiId == panelId;
        }), customGuiSnapshotBanks.end());
    }else if(wasCurrent){
        bank->currentSnapshotId = bank->snapshots.front().id;
    }

    markCustomGuiSnapshotsDirty();
    return true;
}

bool ofxOceanodeCustomGuiService::recallCustomGuiSnapshotSlot(const std::string& panelId, int slot)
{
    const CustomGuiSnapshotData* snapshot = getCustomGuiSnapshotBySlot(panelId, slot);
    if(snapshot == nullptr) return false;
    return recallCustomGuiSnapshot(panelId, snapshot->id);
}

void ofxOceanodeCustomGuiService::requestCreateCustomGui(const std::string& parameterPath, CustomGuiWidgetType type, bool openInEdit)
{
    pendingCustomGuiName = makeUniqueCustomGuiName("Custom GUI");
    pendingCustomGuiParameterPath = parameterPath;
    pendingCustomGuiWidgetType = type;
    pendingCustomGuiOpenInEdit = openInEdit;
    customGuiCreateModalOpen = true;
}

void ofxOceanodeCustomGuiService::drawCustomGuiCreationModal()
{
    if(customGuiCreateModalOpen){
        ImGui::OpenPopup("Create Custom GUI");
        customGuiCreateModalOpen = false;
    }

    bool keepOpen = true;
    ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if(ImGui::BeginPopupModal("Create Custom GUI", &keepOpen, ImGuiWindowFlags_AlwaysAutoResize)){
        char nameBuffer[256];
        std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", pendingCustomGuiName.c_str());
        if(ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer))){
            pendingCustomGuiName = nameBuffer;
        }

        if(ImGui::Button("Create")){
            auto& panel = createCustomGuiPanel(pendingCustomGuiName);
            if(!pendingCustomGuiParameterPath.empty()){
                ofxOceanodeAbstractParameter* parameter = findCustomGuiParameter(pendingCustomGuiParameterPath);
                if(parameter != nullptr){
                    addParameterToCustomGui(panel.id, *parameter, pendingCustomGuiWidgetType);
                }
            }
            openCustomGuiPanel(panel.id, pendingCustomGuiOpenInEdit);
            pendingCustomGuiParameterPath.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if(ImGui::Button("Cancel")){
            pendingCustomGuiParameterPath.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}


ofJson ofxOceanodeCustomGuiService::captureState() const {
    return {{"panels", customGuiPanelsToJson(customGuiPanelsData)},
            {"snapshots", customGuiSnapshotBanksToJson(customGuiSnapshotBanks)}};
}
void ofxOceanodeCustomGuiService::restoreState(const ofJson& target, const ofJson& opposite){
    snapshotGlides.clear();
    if(target.is_null() || opposite.is_null()) return;
    // Apply only changed IDs. Unrelated panel layout edits made since this
    // graph operation remain intact, without introducing GUI value history.
    auto mergeChanged = [](const ofJson& current, const ofJson& wanted, const ofJson& previous, const string& id){
        std::map<string, ofJson> wantedById, previousById;
        for(const auto& item : wanted) wantedById[item.at(id).get<string>()] = item;
        for(const auto& item : previous) previousById[item.at(id).get<string>()] = item;
        std::set<string> changed;
        for(const auto& item : wantedById)
            if(!previousById.count(item.first) || previousById.at(item.first) != item.second) changed.insert(item.first);
        for(const auto& item : previousById)
            if(!wantedById.count(item.first)) changed.insert(item.first);
        ofJson result = ofJson::array();
        for(const auto& item : current)
            if(!changed.count(item.at(id).get<string>())) result.push_back(item);
        for(size_t i = 0; i < wanted.size(); ++i){
            if(!changed.count(wanted[i].at(id).get<string>())) continue;
            result.insert(result.begin() + std::min(i, result.size()), wanted[i]);
        }
        return result;
    };
    const auto current = captureState();
    const auto panels = mergeChanged(current["panels"]["panels"], target["panels"]["panels"], opposite["panels"]["panels"], "id");
    const auto banks = mergeChanged(current["snapshots"]["banks"], target["snapshots"]["banks"], opposite["snapshots"]["banks"], "customGuiId");
    if(panels != current["panels"]["panels"]){
        customGuiPanelsData = customGuiPanelsFromJson({{"panels", panels}});
        rebuildCustomGuiPanels();
        markCustomGuisDirty();
    }
    if(banks != current["snapshots"]["banks"]){
        customGuiSnapshotBanks = customGuiSnapshotBanksFromJson({{"banks", banks}});
        markCustomGuiSnapshotsDirty();
    }
}
void ofxOceanodeCustomGuiService::migrateCanvasPanelsTo(ofxOceanodeCustomGuiService& target,
                                               const std::map<string, string>& nodeNames,
                                               std::vector<CustomGuiPanelData>* stagedPanels,
                                               std::vector<CustomGuiSnapshotBank>* stagedBanks){
    auto& sourcePanels = stagedPanels ? *stagedPanels : customGuiPanelsData;
    auto& sourceBanks = stagedBanks ? *stagedBanks : customGuiSnapshotBanks;
    auto remap = [&](const string& path){
        const auto separator = path.find('/');
        const auto found = nodeNames.find(path.substr(0, separator));
        return separator == string::npos || found == nodeNames.end() ? string() : found->second + path.substr(separator);
    };
    bool changed = false;
    for(size_t i = 0; i < sourcePanels.size();){
        auto& source = sourcePanels[i];
        CustomGuiPanelData moved = source;
        moved.layout.widgets.clear();
        size_t movedParameters = 0, keptParameters = 0;
        for(const auto& widget : source.layout.widgets){
            if(widget.parameterRef.parameterPath.empty()){
                moved.layout.widgets.push_back(widget);
                continue;
            }
            const auto path = remap(widget.parameterRef.parameterPath);
            if(path.empty()){ ++keptParameters; continue; }
            auto copy = widget;
            copy.parameterRef.parameterPath = path;
            const auto separator = path.find('/');
            const auto targetNode = target.owner.getParameterGroupNodesMap().find(path.substr(0, separator));
            if(targetNode != target.owner.getParameterGroupNodesMap().end())
                copy.parameterRef.nodeDisplayName = targetNode->second->getParameters().getName();
            moved.layout.widgets.push_back(std::move(copy));
            ++movedParameters;
        }
        if(!movedParameters){ ++i; continue; }
        const auto originalId = source.id;
        moved.id = target.makeCustomGuiId();
        moved.name = target.makeUniqueCustomGuiName(source.name);
        const auto movedId = moved.id;
        const auto movedName = moved.name;
        target.customGuiPanelsData.push_back(std::move(moved));
        auto bank = std::find_if(sourceBanks.begin(), sourceBanks.end(),
            [&](const CustomGuiSnapshotBank& b){ return b.customGuiId == originalId; });
        if(bank != sourceBanks.end()){
            auto migrated = *bank;
            migrated.customGuiId = movedId;
            migrated.customGuiName = movedName;
            for(auto& snapshot : migrated.snapshots){
                std::map<string, CustomGuiSnapshotValue> values;
                for(const auto& value : snapshot.parameterValues){
                    const auto path = remap(value.first);
                    if(!path.empty()) values[path] = value.second;
                }
                snapshot.parameterValues = std::move(values);
            }
            target.customGuiSnapshotBanks.push_back(std::move(migrated));
            if(keptParameters){
                for(auto& snapshot : bank->snapshots){
                    for(auto value = snapshot.parameterValues.begin(); value != snapshot.parameterValues.end();){
                        if(!remap(value->first).empty()) value = snapshot.parameterValues.erase(value);
                        else ++value;
                    }
                }
            }else sourceBanks.erase(bank);
        }
        if(keptParameters){
            auto& widgets = source.layout.widgets;
            widgets.erase(std::remove_if(widgets.begin(), widgets.end(), [&](const CustomGuiWidget& widget){
                return !remap(widget.parameterRef.parameterPath).empty();
            }), widgets.end());
            ++i;
        }else sourcePanels.erase(sourcePanels.begin() + i);
        changed = true;
    }
    if(changed){
        if(!stagedPanels){
            rebuildCustomGuiPanels();
            markCustomGuisDirty();
            markCustomGuiSnapshotsDirty();
        }
        target.rebuildCustomGuiPanels();
        target.markCustomGuisDirty();
        target.markCustomGuiSnapshotsDirty();
    }
}
ofxOceanodeCustomGuiService::~ofxOceanodeCustomGuiService() = default;
void ofxOceanodeCustomGuiService::clear() {
    snapshotGlides.clear();
    customGuiPanels.clear(); customGuiPanelsData.clear(); customGuiSnapshotBanks.clear();
    customGuiParameterPathCache.clear(); customGuiPanelParameterIndex.clear(); customGuiPublishedParameterIndex.clear();
    customGuiMembershipIndexDirty = true; customGuiStoragePath.clear();
    customGuisDirty = customGuiSnapshotsDirty = customGuiParametersNeedPruning = customGuiCreateModalOpen = false;
    pendingCustomGuiName = "Custom GUI"; pendingDeletedCustomGuiPanelId.clear(); pendingCustomGuiParameterPath.clear();
}
void ofxOceanodeCustomGuiService::nodesChanged() {
    customGuiParametersNeedPruning = true;
    invalidateCustomGuiParameterPathCache();
    invalidateCustomGuiMembershipIndex();
}
void ofxOceanodeCustomGuiService::loadPreset(const std::string& path) {
    snapshotGlides.clear();
    loadCustomGuis(path); loadCustomGuiSnapshots(path);
}
void ofxOceanodeCustomGuiService::savePreset(const std::string& path) {
    saveCustomGuis(path); saveCustomGuiSnapshots(path);
}
void ofxOceanodeCustomGuiService::draw() {
    pruneCustomGuiParameters();
    for(auto& panel : customGuiPanels) if(panel) panel->draw();
    if(!pendingDeletedCustomGuiPanelId.empty()) {
        const auto id = pendingDeletedCustomGuiPanelId; pendingDeletedCustomGuiPanelId.clear(); deleteCustomGuiPanel(id);
    }
}
void ofxOceanodeCustomGuiService::removeParameterBindings(ofxOceanodeAbstractParameter& parameter) {
    std::vector<std::string> ids;
    for(const auto& panel : customGuiPanelsData) ids.push_back(panel.id);
    for(const auto& id : ids) removeParameterFromCustomGui(id, parameter);
}
void ofxOceanodeCustomGuiService::collectBoundParameters(std::unordered_set<ofxOceanodeAbstractParameter*>& out) const {
    for(const auto& panel : customGuiPanelsData)
        for(const auto& widget : panel.layout.widgets)
            if(auto* parameter = findCustomGuiParameter(widget.parameterRef.parameterPath)) out.insert(parameter);
    for(const auto& bank : customGuiSnapshotBanks)
        for(const auto& snapshot : bank.snapshots)
            for(const auto& value : snapshot.parameterValues)
                if(auto* parameter = findCustomGuiParameter(value.first)) out.insert(parameter);
}
void ofxOceanodeCustomGuiService::drawCanvasMenu() {
    if(ImGui::Selectable("New Custom GUI")) requestCreateCustomGui();
}
void ofxOceanodeCustomGuiService::migrateTo(ofxOceanodeCustomGuiExtension& target, const std::map<std::string,std::string>& names) {
    migrateCanvasPanelsTo(dynamic_cast<ofxOceanodeCustomGuiService&>(target), names);
}
void ofxOceanodeCustomGuiService::importMovedState(const ofJson& state, const std::map<std::string,std::string>& names) {
    auto panels = customGuiPanelsFromJson(state.at("panels"));
    auto banks = customGuiSnapshotBanksFromJson(state.at("snapshots"));
    migrateCanvasPanelsTo(*this, names, &panels, &banks);
}
void ofxOceanodeCustomGuiService::drawParameterMenu(ofxOceanodeAbstractParameter& absParam) {
        auto customTypes = getCompatibleCustomGuiWidgetTypes(absParam);
        bool anyRemoval = false;
        for(const auto& panel : getCustomGuiPanelsData()){
            if(customGuiContainsParameter(panel.id, absParam)){
                anyRemoval = true;
                break;
            }
        }

        if(!customTypes.empty() && ImGui::BeginMenu("Add to Custom GUI")){
            CustomGuiWidgetType defaultType = getDefaultCustomGuiWidgetType(absParam);
            const std::string parameterPath = getCustomGuiParameterPath(absParam);

            if(getCustomGuiPanelsData().empty()){
                if(ImGui::BeginMenu("New Custom GUI")){
                    for(size_t widgetIndex = 0; widgetIndex < customTypes.size(); widgetIndex++){
                        CustomGuiWidgetType widgetType = customTypes[widgetIndex];
                        std::string label = customGuiWidgetTypeToString(widgetType);
                        if(widgetType == defaultType) label += " (default)";
                        if(ImGui::Selectable(label.c_str())){
                            requestCreateCustomGui(parameterPath, widgetType, true);
                        }
                    }
                    ImGui::EndMenu();
                }
            }else{
                if(ImGui::BeginMenu("New Custom GUI")){
                    for(size_t widgetIndex = 0; widgetIndex < customTypes.size(); widgetIndex++){
                        CustomGuiWidgetType widgetType = customTypes[widgetIndex];
                        std::string label = customGuiWidgetTypeToString(widgetType);
                        if(widgetType == defaultType) label += " (default)";
                        if(ImGui::Selectable(label.c_str())){
                            requestCreateCustomGui(parameterPath, widgetType, true);
                        }
                    }
                    ImGui::EndMenu();
                }

                ImGui::Separator();
                for(const auto& panel : getCustomGuiPanelsData()){
                    if(ImGui::BeginMenu(panel.name.c_str())){
                        for(size_t widgetIndex = 0; widgetIndex < customTypes.size(); widgetIndex++){
                            CustomGuiWidgetType widgetType = customTypes[widgetIndex];
                            const bool canAdd = canAddParameterToCustomGui(panel.id, absParam, widgetType);
                            std::string label = customGuiWidgetTypeToString(widgetType);
                            if(widgetType == defaultType) label += " (default)";
                            if(!canAdd) label += " (already added)";
                            if(ImGui::Selectable(label.c_str(), false, canAdd ? 0 : ImGuiSelectableFlags_Disabled)){
                                addParameterToCustomGui(panel.id, absParam, widgetType);
                                openCustomGuiPanel(panel.id, true);
                            }
                        }
                        ImGui::EndMenu();
                    }
                }

            }
            ImGui::EndMenu();
        }
        if(anyRemoval && ImGui::BeginMenu("Remove from Custom GUI")){
            for(const auto& panel : getCustomGuiPanelsData()){
                const std::string path = getCustomGuiParameterPath(absParam);
                const auto count = std::count_if(panel.layout.widgets.begin(), panel.layout.widgets.end(), [&](const CustomGuiWidget& widget){
                    return widget.parameterRef.parameterPath == path;
                });
                const std::string label = panel.name + (count > 1 ? " (all widgets)" : "");
                if(ImGui::Selectable(label.c_str(), false, count > 0 ? 0 : ImGuiSelectableFlags_Disabled)){
                    removeParameterFromCustomGui(panel.id, absParam);
                }
            }
            ImGui::EndMenu();
        }
}
void ofxOceanodeCustomGuiService::windowState(ofJson& state, bool restore) {
    for(const auto& panel : getCustomGuiPanelsData()){
        if(!restore) state["panels"][panel.id] = panel.windowState.isOpen;
        else if(state.contains("panels") && state["panels"].is_object() &&
                state["panels"].contains(panel.id) && state["panels"][panel.id].is_boolean()){
            if(auto* data = getCustomGuiPanelData(panel.id))
                data->windowState.isOpen = state["panels"][panel.id].get<bool>();
        }
    }
}
std::vector<ofxOceanodeCustomGuiExtension::PanelWindow> ofxOceanodeCustomGuiService::panelWindows() const {
    std::vector<PanelWindow> windows;
    for(const auto& panel : customGuiPanelsData)
        windows.push_back({panel.id, panel.name.empty() ? std::string("Custom GUI") : panel.name, panel.windowState.isOpen});
    return windows;
}
void ofxOceanodeCustomGuiService::setPanelOpen(const std::string& id, bool open) {
    // The window only: a host's choice is not the canvas's to save.
    if(auto* data = getCustomGuiPanelData(id)) data->windowState.isOpen = open;
}
std::vector<ofxOceanodeCustomGuiExtension::WindowEntry> ofxOceanodeCustomGuiService::windowEntries(const std::string& prefix) {
    std::vector<WindowEntry> entries;
            for(const auto& panel : getCustomGuiPanelsData()) {
                const auto id = panel.id, label = prefix + panel.name;
                entries.push_back({label, [this,id,label](){
                    auto* data = getCustomGuiPanelData(id);
                    if(!data) return;
                    bool show = data->windowState.isOpen;
                    if(ImGui::Checkbox(label.c_str(), &show)) {
                        if(show) openCustomGuiPanel(id);
                        else { data->windowState.isOpen = false; markCustomGuisDirty(); }
                    }
                    ImGui::SameLine();
                    if(ImGui::BeginMenu("Options")) {
                        if(ImGui::MenuItem("Edit")) openCustomGuiPanel(id, true);
                        if(ImGui::MenuItem("Delete")) requestDeleteCustomGuiPanel(id);
                        ImGui::EndMenu();
                    }
                }});
            }
    return entries;
}
ofJson ofxOceanodeCustomGuiService::captureNodeBindings(const std::string& prefix) const {
    ofJson result = ofJson::array();
    for(const auto& panel : customGuiPanelsData){
        for(size_t i = 0; i < panel.layout.widgets.size(); ++i){
            const auto& widget = panel.layout.widgets[i];
            if(widget.parameterRef.parameterPath.compare(0, prefix.size(), prefix) == 0)
                result.push_back({{"panel", panel.id}, {"index", i},
                                             {"widget", customGuiWidgetToJson(widget)}});
        }
    }
    return result;
}
void ofxOceanodeCustomGuiService::restoreNodeBindings(const ofJson& bindings) {
        for(const auto& saved : bindings){
            auto* panel = getCustomGuiPanelData(saved["panel"].get<string>());
            if(!panel) continue;
            const auto widget = customGuiWidgetFromJson(saved["widget"]);
            auto& widgets = panel->layout.widgets;
            const bool present = std::any_of(widgets.begin(), widgets.end(), [&](const CustomGuiWidget& existing){
                return existing.parameterRef.parameterPath == widget.parameterRef.parameterPath &&
                       (existing.type == CustomGuiWidgetType::Scope) == (widget.type == CustomGuiWidgetType::Scope);
            });
            if(!present){
                const auto index = std::min(saved["index"].get<size_t>(), widgets.size());
                widgets.insert(widgets.begin() + index, widget);
                markCustomGuisDirty();
            }
        }
}

CustomGuiSnapshotMorphSettings* ofxOceanodeCustomGuiService::getCustomGuiSnapshotMorphSettings(const std::string& panelId)
{
    auto* bank = getOrCreateCustomGuiSnapshotBank(panelId);
    return bank ? &bank->morph : nullptr;
}

CustomGuiSnapshotData ofxOceanodeCustomGuiService::captureSnapshotValues(const std::string& panelId) const
{
    CustomGuiSnapshotData state;
    const auto* panel = getCustomGuiPanelData(panelId);
    if(!panel) return state;
    for(const auto& widget : panel->layout.widgets){
        if(widget.type == CustomGuiWidgetType::Scope) continue;
        auto* parameter = findCustomGuiParameter(widget.parameterRef.parameterPath);
        if(!parameter || !isCustomGuiSnapshotSupportedType(parameter->valueType())) continue;
        auto value = MacroRouterValueDispatch::captureValue(parameter);
        state.parameterValues[widget.parameterRef.parameterPath] = {value.type, value.value};
    }
    return state;
}

bool ofxOceanodeCustomGuiService::applySnapshotBlend(const std::string& panelId,
    const CustomGuiSnapshotData& a, const CustomGuiSnapshotData& b, float t, bool sw)
{
    if(applyingSnapshotBlend) return false;
    struct ApplyingGuard {
        bool& flag;
        explicit ApplyingGuard(bool& flag) : flag(flag) { flag = true; }
        ~ApplyingGuard() { flag = false; }
    } guard(applyingSnapshotBlend);
    const auto* panel = getCustomGuiPanelData(panelId);
    if(!panel) return false;
    // Iterate today's controls: removed bindings and Scope-only publications
    // must never be written by an old snapshot. Resolve paths each time so
    // deleting nodes during a glide cannot leave stale parameter pointers.
    std::set<std::string> paths;
    for(const auto& widget : panel->layout.widgets)
        if(widget.type != CustomGuiWidgetType::Scope && !widget.parameterRef.parameterPath.empty())
            paths.insert(widget.parameterRef.parameterPath);
    bool applied = false;
    for(const auto& path : paths){
        auto* parameter = findCustomGuiParameter(path);
        if(!parameter || parameter->hasInConnection() || !isCustomGuiSnapshotSupportedType(parameter->valueType())) continue;
        const auto ai = a.parameterValues.find(path), bi = b.parameterValues.find(path);
        const CustomGuiSnapshotValue* side = sw
            ? (bi != b.parameterValues.end() ? &bi->second : nullptr)
            : (ai != a.parameterValues.end() ? &ai->second : nullptr);
        if(!side || side->type != parameter->valueType()) continue;
        try {
            const bool both = ai != a.parameterValues.end() && bi != b.parameterValues.end();
            const ofJson value = both ? customGuiSnapshotMorph::blend(ai->second, bi->second, t, sw, parameter->getName()) : side->value;
            if(MacroRouterValueDispatch::captureValue(parameter).value != value){
                RouterSnapshot snapshot;
                snapshot.type = side->type; snapshot.value = value;
                MacroRouterValueDispatch::applyValue(parameter, snapshot);
            }
            applied = true;
        } catch(const std::exception& e){
            ofLogWarning("ofxOceanodeCustomGui") << "Snapshot parameter " << path << ": " << e.what();
        }
    }
    return applied;
}

bool ofxOceanodeCustomGuiService::applyCustomGuiSnapshotMorph(const std::string& panelId)
{
    if(applyingSnapshotBlend || ofxOceanodeShared::isPresetLoading()) return false;
    auto* bank = getCustomGuiSnapshotBank(panelId);
    if(!bank) return false;
    const auto m = bank->morph;
    const auto* a = getCustomGuiSnapshotBySlot(panelId, m.a);
    const auto* b = getCustomGuiSnapshotBySlot(panelId, m.b);
    if(!a || !b) return false;
    snapshotGlides.erase(panelId);
    const float t = customGuiSnapshotMorph::curve(m.amount, m.curve);
    const bool applied = applySnapshotBlend(panelId, *a, *b, t, customGuiSnapshotMorph::switched(t, m.switchPoint));
    if(applied){
        bank->currentSnapshotId = t <= 0 ? a->id : t >= 1 ? b->id : std::string();
        markCustomGuiSnapshotsDirty();
    }
    return applied;
}

void ofxOceanodeCustomGuiService::updateSnapshotMorphs(double now)
{
    if(ofxOceanodeShared::isPresetLoading()) { snapshotGlides.clear(); return; }
    for(auto it = snapshotGlides.begin(); it != snapshotGlides.end(); ){
        auto* bank = getCustomGuiSnapshotBank(it->first);
        const auto* target = bank ? getCustomGuiSnapshotBySlot(it->first, it->second.to.slot) : nullptr;
        if(!target || target->id != it->second.to.id){ it = snapshotGlides.erase(it); continue; }
        const float u = ofClamp((now - it->second.start) / it->second.duration, 0.0, 1.0);
        const float t = customGuiSnapshotMorph::curve(u, bank->morph.curve);
        applySnapshotBlend(it->first, it->second.from, it->second.to, t,
                           customGuiSnapshotMorph::switched(t, bank->morph.switchPoint));
        if(u >= 1){
            bank->currentSnapshotId = it->second.to.id;
            markCustomGuiSnapshotsDirty();
            it = snapshotGlides.erase(it);
        } else ++it;
    }
}

void ofxOceanodeCustomGuiService::drawCustomGuiSnapshotMorph(const std::string& panelId)
{
    auto* settings = getCustomGuiSnapshotMorphSettings(panelId);
    if(!settings) return;
    ImGui::PushID(panelId.c_str());
    auto& m = *settings;
    bool changed = ImGui::Checkbox("Glide", &m.glide);
    ImGui::SameLine(); ImGui::SetNextItemWidth(100);
    changed |= ImGui::SliderFloat("Time", &m.time, 0, 64, m.beats ? "%.2f beats" : "%.2f s");
    ImGui::SameLine(); changed |= ImGui::Checkbox("Beats", &m.beats);
    auto combo = [&](const char* label, int& slot){
        const auto* selected = getCustomGuiSnapshotBySlot(panelId, slot);
        ImGui::SetNextItemWidth(120);
        bool edit = false;
        if(ImGui::BeginCombo(label, selected ? selected->name.c_str() : "-")){
            if(ImGui::Selectable("-", slot < 0)){ slot = -1; edit = true; }
            if(const auto* bank = getCustomGuiSnapshotBank(panelId)) for(const auto& s : bank->snapshots){
                ImGui::PushID(s.slot);
                if(ImGui::Selectable(s.name.c_str(), s.slot == slot)){ slot = s.slot; edit = true; }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        return edit;
    };
    bool blendChanged = combo("A", m.a);
    ImGui::SameLine(); blendChanged |= combo("B", m.b);
    ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x - 65));
    blendChanged |= ImGui::SliderFloat("Morph", &m.amount, 0, 1);
    ImGui::SetNextItemWidth(120);
    blendChanged |= ImGui::Combo("Curve", &m.curve, "Linear\0Ease\0Exp (slow start)\0Log (fast start)\0");
    ImGui::SameLine(); ImGui::SetNextItemWidth(120);
    blendChanged |= ImGui::Combo("Switch", &m.switchPoint, "At the start\0In the middle\0At the end\0");
    if(changed || blendChanged) markCustomGuiSnapshotsDirty();
    if(blendChanged) applyCustomGuiSnapshotMorph(panelId);
    if(snapshotGlides.count(panelId)){
        const auto& g = snapshotGlides.at(panelId);
        ImGui::ProgressBar(ofClamp(float((ofGetElapsedTimef()-g.start)/g.duration), 0.0f, 1.0f));
    }
    ImGui::PopID();
}
