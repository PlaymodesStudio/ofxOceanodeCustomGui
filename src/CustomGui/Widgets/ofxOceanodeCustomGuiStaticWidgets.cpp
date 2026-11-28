
#include "CustomGui/Widgets/ofxOceanodeCustomGuiStaticWidgets.h"
#include "CustomGui/Widgets/ofxOceanodeCustomGuiWidgetHelpers.h"
#include "ofxOceanodeCustomGuiService.h"
#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <cstdio>

namespace {

using namespace ofxOceanodeCustomGuiWidgetHelpers;

ofColor matrixColorFromConfig(const CustomGuiWidget& widget, const char* key, const ofColor& fallback)
{
    if(widget.config.contains(key) && widget.config[key].is_array()){
        return customGuiColorFromJson(widget.config[key], fallback);
    }
    return fallback;
}

void drawMatrixColorProperty(CustomGuiWidgetPropertiesContext& context, CustomGuiWidget& widget, const char* key, const char* label, const ofColor& fallback)
{
    ofColor color = matrixColorFromConfig(widget, key, fallback);
    float colorFloat[4] = {
        color.r / 255.0f,
        color.g / 255.0f,
        color.b / 255.0f,
        color.a / 255.0f
    };
    if(ImGui::ColorEdit4(label, colorFloat, ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_AlphaBar)){
        widget.config[key] = customGuiColorToJson(ofColor(colorFloat[0] * 255.0f,
                                                          colorFloat[1] * 255.0f,
                                                          colorFloat[2] * 255.0f,
                                                          colorFloat[3] * 255.0f));
        context.container.markCustomGuisDirty();
    }
}

bool renderLabelWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    ImGui::BeginGroup();
    const float fontScale = widgetValueFontScale(widget);
    ImGui::SetWindowFontScale(std::max(0.2f, context.zoom * fontScale));
    ImGui::TextWrapped("%s", widget.label.c_str());
    ImGui::SetWindowFontScale(std::max(0.5f, context.zoom));
    ImGui::EndGroup();
    return true;
}

bool renderBackgroundPanelWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    ImGui::BeginGroup();
    if(context.designMode){
        ImGui::InvisibleButton("##background", context.size);
        ImGui::SetNextItemAllowOverlap();
    }else{
        ImGui::Dummy(context.size);
    }
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    drawList->AddRectFilled(min, max, IM_COL32(widget.color.r, widget.color.g, widget.color.b, widget.color.a), 0.0f);

    const bool showLabel = widget.config.value("showLabel", true);
    if(showLabel && !widget.label.empty()){
        const ofColor labelColor = widgetLabelColor(widget, ofColor::black);
        const float labelFontScale = widgetLabelFontScale(widget);
        const float labelFontSize = ImGui::GetFontSize() * labelFontScale;
        const ImVec2 textPos(min.x + 8.0f, min.y + 6.0f);
        const float wrapWidth = std::max(1.0f, context.size.x - 16.0f);
        drawList->AddText(ImGui::GetFont(), labelFontSize, textPos,
                          IM_COL32(labelColor.r, labelColor.g, labelColor.b, labelColor.a),
                          widget.label.c_str(), nullptr, wrapWidth);
    }

    ImGui::EndGroup();
    return true;
}

bool renderTextWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    ImGui::BeginGroup();
    const float fontScale = widgetValueFontScale(widget);
    ImGui::InvisibleButton("##text", context.size);
    const bool hovered = ImGui::IsItemHovered();
    const std::string url = widget.config.value("url", std::string());
    if(!context.designMode && !url.empty() && ImGui::IsItemClicked(ImGuiMouseButton_Left)){
        ofLaunchBrowser(url);
    }
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetItemRectMin();
    const float fontSize = ImGui::GetFontSize() * fontScale;
    const ofColor textColor = (!url.empty() && hovered)
        ? ofColor(std::min(255, widget.color.r + 30),
                  std::min(255, widget.color.g + 30),
                  std::min(255, widget.color.b + 30),
                  widget.color.a)
        : widget.color;
    drawList->AddText(ImGui::GetFont(), fontSize, min, IM_COL32(textColor.r, textColor.g, textColor.b, textColor.a), widget.label.c_str(), nullptr, context.size.x);
    if(!url.empty()){
        const ImVec2 textSize = ImGui::GetFont()->CalcTextSizeA(fontSize, context.size.x, 0.0f, widget.label.c_str());
        const float underlineY = min.y + textSize.y + 1.0f;
        drawList->AddLine(ImVec2(min.x, underlineY), ImVec2(min.x + textSize.x, underlineY),
                          IM_COL32(textColor.r, textColor.g, textColor.b, textColor.a), 1.0f);
    }
    ImGui::EndGroup();
    return true;
}

bool renderImageWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    ImGui::BeginGroup();
    ImGui::InvisibleButton("##image", context.size);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const std::string imagePath = widget.config.value("imagePath", std::string());
    auto image = context.loadWidgetImage(imagePath);
    if(image != nullptr && image->isAllocated()){
        ImTextureID textureID = (ImTextureID)(uintptr_t)image->getTexture().texData.textureID;
        drawList->AddImage(textureID, min, max, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, widget.color.a));
    }else{
        drawList->AddRect(min, max, IM_COL32(160, 160, 160, 180), 0.0f);
        drawList->AddText(ImVec2(min.x + 6.0f, min.y + 6.0f), IM_COL32(200, 200, 200, 220), imagePath.empty() ? "Image path..." : "Image not found");
    }
    ImGui::EndGroup();
    return true;
}

bool renderLineWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    ImGui::BeginGroup();
    if(context.designMode){
        ImGui::InvisibleButton("##line", context.size);
    }else{
        ImGui::Dummy(context.size);
    }

    const bool horizontal = widget.config.value("horizontal", true);
    const float lineWeight = std::max(1.0f, widget.config.value("lineWeight", 2.0f));
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const ImU32 color = IM_COL32(widget.color.r, widget.color.g, widget.color.b, widget.color.a);

    if(horizontal){
        const float y = (min.y + max.y) * 0.5f;
        drawList->AddLine(ImVec2(min.x, y), ImVec2(max.x, y), color, lineWeight);
    }else{
        const float x = (min.x + max.x) * 0.5f;
        drawList->AddLine(ImVec2(x, min.y), ImVec2(x, max.y), color, lineWeight);
    }

    ImGui::EndGroup();
    return true;
}

bool renderSnapshotMatrixWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    const CustomGuiSnapshotBank* bank = context.container.getCustomGuiSnapshotBank(context.panelId);
    const int rows = std::max(1, widget.config.value("rows", 2));
    const int cols = std::max(1, widget.config.value("cols", 4));
    const bool showNames = widget.config.value("showSnapshotNames", true);
    const float spacingX = ImGui::GetStyle().ItemSpacing.x;
    const float spacingY = ImGui::GetStyle().ItemSpacing.y;
    const ImVec2 itemSize = widgetItemSize(context);
    const float btnW = std::max(18.0f, (itemSize.x - spacingX * (cols - 1)) / cols);
    const float btnH = std::max(18.0f, (itemSize.y - spacingY * (rows - 1)) / rows);
    const ofColor activeColor = matrixColorFromConfig(widget, "activeColor", ofColor(102, 0, 0, 255));
    const ofColor filledColor = matrixColorFromConfig(widget, "filledColor", ofColor(51, 102, 0, 255));
    const ofColor emptyColor = matrixColorFromConfig(widget, "emptyColor", ofColor(70, 70, 70, 255));

    ImGui::BeginGroup();
    drawWidgetLabel(context, widget, context.label);
    ImGui::SetWindowFontScale(std::max(0.2f, context.zoom * widgetValueFontScale(widget)));
    for(int row = 0; row < rows; row++){
        for(int col = 0; col < cols; col++){
            if(col > 0) ImGui::SameLine();
            const int slot = row * cols + col;
            const CustomGuiSnapshotData* snapshot = context.container.getCustomGuiSnapshotBySlot(context.panelId, slot);
            const bool hasData = snapshot != nullptr;
            const bool isActive = bank != nullptr && snapshot != nullptr && bank->currentSnapshotId == snapshot->id;
            const ofColor buttonColor = isActive ? activeColor : (hasData ? filledColor : emptyColor);

            ImGui::PushID(slot);
            ImGui::PushStyleColor(ImGuiCol_Button, colorToImVec4(buttonColor));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colorToImVec4(buttonColor, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, colorToImVec4(buttonColor, 1.0f));

            std::string label = (hasData && showNames) ? snapshot->name : ofToString(slot + 1);
            if(ImGui::Button(label.c_str(), ImVec2(btnW, btnH)) && !context.designMode){
                context.container.recallCustomGuiSnapshotSlot(context.panelId, slot);
            }

            ImGui::PopStyleColor(3);
            ImGui::PopID();
        }
    }
    ImGui::SetWindowFontScale(std::max(0.5f, context.zoom));
    ImGui::EndGroup();
    return true;
}

void drawTextProperties(CustomGuiWidgetPropertiesContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    char urlBuffer[512];
    const std::string currentUrl = widget.config.value("url", std::string());
    std::snprintf(urlBuffer, sizeof(urlBuffer), "%s", currentUrl.c_str());
    if(ImGui::InputText("URL", urlBuffer, sizeof(urlBuffer))){
        widget.config["url"] = std::string(urlBuffer);
        context.container.markCustomGuisDirty();
    }
}

void drawImageProperties(CustomGuiWidgetPropertiesContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    char pathBuffer[512];
    const std::string currentPath = widget.config.value("imagePath", std::string());
    std::snprintf(pathBuffer, sizeof(pathBuffer), "%s", currentPath.c_str());
    if(ImGui::InputText("Image Path", pathBuffer, sizeof(pathBuffer))){
        widget.config["imagePath"] = std::string(pathBuffer);
        context.container.markCustomGuisDirty();
    }

    if(ImGui::Button("Browse...")){
        std::string defaultPath;
        if(!currentPath.empty()){
            ofFile currentFile(currentPath);
            if(currentFile.exists()){
                defaultPath = currentFile.isDirectory() ? currentFile.getAbsolutePath() : currentFile.getEnclosingDirectory();
            }else{
                defaultPath = ofFilePath::getEnclosingDirectory(currentPath, false);
            }
        }

        ofFileDialogResult result = ofSystemLoadDialog("Select image", false, defaultPath);
        if(result.bSuccess){
            widget.config["imagePath"] = result.getPath();
            context.container.markCustomGuisDirty();
        }
    }

    ImGui::SameLine();
    if(ImGui::Button("Clear")){
        widget.config["imagePath"] = "";
        context.container.markCustomGuisDirty();
    }

    bool sendToBack = widget.config.value("sendToBack", false);
    if(ImGui::Checkbox("Send To Back", &sendToBack)){
        widget.config["sendToBack"] = sendToBack;
        context.container.markCustomGuisDirty();
    }
}

void drawLineProperties(CustomGuiWidgetPropertiesContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    bool horizontal = widget.config.value("horizontal", true);
    if(ImGui::Checkbox("Horizontal", &horizontal)){
        widget.config["horizontal"] = horizontal;
        widget.spanW = horizontal ? std::max(2, widget.spanW) : 1;
        widget.spanH = horizontal ? 1 : std::max(2, widget.spanH);
        context.container.markCustomGuisDirty();
    }

    float lineWeight = std::max(1.0f, widget.config.value("lineWeight", 2.0f));
    if(ImGui::InputFloat("Line Weight", &lineWeight, 0.5f, 1.0f, "%.1f")){
        widget.config["lineWeight"] = std::max(1.0f, lineWeight);
        context.container.markCustomGuisDirty();
    }

    float lineColor[4] = {
        widget.color.r / 255.0f,
        widget.color.g / 255.0f,
        widget.color.b / 255.0f,
        widget.color.a / 255.0f
    };
    if(ImGui::ColorEdit4("Line Color", lineColor, ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_AlphaBar)){
        widget.color = ofColor(lineColor[0] * 255.0f,
                               lineColor[1] * 255.0f,
                               lineColor[2] * 255.0f,
                               lineColor[3] * 255.0f);
        context.container.markCustomGuisDirty();
    }
}

void drawSnapshotMatrixProperties(CustomGuiWidgetPropertiesContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    int rows = std::max(1, widget.config.value("rows", 2));
    int cols = std::max(1, widget.config.value("cols", 4));
    if(ImGui::InputInt("Rows", &rows)){
        widget.config["rows"] = std::max(1, rows);
        context.container.markCustomGuisDirty();
    }
    if(ImGui::InputInt("Cols", &cols)){
        widget.config["cols"] = std::max(1, cols);
        context.container.markCustomGuisDirty();
    }

    bool showNames = widget.config.value("showSnapshotNames", true);
    if(ImGui::Checkbox("Show Names", &showNames)){
        widget.config["showSnapshotNames"] = showNames;
        context.container.markCustomGuisDirty();
    }

    drawMatrixColorProperty(context, widget, "activeColor", "Active Color", ofColor(102, 0, 0, 255));
    drawMatrixColorProperty(context, widget, "filledColor", "Filled Color", ofColor(51, 102, 0, 255));
    drawMatrixColorProperty(context, widget, "emptyColor", "Empty Color", ofColor(70, 70, 70, 255));
}

void initializeTextWidget(CustomGuiWidget& widget, ofxOceanodeAbstractParameter&)
{
    widget.config["valueFontScale"] = 1.0f;
}

void initializeImageWidget(CustomGuiWidget& widget, ofxOceanodeAbstractParameter&)
{
    widget.config["imagePath"] = "";
    widget.config["sendToBack"] = false;
}

void initializeBackgroundPanelWidget(CustomGuiWidget& widget, ofxOceanodeAbstractParameter&)
{
    widget.config["showLabel"] = true;
    widget.config["labelFontScale"] = 1.0f;
    widget.config["valueFontScale"] = 1.0f;
    ensureWidgetLabelColor(widget);
}

void initializeLineWidget(CustomGuiWidget& widget, ofxOceanodeAbstractParameter&)
{
    widget.spanW = 2;
    widget.spanH = 1;
    widget.config["horizontal"] = true;
    widget.config["lineWeight"] = 2.0f;
}

void initializeSnapshotMatrixWidget(CustomGuiWidget& widget, ofxOceanodeAbstractParameter&)
{
    widget.spanW = 4;
    widget.spanH = 2;
    widget.config["rows"] = 2;
    widget.config["cols"] = 4;
    widget.config["showSnapshotNames"] = true;
    widget.config["activeColor"] = customGuiColorToJson(ofColor(102, 0, 0, 255));
    widget.config["filledColor"] = customGuiColorToJson(ofColor(51, 102, 0, 255));
    widget.config["emptyColor"] = customGuiColorToJson(ofColor(70, 70, 70, 255));
    ensureWidgetLabelColor(widget);
}


// ── Randomizer ─────────────────────────────────────────────────────────────
// A button that sets the panel's parameters to random values within their
// ranges: every parameter a widget of this panel shows (float, int, bool,
// float vector), except the ones excluded in the widget's properties and the
// notes a playing PianoKeyboard drives (its Gate and Pitch). config:
//   exclude  parameter paths left alone
//   groups   {path: n}: parameters with the same n > 0 share one random draw,
//            each scaled into its own range (like Reaktor knobs on one MIDI CC)
//   amount   1 jumps to the random values, less moves that far toward them
// Values are written into the parameters, so snapshots keep recalling them;
// a parameter fed by a cable is skipped.

std::vector<std::string> randomizerCandidates(ofxOceanodeCustomGuiService& service, const CustomGuiPanelData& panel)
{
    std::set<std::string> skip;
    for(const auto& w : panel.layout.widgets){
        if(w.type == CustomGuiWidgetType::PianoKeyboard && w.config.value("play", false)){
            skip.insert(w.parameterRef.parameterPath);
            skip.insert(w.config.value("pitchPath", std::string()));
        }
    }
    std::vector<std::string> paths;
    for(const auto& w : panel.layout.widgets){
        const std::string& path = w.parameterRef.parameterPath;
        if(path.empty() || skip.count(path) || std::find(paths.begin(), paths.end(), path) != paths.end()) continue;
        if(w.type == CustomGuiWidgetType::Scope || w.type == CustomGuiWidgetType::CustomRegion ||
           w.type == CustomGuiWidgetType::VUMeter || w.type == CustomGuiWidgetType::Waveform ||
           w.type == CustomGuiWidgetType::FFT) continue;
        auto* p = service.findCustomGuiParameter(path);
        if(p == nullptr) continue;
        if(isFloatParameter(*p) || isIntParameter(*p) || isFloatVectorParameter(*p) || p->valueType() == typeid(bool).name())
            paths.push_back(path);
    }
    return paths;
}

void applyRandomizer(ofxOceanodeCustomGuiService& service, const CustomGuiPanelData& panel, const CustomGuiWidget& widget)
{
    static std::mt19937 rng{std::random_device{}()};
    auto draw = [&](){ return std::uniform_real_distribution<float>(0.f, 1.f)(rng); };
    std::set<std::string> exclude;
    if(widget.config.contains("exclude") && widget.config["exclude"].is_array())
        for(const auto& e : widget.config["exclude"]) if(e.is_string()) exclude.insert(e.get<std::string>());
    const ofJson groups = widget.config.value("groups", ofJson::object());
    const float a = ofClamp(widget.config.value("amount", 1.0f), 0.f, 1.f);
    std::map<int, float> shared;
    for(const auto& path : randomizerCandidates(service, panel)){
        if(exclude.count(path)) continue;
        auto* p = service.findCustomGuiParameter(path);
        if(p == nullptr || p->hasInConnection()) continue;
        const int group = groups.contains(path) && groups[path].is_number() ? groups[path].get<int>() : 0;
        auto pick = [&](){
            if(group <= 0) return draw();
            auto it = shared.find(group);
            if(it != shared.end()) return it->second;
            return shared[group] = draw();
        };
        if(isFloatParameter(*p)){
            auto& f = p->cast<float>().getParameter();
            f = ofLerp(f.get(), ofLerp(f.getMin(), f.getMax(), pick()), a);
        }else if(isIntParameter(*p)){
            auto& i = p->cast<int>().getParameter();
            i = (int)std::round(ofLerp((float)i.get(), ofLerp((float)i.getMin(), (float)i.getMax(), pick()), a));
        }else if(p->valueType() == typeid(bool).name()){
            auto& b = p->cast<bool>().getParameter();
            if(draw() < a) b = pick() >= 0.5f;
        }else if(isFloatVectorParameter(*p)){
            auto& v = p->cast<std::vector<float>>().getParameter();
            auto value = v.get();
            const float r = group > 0 ? pick() : 0.f;
            for(size_t k = 0; k < value.size(); ++k){
                const float mn = k < v.getMin().size() ? v.getMin()[k] : (v.getMin().empty() ? 0.f : v.getMin()[0]);
                const float mx = k < v.getMax().size() ? v.getMax()[k] : (v.getMax().empty() ? 1.f : v.getMax()[0]);
                value[k] = ofLerp(value[k], ofLerp(mn, mx, group > 0 ? r : draw()), a);
            }
            v = value;
        }
    }
}

bool renderRandomizerWidget(CustomGuiWidgetRenderContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    const ImVec2 size = widgetItemSize(context);
    const ofColor body = widgetBodyColor(widget, ofColor(62, 62, 70, 255));
    ImGui::BeginGroup();
    ImGui::PushStyleColor(ImGuiCol_Button, colorToImVec4(body));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colorToImVec4(widget.color));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, colorToImVec4(widget.color));
    ImGui::SetWindowFontScale(std::max(0.2f, context.zoom * widgetLabelFontScale(widget)));
    const std::string label = (widget.label.empty() ? std::string("Randomize") : widget.label) + "##randomizer";
    if(ImGui::Button(label.c_str(), size) && !context.designMode){
        if(const auto* panel = context.container.getCustomGuiPanelData(context.panelId))
            applyRandomizer(context.container, *panel, widget);
    }
    ImGui::SetWindowFontScale(std::max(0.5f, context.zoom));
    ImGui::PopStyleColor(3);
    ImGui::EndGroup();
    return true;
}

void drawRandomizerProperties(CustomGuiWidgetPropertiesContext& context, CustomGuiWidget& widget, ofxOceanodeAbstractParameter*)
{
    float amount = widget.config.value("amount", 1.0f);
    if(ImGui::SliderFloat("Amount", &amount, 0.f, 1.f)){
        widget.config["amount"] = amount;
        context.container.markCustomGuisDirty();
    }
    const CustomGuiPanelData* panel = context.getPanelData ? context.getPanelData() : nullptr;
    if(panel == nullptr) return;
    if(!widget.config.contains("exclude") || !widget.config["exclude"].is_array()) widget.config["exclude"] = ofJson::array();
    if(!widget.config.contains("groups") || !widget.config["groups"].is_object()) widget.config["groups"] = ofJson::object();
    auto& exclude = widget.config["exclude"];
    auto& groups = widget.config["groups"];
    const auto paths = randomizerCandidates(context.container, *panel);
    ImGui::TextDisabled("Randomized (untick to leave one alone; group: same number = same draw)");
    if(ImGui::SmallButton("All")){ exclude = ofJson::array(); context.container.markCustomGuisDirty(); }
    ImGui::SameLine();
    if(ImGui::SmallButton("None")){ exclude = ofJson::array(); for(const auto& p : paths) exclude.push_back(p); context.container.markCustomGuisDirty(); }
    // the label each parameter has on this panel
    std::map<std::string, std::string> labels;
    for(const auto& w : panel->layout.widgets) if(!w.parameterRef.parameterPath.empty() && !w.label.empty()) labels[w.parameterRef.parameterPath] = w.label;
    if(ImGui::BeginChild("##randomizerTargets", ImVec2(0, std::min(360.f, 26.f + 24.f * (float)paths.size())), true)){
        for(size_t i = 0; i < paths.size(); ++i){
            const std::string& path = paths[i];
            ImGui::PushID((int)i);
            bool on = std::find(exclude.begin(), exclude.end(), path) == exclude.end();
            if(ImGui::Checkbox("##on", &on)){
                if(on) exclude.erase(std::remove(exclude.begin(), exclude.end(), ofJson(path)), exclude.end());
                else exclude.push_back(path);
                context.container.markCustomGuisDirty();
            }
            ImGui::SameLine();
            int group = groups.contains(path) && groups[path].is_number() ? groups[path].get<int>() : 0;
            ImGui::SetNextItemWidth(36);
            if(ImGui::DragInt("##group", &group, 0.1f, 0, 128)){
                if(group > 0) groups[path] = group; else groups.erase(path);
                context.container.markCustomGuisDirty();
            }
            ImGui::SameLine();
            const auto label = labels.find(path);
            if(label != labels.end()) ImGui::Text("%s  ", label->second.c_str()), ImGui::SameLine();
            ImGui::TextDisabled("%s", path.c_str());
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

void initializeRandomizerWidget(CustomGuiWidget& widget, ofxOceanodeAbstractParameter&)
{
    widget.spanW = 3;
    widget.spanH = 2;
    widget.config["amount"] = widget.config.value("amount", 1.0f);
    ensureWidgetLabelColor(widget);
}
} // namespace

namespace ofxOceanodeCustomGuiStaticWidgets {

void registerWidgets(ofxOceanodeCustomGuiWidgetRegistry& registry)
{
    registerWidget(registry, CustomGuiWidgetType::Label,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   [](CustomGuiWidget&, ofxOceanodeAbstractParameter&){},
                   renderLabelWidget);

    registerWidget(registry, CustomGuiWidgetType::BackgroundPanel,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   initializeBackgroundPanelWidget,
                   renderBackgroundPanelWidget);

    registerWidget(registry, CustomGuiWidgetType::Text,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   initializeTextWidget,
                   renderTextWidget,
                   drawTextProperties);

    registerWidget(registry, CustomGuiWidgetType::Line,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   initializeLineWidget,
                   renderLineWidget,
                   drawLineProperties);

    registerWidget(registry, CustomGuiWidgetType::Image,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   initializeImageWidget,
                   renderImageWidget,
                   drawImageProperties);

    registerWidget(registry, CustomGuiWidgetType::Randomizer,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   initializeRandomizerWidget,
                   renderRandomizerWidget,
                   drawRandomizerProperties);

    registerWidget(registry, CustomGuiWidgetType::SnapshotMatrix,
                   [](ofxOceanodeAbstractParameter&){ return false; },
                   initializeSnapshotMatrixWidget,
                   renderSnapshotMatrixWidget,
                   drawSnapshotMatrixProperties);
}

} // namespace ofxOceanodeCustomGuiStaticWidgets
