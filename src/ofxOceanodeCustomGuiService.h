#pragma once
#include "Managers/ofxOceanodeContainer.h"
#include "CustomGui/ofxOceanodeCustomGuiLayout.h"
#include "CustomGui/ofxOceanodeCustomGuiPanel.h"

// One service per canvas; the registry factory also attaches future macros.
class ofxOceanodeCustomGuiService final : public ofxOceanodeCustomGuiExtension {
public:
    explicit ofxOceanodeCustomGuiService(ofxOceanodeContainer& owner);
    ~ofxOceanodeCustomGuiService() override;
    void clear() override;
    void draw() override;
    void nodesChanged() override;
    void loadPreset(const std::string& path) override;
    void savePreset(const std::string& path) override;
    bool containsParameter(ofxOceanodeAbstractParameter& p) const override { return customGuiContainsParameterAnywhere(p); }
    void removeParameterBindings(ofxOceanodeAbstractParameter& p) override;
    void collectBoundParameters(std::unordered_set<ofxOceanodeAbstractParameter*>& out) const override;
    void drawParameterMenu(ofxOceanodeAbstractParameter& p) override;
    void drawCanvasMenu() override;
    void drawCreationModal() override { drawCustomGuiCreationModal(); }
    void requestCreate() override { requestCreateCustomGui(); }
    std::vector<WindowEntry> windowEntries(const std::string& prefix) override;
    void windowState(ofJson& state, bool restore) override;
    ofJson panelsForReview() const override { return getCustomGuisJsonForReview(); }
    ofJson snapshotsForReview() const override { return getCustomGuiSnapshotsJsonForReview(); }
    ofJson captureState() const override;
    void restoreState(const ofJson& target, const ofJson& opposite) override;
    ofJson captureNodeBindings(const std::string& prefix) const override;
    void restoreNodeBindings(const ofJson& bindings) override;
    void migrateTo(ofxOceanodeCustomGuiExtension& target, const std::map<std::string,std::string>& names) override;
    void importMovedState(const ofJson& state, const std::map<std::string,std::string>& names) override;
    std::vector<PanelWindow> panelWindows() const override;
    void setPanelOpen(const std::string& id, bool open) override;
    void setWindowHostLabel(const std::string& label) override { windowHostLabel = label; }
    // A host's name for this canvas's panel windows (a MacroMixer source), or empty.
    const std::string& getWindowHostLabel() const { return windowHostLabel; }
    ofxOceanodeContainer& getContainer() const { return owner; }
    ofJson getCustomGuisJsonForReview() const;
    ofJson getCustomGuiSnapshotsJsonForReview() const;
    const std::vector<CustomGuiPanelData>& getCustomGuiPanelsData() const { return customGuiPanelsData; }
    CustomGuiPanelData* getCustomGuiPanelData(const std::string& panelId);
    const CustomGuiPanelData* getCustomGuiPanelData(const std::string& panelId) const;
    CustomGuiPanelData& createCustomGuiPanel(const std::string& requestedName = "");
    bool deleteCustomGuiPanel(const std::string& panelId);
    void requestDeleteCustomGuiPanel(const std::string& panelId);
    void openCustomGuiPanel(const std::string& panelId, bool designMode = false);
    bool renameCustomGuiPanel(const std::string& panelId, const std::string& requestedName);
    bool customGuiPanelHasSnapshotEligibleParameters(const std::string& panelId) const;
    bool addParameterToCustomGui(const std::string& panelId, ofxOceanodeAbstractParameter& parameter, CustomGuiWidgetType type);
    bool canAddParameterToCustomGui(const std::string& panelId, ofxOceanodeAbstractParameter& parameter,
                                  CustomGuiWidgetType type, int ignoredWidgetIndex = -1) const;
    bool removeParameterFromCustomGui(const std::string& panelId, ofxOceanodeAbstractParameter& parameter);
    void resizeCustomGuiParameterVector(ofxOceanodeAbstractParameter& parameter, int size);
    void inheritCustomGuiVectorSize(CustomGuiWidget& widget) const;
    void restoreCustomGuiVectorSize(const CustomGuiWidget& removedWidget);
    bool customGuiContainsParameter(const std::string& panelId, ofxOceanodeAbstractParameter& parameter) const;
    bool customGuiContainsParameterAnywhere(ofxOceanodeAbstractParameter& parameter) const;
    std::vector<CustomGuiWidgetType> getCompatibleCustomGuiWidgetTypes(ofxOceanodeAbstractParameter& parameter) const;
    CustomGuiWidgetType getDefaultCustomGuiWidgetType(ofxOceanodeAbstractParameter& parameter) const;
    std::string getCustomGuiParameterPath(ofxOceanodeAbstractParameter& parameter) const;
    ofxOceanodeAbstractParameter* findCustomGuiParameter(const std::string& path) const { return owner.findParameter(path); }
    CustomGuiSnapshotBank* getCustomGuiSnapshotBank(const std::string& panelId);
    const CustomGuiSnapshotBank* getCustomGuiSnapshotBank(const std::string& panelId) const;
    std::string createCustomGuiSnapshot(const std::string& panelId, const std::string& requestedName = "");
    bool updateCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId);
    bool recallCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId);
    bool renameCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId, const std::string& requestedName);
    bool deleteCustomGuiSnapshot(const std::string& panelId, const std::string& snapshotId);
    CustomGuiSnapshotData* getCustomGuiSnapshotBySlot(const std::string& panelId, int slot);
    const CustomGuiSnapshotData* getCustomGuiSnapshotBySlot(const std::string& panelId, int slot) const;
    std::string storeCustomGuiSnapshotToSlot(const std::string& panelId, int slot, const std::string& requestedName = "");
    bool recallCustomGuiSnapshotSlot(const std::string& panelId, int slot);
    CustomGuiSnapshotMorphSettings* getCustomGuiSnapshotMorphSettings(const std::string& panelId);
    bool applyCustomGuiSnapshotMorph(const std::string& panelId);
    void drawCustomGuiSnapshotMorph(const std::string& panelId);
    void updateSnapshotMorphs(double now);
    void requestCreateCustomGui(const std::string& parameterPath = "", CustomGuiWidgetType type = CustomGuiWidgetType::Slider, bool openInEdit = true);
    void drawCustomGuiCreationModal();

    void saveCustomGuis(const std::string& presetPath);
    void loadCustomGuis(const std::string& presetPath);
    void saveCustomGuis();
    void markCustomGuisDirty();
    void saveCustomGuiSnapshots(const std::string& presetPath);
    void loadCustomGuiSnapshots(const std::string& presetPath);
    void saveCustomGuiSnapshots();
    void markCustomGuiSnapshotsDirty();


private:
    struct SnapshotGlide {
        CustomGuiSnapshotData from, to;
        double start = 0.0, duration = 0.0;
    };
    bool applyingSnapshotBlend = false;
    std::map<std::string, SnapshotGlide> snapshotGlides;
    ofEventListener snapshotUpdateListener;
    CustomGuiSnapshotData captureSnapshotValues(const std::string& panelId) const;
    bool applySnapshotBlend(const std::string& panelId, const CustomGuiSnapshotData& a,
                            const CustomGuiSnapshotData& b, float t, bool switched);
    void invalidateCustomGuiMembershipIndex();
    void invalidateCustomGuiParameterPathCache();
    void rebuildCustomGuiMembershipIndexIfNeeded() const;
    void rebuildCustomGuiPanels();
    void pruneCustomGuiParameters();
    std::string getCustomGuiFilePath(const std::string& presetPath) const;
    std::string getCustomGuiSnapshotsFilePath(const std::string& presetPath) const;
    std::string makeUniqueCustomGuiName(const std::string& baseName = "Custom GUI") const;
    std::string makeCustomGuiId() const;
    std::string makeCustomGuiSnapshotId() const;
    std::string makeUniqueCustomGuiSnapshotName(const CustomGuiSnapshotBank& bank, const std::string& baseName = "Snapshot") const;
    CustomGuiSnapshotBank* getOrCreateCustomGuiSnapshotBank(const std::string& panelId);
    int getNextAvailableCustomGuiSnapshotSlot(const CustomGuiSnapshotBank& bank) const;

    void migrateCanvasPanelsTo(ofxOceanodeCustomGuiService& target, const std::map<std::string,std::string>& names,
        std::vector<CustomGuiPanelData>* stagedPanels = nullptr, std::vector<CustomGuiSnapshotBank>* stagedBanks = nullptr);
    ofxOceanodeContainer& owner;
    std::vector<CustomGuiPanelData> customGuiPanelsData;
    std::vector<std::unique_ptr<ofxOceanodeCustomGuiPanel>> customGuiPanels;
    std::vector<CustomGuiSnapshotBank> customGuiSnapshotBanks;
    mutable std::unordered_map<const ofxOceanodeAbstractParameter*, std::string> customGuiParameterPathCache;
    mutable std::unordered_map<std::string, std::unordered_set<std::string>> customGuiPanelParameterIndex;
    mutable std::unordered_set<std::string> customGuiPublishedParameterIndex;
    mutable bool customGuiMembershipIndexDirty = true;
    std::string customGuiStoragePath;
    std::string windowHostLabel;
    bool customGuisDirty = false;
    bool customGuiParametersNeedPruning = false;
    bool customGuiSnapshotsDirty = false;
    bool customGuiCreateModalOpen = false;
    std::string pendingCustomGuiName = "Custom GUI";
    std::string pendingDeletedCustomGuiPanelId;
    std::string pendingCustomGuiParameterPath;
    CustomGuiWidgetType pendingCustomGuiWidgetType = CustomGuiWidgetType::Slider;
    bool pendingCustomGuiOpenInEdit = true;

};
