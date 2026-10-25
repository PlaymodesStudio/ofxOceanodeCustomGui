#!/usr/bin/env python3
"""Native CustomGui morph coverage using the sibling Oceanode OF/ImGui harness."""
import os
from pathlib import Path
import sys

addon = Path(__file__).resolve().parents[1]
core = Path(os.environ.get('OCEANODE_ROOT', addon.parent / 'ofxOceanode'))
sys.path.insert(0, str(core / 'tests'))
import custom_gui_addon_regression as gui_tests
import macro_mixer_regression as native
from custom_gui_test_support import enable_custom_gui

os.environ['OCEANODE_CUSTOMGUI_ROOT'] = str(addon)
extra_sources, extra_includes = enable_custom_gui(native)
native.PRELUDE += '#include "customGuiSnapshots.h"\n'
common = gui_tests.COMMON.replace('        addParameter(value.set', '''        addParameter(mode.set("Mode",0,0,8));
        addParameter(toggle.set("Toggle",false));
        addParameter(text.set("Text",std::string("A")));
        addParameter(freq.set("Freq",100.f,1.f,20000.f));
        addParameter(tint.set("Tint",ofColor(0,20,40,255),ofColor(0),ofColor(255)));
        addParameter(value.set''').replace('    ofParameter<float> value;', '''    ofParameter<int> mode;
    ofParameter<bool> toggle;
    ofParameter<std::string> text;
    ofParameter<float> freq;
    ofParameter<ofColor> tint;
    ofParameter<float> value;''')
native.CASES = common + r'''
    ofxOceanodeContainer root(registry,types,transport);root.setCanvasID("MorphTest");
    auto& node=root.createNode(make_unique<GuiProbe>(),1);
    auto& probe=static_cast<GuiProbe&>(node.getNodeModel());
    ofxOceanodeCustomGui::attach(root);
    auto& gui=ofxOceanodeCustomGui::get(root);
    const auto panel=gui.createCustomGuiPanel("Morph").id;
    for(const string key:{"Value","Values","Mode","Toggle","Text","Freq","Tint"})
        assert(gui.addParameterToCustomGui(panel,parameter(node,key),gui.getDefaultCustomGuiWidgetType(parameter(node,key))));
    assert(!gui.storeCustomGuiSnapshotToSlot(panel,0,"A").empty());
    probe.value=.8f;probe.values=vector<float>{.9f};probe.mode=4;probe.toggle=true;probe.text="B";
    probe.freq=10000.f;probe.tint=ofColor(200,120,80,255);
    assert(!gui.storeCustomGuiSnapshotToSlot(panel,1,"B").empty());
    auto settings=[&]() -> CustomGuiSnapshotMorphSettings& {return *gui.getCustomGuiSnapshotMorphSettings(panel);};
    auto near=[](float a,float b){assert(std::abs(a-b)<.0001f);};
    settings().a=0;settings().b=1;settings().curve=0;settings().amount=.25f;
    assert(gui.applyCustomGuiSnapshotMorph(panel));
    near(probe.value,.35f);near(probe.freq,316.22776f);
    assert(probe.mode==0 && !probe.toggle && probe.text.get()=="A");
    assert(probe.tint.get()==ofColor(50,45,50,255));
    assert(probe.values.get().size()==2);near(probe.values.get()[0],.3f);near(probe.values.get()[1],.375f);
    settings().amount=.5f;assert(gui.applyCustomGuiSnapshotMorph(panel));
    near(probe.value,.5f);assert(probe.mode==4 && probe.toggle && probe.text.get()=="B");
    assert(gui.getCustomGuiSnapshotBank(panel)->currentSnapshotId.empty());
    settings().switchPoint=2;settings().amount=.99f;assert(gui.applyCustomGuiSnapshotMorph(panel));assert(probe.mode==0);
    settings().amount=1;assert(gui.applyCustomGuiSnapshotMorph(panel));assert(probe.mode==4 && probe.values.get().size()==1);
    settings().switchPoint=0;settings().amount=.01f;assert(gui.applyCustomGuiSnapshotMorph(panel));assert(probe.mode==4);
    settings().curve=2;settings().amount=.5f;assert(gui.applyCustomGuiSnapshotMorph(panel));near(probe.value,.275f);
    settings().curve=3;assert(gui.applyCustomGuiSnapshotMorph(panel));near(probe.value,.725f);
    settings().curve=1;assert(gui.applyCustomGuiSnapshotMorph(panel));near(probe.value,.5f);
    // A morph stored midway is an ordinary snapshot, usable as a new endpoint.
    assert(!gui.storeCustomGuiSnapshotToSlot(panel,2,"Middle").empty());
    settings().a=2;settings().amount=0;assert(gui.applyCustomGuiSnapshotMorph(panel));near(probe.value,.5f);
    // Manual recall jumps by default; timed recall starts at the live value.
    settings().glide=true;settings().beats=false;settings().time=4;settings().curve=0;
    probe.value=.4f;
    const double before=ofGetElapsedTimef();assert(gui.recallCustomGuiSnapshotSlot(panel,1));
    gui.updateSnapshotMorphs(before+2);assert(probe.value>.59f && probe.value<.61f);
    // Interrupt a glide from its current value, then finish exactly at A.
    const float live=probe.value;
    const double restarted=ofGetElapsedTimef();assert(gui.recallCustomGuiSnapshotSlot(panel,0));
    gui.updateSnapshotMorphs(restarted+2);near(probe.value,(live+.2f)/2);
    gui.updateSnapshotMorphs(restarted+5);near(probe.value,.2f);assert(probe.mode==0);
    // Beats use the canvas tempo (4 beats at 60 BPM = 4 seconds).
    transport->setBpm(60);settings().beats=true;
    const double beatStart=ofGetElapsedTimef();assert(gui.recallCustomGuiSnapshotSlot(panel,1));
    gui.updateSnapshotMorphs(beatStart+2);assert(probe.value>.49f && probe.value<.51f);
    settings().a=0;settings().amount=0;assert(gui.applyCustomGuiSnapshotMorph(panel));
    gui.updateSnapshotMorphs(beatStart+10);near(probe.value,.2f); // slider cancels glide
    settings().time=0;assert(gui.recallCustomGuiSnapshotSlot(panel,1));near(probe.value,.8f);
    // Persistence restores settings without starting an A/B apply or glide.
    settings().amount=.3f;assert(root.savePreset("Saved"));
    assert(root.loadPreset("Saved"));
    assert(settings().a==0 && settings().b==1 && settings().glide && settings().beats);
    near(settings().amount,.3f);gui.updateSnapshotMorphs(ofGetElapsedTimef()+100);
    auto* loaded=root.getDynamicNodes().at("Gui Probe").at(1).get();
    near(loaded->getNodeModel().getParameter<float>("Value"),.8f);
    // Legacy banks default to instant recall.
    auto bankJson=customGuiSnapshotBankToJson(*gui.getCustomGuiSnapshotBank(panel));bankJson.erase("morph");
    assert(!customGuiSnapshotBankFromJson(bankJson).morph.glide);
    // Node controls and the panel share settings; automation applies A/B.
    auto& controller=root.createNode(make_unique<customGuiSnapshots>(),1);
    ofEventArgs args;controller.getNodeModel().update(args);
    controller.getNodeModel().getParameter<float>("Morph")=.5f;
    near(loaded->getNodeModel().getParameter<float>("Value"),.5f);
    near(settings().amount,.5f);
    // Connected inputs take precedence throughout recall and morphing.
    auto& source=root.createNode(make_unique<GuiProbe>(),2);
    assert(root.createConnection(parameter(source,"Value"),parameter(*loaded,"Value")));
    source.getNodeModel().getParameter<float>("Value")=.65f;
    settings().amount=1;assert(gui.applyCustomGuiSnapshotMorph(panel));
    near(loaded->getNodeModel().getParameter<float>("Value"),.65f);
    settings().glide=false;assert(gui.recallCustomGuiSnapshotSlot(panel,0));
    near(loaded->getNodeModel().getParameter<float>("Value"),.65f);
    // Old snapshots cannot write a control that has become Scope-only.
    auto& loadedFreq=loaded->getNodeModel().getParameter<float>("Freq");loadedFreq=555.f;
    const auto freqPath=gui.getCustomGuiParameterPath(parameter(*loaded,"Freq"));
    for(auto& widget:gui.getCustomGuiPanelData(panel)->layout.widgets)
        if(widget.parameterRef.parameterPath==freqPath)widget.type=CustomGuiWidgetType::Scope;
    assert(gui.recallCustomGuiSnapshotSlot(panel,1));near(loadedFreq,555.f);
    // The shared controls render without an open graphics backend.
    auto* context=ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize=ImVec2(1400,1000);
    unsigned char* pixels;int w,h;io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    for(int frame=0;frame<3;++frame){
        io.DeltaTime=1.f/60;ImGui::NewFrame();ImGui::Begin("Morph");gui.drawCustomGuiSnapshotMorph(panel);ImGui::End();ImGui::Render();
    }
    ImGui::DestroyContext(context);
    // Removed bindings are no longer owned by a snapshot.
    assert(gui.removeParameterFromCustomGui(panel,parameter(*loaded,"Value")));
    settings().glide=false;assert(gui.recallCustomGuiSnapshotSlot(panel,0));
    near(loaded->getNodeModel().getParameter<float>("Value"),.65f);
    std::cout<<"CustomGui morph regression passed: A/B, curves, switches, log frequency, colors, vector sizes, intermediate stores, timed/interrupted glides, tempo, cancellation, persistence, node automation, connected inputs, Scope exclusion, rendering and removed bindings.\n";
}
'''
if __name__ == '__main__':
    native.main(extra_sources, extra_includes)
