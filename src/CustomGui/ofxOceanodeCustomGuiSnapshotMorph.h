#pragma once
#include "ofxOceanodeCustomGuiLayout.h"
#include <algorithm>
#include <cmath>

// Shared with the box synth snapshot controls: curve first, then discrete switch.
namespace customGuiSnapshotMorph {
inline float curve(float u, int shape) {
    u = ofClamp(u, 0.0f, 1.0f);
    switch(shape) {
        case 1: return u * u * (3.0f - 2.0f * u);
        case 2: return u * u * u;
        case 3: return 1.0f - (1.0f-u) * (1.0f-u) * (1.0f-u);
        default: return u;
    }
}
inline bool switched(float t, int point) {
    return point == 0 ? t > 0.0f : point == 1 ? t >= 0.5f : t >= 1.0f;
}
inline bool logKey(const std::string& key) {
    if(key.find("Curve") != std::string::npos) return false;
    for(const char* word : {"Hz", "Freq", "Formant", "Fundamental", "Lowpass", "Ratio", "Rate",
                           "Delay", "Attack", "Decay", "Release", "Time", "Cutoff"})
        if(key.find(word) != std::string::npos) return true;
    return false;
}
inline ofJson blend(const CustomGuiSnapshotValue& a, const CustomGuiSnapshotValue& b,
                    float t, bool sw, const std::string& name) {
    if(t <= 0.0f) return a.value;
    if(t >= 1.0f) return b.value;
    if(a.type != b.type) return sw ? b.value : a.value;
    // Router snapshots encode integers as floats too. Use the recorded type,
    // rather than JSON's number kind, so modes and integer lists stay discrete.
    const bool color = a.type == typeid(ofColor).name() || a.type == typeid(ofFloatColor).name();
    const bool continuous = a.type == typeid(float).name() || a.type == typeid(std::vector<float>).name();
    if(!continuous && !color) return sw ? b.value : a.value;
    auto number = [&](const ofJson& x, const ofJson& y) -> ofJson {
        const double av = x.get<double>(), bv = y.get<double>();
        double v = !color && logKey(name) && av > 0 && bv > 0
            ? std::exp(std::log(av) + (std::log(bv)-std::log(av))*t) : av + (bv-av)*t;
        if(a.type == typeid(ofColor).name()) return static_cast<int>(std::round(v));
        return v;
    };
    if(color){
        ofJson result = ofJson::object();
        for(const char* c : {"r", "g", "b", "a"}) result[c] = number(a.value.at(c), b.value.at(c));
        return result;
    }
    if(a.value.is_number() && b.value.is_number()) return number(a.value, b.value);
    if(a.value.is_array() && b.value.is_array() && !a.value.empty() && !b.value.empty()){
        ofJson result = ofJson::array();
        for(size_t i = 0; i < std::max(a.value.size(), b.value.size()); ++i)
            result.push_back(number(a.value[std::min(i, a.value.size()-1)], b.value[std::min(i, b.value.size()-1)]));
        return result;
    }
    return sw ? b.value : a.value;
}
}
