// C++ parity oracle for the D9 menu controls: compiles the real Code/BF2/Menu
// classes and the BFMeme toolkit, reads the same operation script as the Blood
// runner in ../runner.blood and prints the same TSV columns.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#define private public
#define protected public
#include "External/BFMeme/System.h"
#include "External/BFMeme/EventQueue.h"
#include "External/BFMeme/Node.h"
#include "External/BFMeme/PictureNode.h"
#include "External/BFMeme/SliderNode.h"
#include "External/BFMeme/Action.h"
#include "External/BFMeme/Effect.h"
#include "External/BFMeme/Quad.h"
#include "External/BFMeme/Style.h"
#include "External/BFMeme/Data.h"
#include "External/BFMeme/FloatData.h"
#include "External/BFMeme/TypeDescriptor.h"
#include "Menu/Font.h"
#include "Menu/BfButtonNode.h"
#include "Menu/Bf2ButtonNode.h"
#include "Menu/BfSliderNode.h"
#include "Menu/BfFixedSliderNode.h"
#include "Menu/Bf2SliderNode.h"
#include "Menu/Bf2FixedSliderNode.h"
#include "Menu/BfEditNode.h"
#include "Menu/BfEditNodeInt.h"
#include "Menu/Bf2EditNode.h"
#include "Menu/BfEditData.h"
#include "Menu/BfListBoxData.h"
#include "Menu/BfNewListBoxNode.h"
#include "Menu/Bf2NewListBoxNode.h"
#include "Menu/BfGameMenu/BfListBoxNode.h"
#include "IO/Input/Input.h"
#undef protected
#undef private

#include "Core/Debug.h"
namespace dice { namespace hfe {
Debug::Debug(DebugType, const std::string&, int, const std::string&) {}
Debug::~Debug() {}
} }
namespace dice { namespace meme {
class Bf2ObjectMarkerNode { public: static TypeDescriptor* getClassType(); bool clearShowFlagsForHud(); };
class PathNode : public Node { public: virtual bool resetTransition(); };
TypeDescriptor* Bf2ObjectMarkerNode::getClassType() { return nullptr; }
bool Bf2ObjectMarkerNode::clearShowFlagsForHud() { return false; }
bool PathNode::resetTransition() { return false; }
bool saveNamedObject(System*, Object*&) { return false; }
class Pointer { public: static TypeDescriptor* getClassType(); };
TypeDescriptor* Pointer::getClassType() { return nullptr; }
bool positionPointer(System*, Pointer*, float, float) { return false; }
bool updatePointer(System*, Pointer*, float) { return true; }
bool paintPointer(System*, Pointer*) { return true; }
bool pointerEvent1(System*, Pointer*, int, int, int) { return false; }
bool pointerEvent2(System*, Pointer*, int, int) { return false; }
Style::Style(const char*, FontHandle font) : m_font(font), m_shadowFont(0), m_name(nullptr), m_scale(1.0f), m_reciprocalScale(1.0f) {}
Style::~Style() {}
TypeDescriptor* Style::getType() { return nullptr; }
unsigned int Style::getObjectSize() { return sizeof(Style); }
const char* Style::getName() { return m_name; }
bool Style::setName(const char*) { return true; }
bool Style::streamProperties(System*, Stream*) { return true; }
float Style::getCharacterWidth(System*, int) { return 8.0f; }
float Style::getDataWidth(System*, Data*, int) { return 0.0f; }
float Style::getStringWidth(System*, const char*) { return 0.0f; }
void Style::drawText(System*, Data*, int, const Rect*, const Rect*, RenderContext*) {}
void Style::prepareFont() {}
void Style::positionGlyph(Rect*, const GlyphMetrics*, float*, float*) {}
void Style::positionGlyphInt(Rect*, const GlyphMetrics*, int*, int*) {}
TypeDescriptor* Style::getClassType() { return nullptr; }
// Menu font methods referenced by BfEditNode/BfListBoxData; never painted here.
hfe::menu::Font::Font(const char*) : m_references(0) {}
hfe::menu::Font::~Font() {}
bool hfe::menu::Font::drawCharacter(int, dice::meme::Quad*) { return false; }
float hfe::menu::Font::getHeight() { return 12.0f; }
bool hfe::menu::Font::getGlyphMetrics(int, dice::meme::GlyphMetrics*) { return false; }
float hfe::menu::Font::getKerning(int, int) { return 0.0f; }
} }


namespace dice { namespace hfe { namespace io {
class StubInputDevice : public IAdvancedInputDevice {
public:
    bool down = false;
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned int) const override { return nullptr; }
    InputDeviceTypes getType() const override { return static_cast<InputDeviceTypes>(0); }
    bool setCooperativeMode(InputDeviceMode) override { return true; }
    InputDeviceMode getCooperativeMode() const override { return static_cast<InputDeviceMode>(0); }
    bool activate() override { return true; }
    bool deActivate() override { return true; }
    void update(float) override {}
    bool isActive() const override { return true; }
    bool getNextInput(InputDeviceAxes&, InputDeviceButtons&, InputDeviceKeys&, bool&) override { return false; }
    int getNumAxes() const override { return 0; }
    float readAxis(InputDeviceAxes, bool) const override { return 0.0f; }
    void setInvertAxis(InputDeviceAxes, bool) override {}
    bool getInvertAxis(InputDeviceAxes) const override { return false; }
    void setAxisScale(InputDeviceAxes, float) override {}
    float getAxisScale(InputDeviceAxes) const override { return 1.0f; }
    void setAxisAdd(InputDeviceAxes, float) override {}
    float getAxisAdd(InputDeviceAxes) const override { return 0.0f; }
    int getNumButtons() const override { return 8; }
    bool buttonDown(InputDeviceButtons) const override { return down; }
    bool buttonPressed(InputDeviceButtons) const override { return down; }
    bool buttonReleased(InputDeviceButtons) const override { return !down; }
    float buttonPressedSampleLatency(InputDeviceButtons) const override { return 0.0f; }
};
class StubInputManager : public IInputDeviceManager {
public:
    StubInputDevice dev;
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 0; }
    void* queryInterface(unsigned int) const override { return nullptr; }
    bool initDevices(unsigned int*) override { return true; }
    IInputDevice* getInputDevice(InputDeviceFlags) const override { return const_cast<StubInputDevice*>(&dev); }
    unsigned int getInputDevices() const override { return 0; }
    bool activateDevices(unsigned int) override { return true; }
    bool deActivateDevices(unsigned int) override { return true; }
    void update(float) override {}
    unsigned int getActiveInputDevices() const override { return 0; }
    void* getAllDevices() override { return &dev; }
};
StubInputManager g_inputManager;
IBase* inputDeviceManager = &g_inputManager;
} } }

using namespace dice::meme;

namespace {

std::string asciiLower(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
float parseF32(const std::string& s) { return s.empty() ? 0.0f : static_cast<float>(std::strtod(s.c_str(), nullptr)); }
int parseI32(const std::string& s) { return s.empty() ? 0 : static_cast<int>(std::strtol(s.c_str(), nullptr, 10)); }
bool parseBool(const std::string& s) { return parseI32(s) != 0; }

std::string ntos(float v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.9g", static_cast<double>(v));
    return buf;
}
std::string itos(long long v) { return std::to_string(v); }
std::string b2i(bool b) { return b ? "1" : "0"; }
std::wstring widen(const std::string& s) {
    std::wstring w;
    for (unsigned char c : s) w.push_back(static_cast<wchar_t>(c));
    return w;
}
std::string narrowW(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s.push_back(c >= 0 && c < 128 ? static_cast<char>(c) : '?');
    return s;
}

class OracleSystem : public System {
public:
    OracleSystem(float w, float h) : System(w, h) {}
    bool drawTexture(TextureHandle t, Quad*) override {
        draws.push_back("t" + itos(static_cast<long long>(t)));
        return true;
    }
    bool drawCharacter(int, FontHandle, Quad*) override {
        draws.push_back("c");
        return true;
    }
    bool playSound(int sound, float) override {
        if (sound != 0) sounds.push_back(sound);
        return true;
    }
    bool getGlyphMetrics(int character, FontHandle, GlyphMetrics* m) override {
        if (character == 32) {
            m->leftBearing = 0.0f; m->width = 4.0f; m->rightBearing = 0.0f;
        } else {
            m->leftBearing = 0.0f; m->width = 7.0f; m->rightBearing = 1.0f;
        }
        m->height = 12.0f; m->verticalOffset = -10.0f;
        return true;
    }
    float getFontHeight(FontHandle) override { return 12.0f; }
    std::vector<std::string> draws;
    std::vector<int> sounds;
    int acted = 0;
};

struct RecordingAction : public Action {
    int id = 0;
    bool execute(System*, const Rect*, const NodeState*, const NodeInputEvent*) override;
};

std::map<int, RecordingAction*> g_actions;
OracleSystem* g_curSys = nullptr;
bool RecordingAction::execute(System*, const Rect*, const NodeState*, const NodeInputEvent*) {
    if (id != 0 && g_curSys) g_curSys->acted = id;
    return true;
}

RecordingAction* actionFor(int id) {
    if (id == 0) return nullptr;
    auto it = g_actions.find(id);
    if (it == g_actions.end()) {
        RecordingAction* a = new RecordingAction();
        a->id = id;
        g_actions[id] = a;
        return a;
    }
    return it->second;
}
int idOfAction(Action* a) {
    if (!a) return 0;
    for (auto& kv : g_actions) if (kv.second == a) return kv.first;
    return -999;
}

struct Datum {
    bool isStr = false;
    bool created = false;
    float f = 0.0f;
    std::string s;
    int count = 0;
    Data* data = nullptr;
};

struct CountFloat : FloatData {
    int* count;
    CountFloat(float v, const char* n, int* c) : FloatData(v, n), count(c) {}
    bool setFloat(System* sys, float v) override { ++*count; return FloatData::setFloat(sys, v); }
};
struct CountString : StringData {
    int* count;
    CountString(const char* v, const char* n, int* c) : StringData(v, n), count(c) {}
    bool setString(System* sys, const char* v) override { ++*count; return StringData::setString(sys, v); }
};

struct EditDrv {
    std::string name;
    BfEditData* d = nullptr;
};

struct Slot {
    int kind = 0;
    int self_id = 0;
    BfButtonNode* button = nullptr;
    BfNavigationButtonNode* nav = nullptr;
    BfSelectButtonNode* sel = nullptr;
    Bf2ButtonNode* bf2 = nullptr;
    BfSliderNode* sld = nullptr;
    BfFixedSliderNode* fsld = nullptr;
    Bf2SliderNode* bf2sld = nullptr;
    Bf2FixedSliderNode* bf2fsld = nullptr;
    BfEditNode* ed = nullptr;
    BfEditNodeInt* edint = nullptr;
    Bf2EditNode* bf2ed = nullptr;
    BfListBoxData* ld = nullptr;
    BfNewListBoxNode* ln = nullptr;
    // Mirrored state for fields the script sets on list/edit/button that the
    // oracle maps onto real C++ fields.
    int editDataSelf = 0;
    std::string editDataName, stringDataName, intStringName, intValueName, sliderDataName;
    // Mirrored BfEditNodeInt block for base/Bf2 edit nodes (Blood tracks it on all edit kinds).
    int miCursor = 0, miFirstVisible = 0, miPendingInput = 0;
    float miBlink = -0.4f;
    bool miFocused = false, miIgnoreClick = false, miSlowBlink = false, miSkipChar = false;
};

class Lab {
public:
    OracleSystem sys;
    Lab() : sys(1024.0f, 768.0f) {}
    std::map<std::string, Datum> datums;
    std::vector<EditDrv> editdatas;
    std::map<BfEditData*, int> activeIds;
    bool mouseDown = false;

    Datum* ensureDatum(const std::string& name, bool isString) {
        auto it = datums.find(name);
        if (it == datums.end()) {
            Datum d;
            d.isStr = isString;
            it = datums.insert(std::make_pair(name, d)).first;
        }
        Datum& d = it->second;
        if (!d.created) {
            d.created = true;
            if (d.isStr) d.data = new CountString(d.s.c_str(), name.c_str(), &d.count);
            else d.data = new CountFloat(d.f, name.c_str(), &d.count);
        }
        return &d;
    }
    Data* floatData(const std::string& name) { return ensureDatum(name, false)->data; }
    Data* stringData(const std::string& name) { return ensureDatum(name, true)->data; }
    Data* anyData(const std::string& name) {
        auto it = datums.find(name);
        if (it != datums.end()) return ensureDatum(name, it->second.isStr)->data;
        return nullptr;
    }
    void setFloatData(const std::string& name, float v) {
        auto it = datums.find(name);
        if (it == datums.end()) {
            Datum d; d.isStr = false; d.f = v; d.count = 1; d.created = false;
            it = datums.insert(std::make_pair(name, d)).first;
            it->second.data = new CountFloat(v, name.c_str(), &it->second.count);
            it->second.created = true;
            return;
        }
        Datum& d = it->second;
        ensureDatum(name, false);
        d.data->setFloat(&sys, v); // increments count once
    }
    void setStringData(const std::string& name, const std::string& v) {
        auto it = datums.find(name);
        if (it == datums.end()) {
            Datum d; d.isStr = true; d.s = v; d.count = 1; d.created = false;
            it = datums.insert(std::make_pair(name, d)).first;
            it->second.data = new CountString(v.c_str(), name.c_str(), &it->second.count);
            it->second.created = true;
            return;
        }
        Datum& d = it->second;
        ensureDatum(name, true);
        d.data->setString(&sys, v.c_str());
    }
    std::string getString(const std::string& name) {
        Data* d = anyData(name);
        if (!d) return "";
        char buf[1024];
        buf[0] = 0;
        d->getString(&sys, buf, sizeof buf);
        return buf;
    }
    float getFloat(const std::string& name) {
        Data* d = anyData(name);
        return d ? d->getFloat(&sys) : 0.0f;
    }
    int getStringLen(const std::string& name) { return static_cast<int>(getString(name).size()); }
    int getChar(const std::string& name, int index) {
        Data* d = anyData(name);
        return d ? d->getCharacter(&sys, index) : 0;
    }
    int getCount(const std::string& name) {
        auto it = datums.find(name);
        return it == datums.end() ? 0 : it->second.count;
    }
    EditDrv* ensureEditData(const std::string& name) {
        for (auto& e : editdatas) if (e.name == name) return &e;
        EditDrv e;
        e.name = name;
        e.d = new BfEditData(name.c_str());
        editdatas.push_back(e);
        return &editdatas.back();
    }
    std::string editDataNameOf(BfEditData* d) {
        if (!d) return "";
        for (auto& e : editdatas) if (e.d == d) return e.name;
        return "";
    }
};

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

Rect emptyRect() { Rect r; r.x = r.y = r.width = r.height = r.z = 0.0f; return r; }

Node* nodeOf(const Slot& s) {
    if (s.button) return s.button;
    if (s.nav) return s.nav;
    if (s.sel) return s.sel;
    if (s.bf2) return s.bf2;
    if (s.sld) return s.sld;
    if (s.fsld) return s.fsld;
    if (s.bf2sld) return s.bf2sld;
    if (s.bf2fsld) return s.bf2fsld;
    if (s.ed) return s.ed;
    if (s.edint) return s.edint;
    if (s.bf2ed) return s.bf2ed;
    if (s.ln) return s.ln;
    return nullptr;
}

int ownerId(Lab& lab, const Slot& a, const Slot& b) {
    Node* o = lab.sys.getPointerOwner();
    if (!o) return 0;
    if (o == nodeOf(a)) return a.self_id;
    if (o == nodeOf(b)) return b.self_id;
    return 3;
}
void setOwner(Lab& lab, const Slot& a, const Slot& b, int id) {
    if (id == 0) lab.sys.setPointerOwner(nullptr);
    else if (id == a.self_id) lab.sys.setPointerOwner(nodeOf(a));
    else if (id == b.self_id) lab.sys.setPointerOwner(nodeOf(b));
    else lab.sys.setPointerOwner(reinterpret_cast<Node*>(0x1000));
}

std::string dumpButton(const Slot& s) {
    if (s.kind == 1) {
        unsigned cur; int idx;
        if (s.nav) {
            cur = static_cast<unsigned>(s.nav->m_currentPicture);
        } else if (s.sel) {
            cur = static_cast<unsigned>(s.sel->m_currentPicture);
        } else {
            cur = static_cast<unsigned>(s.button->m_currentPicture);
        }
        // current picture, inside, status, was_over, index, width, height
        unsigned pic = static_cast<unsigned>(s.nav ? s.nav->m_currentPicture : (s.sel ? s.sel->m_currentPicture : s.button->m_currentPicture));
        bool inside = s.nav ? s.nav->m_inside : (s.sel ? s.sel->m_inside : false);
        int status = s.nav ? s.nav->m_status : 0;
        bool wasOver = s.nav ? s.nav->m_wasOver : false;
        int index = s.nav ? s.nav->m_index : (s.sel ? s.sel->m_index : 0);
        float width = s.nav ? s.nav->m_width : (s.sel ? s.sel->m_width : s.button->m_width);
        float height = s.nav ? s.nav->m_height : (s.sel ? s.sel->m_height : s.button->m_height);
        return itos(pic) + "\t" + b2i(inside) + "\t" + itos(status) + "\t" + b2i(wasOver) + "\t" +
               itos(index) + "\t" + ntos(width) + "\t" + ntos(height);
    }
    return "";
}

std::string dumpBf2(const Slot& s) {
    Bf2ButtonNode* c = s.bf2;
    std::string out;
    out += itos(c->m_currentTexture); out += "\t";
    out += b2i(c->m_pointerHeld); out += "\t";
    out += b2i(c->m_pointerReleased); out += "\t";
    out += ntos(c->m_mouseAreaPosition.x); out += "\t";
    out += ntos(c->m_mouseAreaPosition.y); out += "\t";
    out += ntos(c->m_mouseAreaSize.x); out += "\t";
    out += ntos(c->m_mouseAreaSize.y); out += "\t";
    out += b2i(c->m_mouseOverColorSet); out += "\t";
    out += b2i(c->m_debug); out += "\t";
    out += ntos(c->m_mouseOverColor.r); out += "\t";
    out += ntos(c->m_mouseOverColor.g); out += "\t";
    out += ntos(c->m_mouseOverColor.b); out += "\t";
    out += ntos(c->m_mouseOverColor.a);
    return out;
}

std::string dumpSlider(const Slot& s) {
    float grab, thumb, minv, maxv, span, step, rel;
    NodeState st;
    if (s.sld) { grab = s.sld->m_grabOffset; thumb = s.sld->m_thumbOffset; minv = s.sld->m_minimum; maxv = s.sld->m_maximum; span = s.sld->m_thumbSpan; step = 0.0f; st = s.sld->m_state; rel = s.sld->m_releaseTimer; }
    else if (s.fsld) { grab = s.fsld->m_grabOffset; thumb = s.fsld->m_thumbOffset; minv = s.fsld->m_minimum; maxv = s.fsld->m_maximum; span = s.fsld->m_thumbSpan; step = s.fsld->m_step; st = s.fsld->m_state; rel = s.fsld->m_releaseTimer; }
    else if (s.bf2sld) { grab = s.bf2sld->m_grabOffset; thumb = s.bf2sld->m_thumbOffset; minv = s.bf2sld->m_minimum; maxv = s.bf2sld->m_maximum; span = s.bf2sld->m_thumbSpan; step = 0.0f; st = s.bf2sld->m_state; rel = s.bf2sld->m_releaseTimer; }
    else { grab = s.bf2fsld->m_grabOffset; thumb = s.bf2fsld->m_thumbOffset; minv = s.bf2fsld->m_minimum; maxv = s.bf2fsld->m_maximum; span = s.bf2fsld->m_thumbSpan; step = s.bf2fsld->m_step; st = s.bf2fsld->m_state; rel = s.bf2fsld->m_releaseTimer; }
    Node* child = s.sld ? s.sld->m_child1 : (s.fsld ? s.fsld->m_child1 : (s.bf2sld ? s.bf2sld->m_child1 : s.bf2fsld->m_child1));
    std::string out;
    out += ntos(grab) + "\t" + ntos(thumb) + "\t" + ntos(minv) + "\t" + ntos(maxv) + "\t" + ntos(span) + "\t" + ntos(step) + "\t" +
           ntos(st.target) + "\t" + ntos(st.current) + "\t" + ntos(rel) + "\t" + b2i(child != nullptr);
    return out;
}

std::string dumpEditCtl(const Slot& s) {
    // Base block and integer block; mirrors runner dump_edit.
    EditDrv* edd = nullptr;
    // Values come from the real node fields.
    BfEditNode* b = s.ed ? s.ed : (s.edint ? static_cast<BfEditNode*>(s.edint) : (s.bf2ed ? static_cast<BfEditNode*>(s.bf2ed) : nullptr));
    std::string out;
    auto add = [&](const std::string& v) { out += v; };
    add(itos(b->m_cursor)); add("\t");
    add(itos(b->m_firstVisible)); add("\t");
    add(b2i(b->m_focused)); add("\t");
    add(ntos(b->m_blinkTime)); add("\t");
    add(itos(b->m_pendingInput)); add("\t");
    add(b2i(b->m_ignoreClick)); add("\t");
    add(b2i(b->m_slowBlink)); add("\t");
    add(b2i(b->m_skipCharacter)); add("\t");
    add(b2i(b->m_limitWidth)); add("\t");
    add(b2i(b->m_outline)); add("\t");
    add(ntos(b->m_color.r)); add("\t");
    add(ntos(b->m_color.g)); add("\t");
    add(ntos(b->m_color.b)); add("\t");
    add(ntos(b->m_color.a)); add("\t");
    if (s.edint) {
        BfEditNodeInt* i = s.edint;
        add(itos(i->m_integerCursor)); add("\t");
        add(itos(i->m_integerFirstVisible)); add("\t");
        add(b2i(i->m_integerFocused)); add("\t");
        add(ntos(i->m_integerBlinkTime)); add("\t");
        add(itos(i->m_integerPendingInput)); add("\t");
        add(b2i(i->m_integerIgnoreClick)); add("\t");
        add(b2i(i->m_integerSlowBlink)); add("\t");
        add(b2i(i->m_integerSkipCharacter)); add("\t");
        add(b2i(i->m_integerRefresh)); add("\t");
        add(ntos(i->m_integerCachedValue)); add("\t");
        add(itos(i->m_integerMinimum)); add("\t");
        add(itos(i->m_integerMaximum));
    } else {
        add(itos(s.miCursor)); add("\t");
        add(itos(s.miFirstVisible)); add("\t");
        add(b2i(s.miFocused)); add("\t");
        add(ntos(s.miBlink)); add("\t");
        add(itos(s.miPendingInput)); add("\t");
        add(b2i(s.miIgnoreClick)); add("\t");
        add(b2i(s.miSlowBlink)); add("\t");
        add(b2i(s.miSkipChar)); add("\t");
        add("1\t0\t-1\t-1");
    }
    (void)edd;
    return out;
}

OracleSystem* sys_global = nullptr;
std::string dumpListData(const Slot& s) {
    BfListBoxData* d = s.ld;
    int active = d->m_activeColumn ? d->m_activeColumn->index : -1;
    int field028 = d->m_field028;
    std::string out;
    out += itos(d->m_row) + "\t" + itos(d->m_column) + "\t" + itos(d->m_columnCount) + "\t" + itos(active) + "\t" +
           itos(field028) + "\t" + b2i(d->m_field021) + "\t" + b2i(d->m_field022) + "\t" + b2i(d->m_field023) + "\t" +
           b2i(d->m_outline) + "\t" + ntos(d->m_field024) + "\tRC:" +
           itos(d->getRowCount()) + "," + itos(d->getElementCount(sys_global)) ;
    for (ListBoxColumn* col : d->m_columns) {
        out += "\tC:" + itos(col->width) + "," + b2i(col->enabled) + "," + b2i(col->field019) + "," +
               b2i(col->field01a) + "," + itos(col->field01c) + "," + itos(col->field020) + "," +
               itos(static_cast<long long>(col->cells.size()));
        for (ListBoxCell* c : col->cells) {
            if (!c) { out += "\tX:<null>"; continue; }
            out += "\tX:" + c->narrow + "|" + narrowW(c->wide) + "|" + b2i(c->isWide) + "|" +
                   ntos(c->color.r) + "," + ntos(c->color.g) + "," + ntos(c->color.b) + "," + ntos(c->color.a) + "|" +
                   itos(static_cast<long long>(c->texture)) + "|" +
                   ntos(c->imageWidth) + "," + ntos(c->imageHeight) + "," + ntos(c->imageX) + "," + ntos(c->imageY) + "|" +
                   b2i(c->isImage) + "|" + itos(c->field064) + "|" + itos(c->field068) + "|" + b2i(c->field06c) + "|" +
                   (c->field06c ? ntos(c->highlight.r) + "," + ntos(c->highlight.g) + "," + ntos(c->highlight.b) + "," + ntos(c->highlight.a) : std::string("0,0,0,0")) + "|" +
                   (c->field06c ? ntos(c->highlightField080) + "," + ntos(c->highlightField084) + "," + ntos(c->highlightField088) : std::string("0,0,0")) + "|" +
                   itos(c->resourceIndex) + "|" + itos(c->field090);
        }
    }
    for (int gi = 0; gi < d->m_columnCount; ++gi) {
        out += "\tS:" + d->getSelectedString(gi);
        for (int gr = 0; gr < 3; ++gr) {
            float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
            d->getCellColor(static_cast<unsigned>(gi), static_cast<unsigned>(gr), &r, &g, &b, &a);
            out += "\tG:" + ntos(r) + "," + ntos(g) + "," + ntos(b) + "," + ntos(a) + "|" +
                   b2i(d->isImageCell(static_cast<unsigned>(gi), static_cast<unsigned>(gr))) + "|" +
                   ntos(d->getCellImageX(static_cast<unsigned>(gi), static_cast<unsigned>(gr))) + "|" +
                   itos(d->getCellField064(static_cast<unsigned>(gi), static_cast<unsigned>(gr))) + "|" +
                   itos(d->getCellField068(static_cast<unsigned>(gi), static_cast<unsigned>(gr))) + "|" +
                   narrowW(d->getWideCell(gi, gr)) + "|" +
                   itos(d->getCharacterElement(sys_global, gr, 0)) + "," +
                   itos(d->getCharacterElement(sys_global, gr, 1)) + "," +
                   itos(d->getCharacterElement(sys_global, gr, 2));
        }
    }
    return out;
}

std::string dumpListNode(const Slot& s) {
    BfNewListBoxNode* n = s.ln;
    int selectAction = idOfAction(n->m_selectAction);
    if (selectAction == -999) selectAction = 0;
    int focusAction = idOfAction(n->m_focusAction); if (focusAction == -999) focusAction = 0;
    int f4c = idOfAction(n->m_field04c); if (f4c == -999) f4c = 0;
    int f54 = idOfAction(n->m_field054); if (f54 == -999) f54 = 0;
    std::string out;
    out += itos(n->m_firstRow) + "\t" + itos(n->m_rowCount) + "\t" + itos(n->m_visibleRows) + "\t" +
           ntos(n->m_rowHeight) + "\t" + ntos(n->m_spacing) + "\t" + ntos(n->m_borderWidth) + "\t" +
           ntos(n->m_scrollWidth) + "\t" + ntos(n->m_field028) + "\t" + ntos(n->m_field02c) + "\t" +
           ntos(n->m_field030) + "\t" + itos(selectAction) + "\t" + itos(f4c) + "\t" + itos(focusAction) + "\t" +
           itos(f54) + "\t" + ntos(n->m_field058) + "\t" + ntos(n->m_field05c) + "\t" + ntos(n->m_field060) + "\t" +
           itos(n->m_field064) + "\t" + itos(n->m_sound068) + "\t" + itos(n->m_sound06c) + "\t" + itos(n->m_sound070) + "\t" +
           b2i(n->m_field074) + "\t" + ntos(n->m_field078) + "\t" + b2i(n->m_field07c) + "\t" + itos(n->m_field080) + "\t" +
           itos(static_cast<long long>(n->m_pendingEvents.size())) + "\t" + ntos(n->m_width) + "\t" +
           b2i(n->m_selectable) + "\t" + b2i(n->m_border) + "\t" + itos(n->m_top) + "\t" + itos(n->m_bottom) + "\t" +
           itos(n->m_left) + "\t" + itos(n->m_right) + "\t" + ntos(n->m_scrollOffset) + "\t" + ntos(n->m_field0fc) + "\t" +
           ntos(n->m_field100) + "\t" + ntos(n->m_field104) + "\t" + b2i(n->m_field108) + "\t" + b2i(n->m_field109) + "\t" +
           itos(n->m_field10c[0]) + "\t" + itos(n->m_field10c[1]) + "\t" + b2i(n->m_field128);
    return out;
}

std::string dumpSlot(Lab& lab, const Slot& slot, const Slot& other) {
    if (slot.kind == 1) return dumpButton(slot);
    if (slot.kind == 2) return dumpBf2(slot);
    if (slot.kind == 3) return dumpSlider(slot);
    if (slot.kind == 4) {
        std::string sname, vname, isname, sval, ival, vval;
        int scount = 0, vset = 0, hasEd = 0, activeId = 0, locked = 0;
        std::string edname;
        BfEditData* d = nullptr;
        if (slot.edint) { d = slot.edint->m_integerEditData; sname = slot.stringDataName; isname = slot.intStringName; vname = slot.intValueName; }
        else if (slot.bf2ed) { d = slot.bf2ed->m_editData; sname = slot.stringDataName; isname = slot.intStringName; vname = ""; }
        else if (slot.ed) { d = slot.ed->m_editData; sname = slot.stringDataName; isname = ""; vname = ""; }
        if (!slot.editDataName.empty()) {
            EditDrv* e = lab.ensureEditData(slot.editDataName);
            if (e) {
                hasEd = 1;
                edname = e->name;
                auto it = lab.activeIds.find(e->d);
                activeId = it == lab.activeIds.end() ? 0 : it->second;
                locked = e->d->m_focusLocked ? 1 : 0;
            }
        }
        if (!slot.stringDataName.empty()) { sval = lab.getString(slot.stringDataName); scount = lab.getCount(slot.stringDataName); }
        if (!slot.intStringName.empty()) { ival = lab.getString(slot.intStringName); }
        if (!slot.intValueName.empty()) { vval = lab.getString(slot.intValueName); vset = lab.getCount(slot.intValueName); }
        std::string nodeStr;
        if (slot.edint) {
            nodeStr = dumpEditCtl(slot);
        } else {
            nodeStr = dumpEditCtl(slot);
        }
        return sval + "\t" + ival + "\t" + vval + "\t" + itos(scount) + "\t" + itos(vset) + "\t" +
               itos(hasEd) + "\t" + edname + "\t" + itos(activeId) + "\t" + itos(locked) + "\t" + nodeStr;
    }
    if (slot.kind == 5) return dumpListData(slot);
    if (slot.kind == 6) {
        std::string out = dumpListNode(slot);
        if (other.kind == 5) out += "\t" + dumpListData(other);
        return out;
    }
    return "";
}

// Parses a script line and applies it to the slot; returns (result bool, changed rect/state flags).
struct RunCtx {
    Lab* lab;
    Slot* a;
    Slot* b;
    Rect* rect;
    NodeState* st;
};

void resetEditPointers(Slot& s, Lab& lab) {
    BfEditNode* base = s.ed ? s.ed : (s.edint ? static_cast<BfEditNode*>(s.edint) : (s.bf2ed ? static_cast<BfEditNode*>(s.bf2ed) : nullptr));
    if (!base) return;
    if (!s.stringDataName.empty()) base->m_string = lab.anyData(s.stringDataName);
    if (s.edint) {
        if (!s.intStringName.empty()) s.edint->m_integerString = lab.anyData(s.intStringName);
        if (!s.intValueName.empty()) s.edint->m_integerValue = lab.anyData(s.intValueName);
    }
}

bool ownerMatches(Lab& lab, Slot& self, Slot& other) {
    return lab.sys.getPointerOwner() == nodeOf(self);
}

void syncSliderData(Slot& s, Lab& lab) {
    Data* d = s.sliderDataName.empty() ? nullptr : lab.floatData(s.sliderDataName);
    if (s.sld) s.sld->m_data = d;
    else if (s.fsld) s.fsld->m_data = d;
    else if (s.bf2sld) s.bf2sld->m_data = d;
    else if (s.bf2fsld) s.bf2fsld->m_data = d;
}

bool runOp(Lab& lab, Slot& slot, Slot& other, Rect& rect, NodeState& st, std::vector<std::string>& toks, const std::string& op) {
    auto arg = [&](size_t i) -> std::string { return i < toks.size() ? toks[i] : std::string(); };
    auto has = [&](size_t n) { return toks.size() >= n; };
    if (op == "new" && has(3)) {
        std::string kind = asciiLower(toks[2]);
        slot.kind = 0;
        slot.button = nullptr; slot.nav = nullptr; slot.sel = nullptr; slot.bf2 = nullptr;
        slot.sld = nullptr; slot.fsld = nullptr; slot.bf2sld = nullptr; slot.bf2fsld = nullptr;
        slot.ed = nullptr; slot.edint = nullptr; slot.bf2ed = nullptr;
        slot.ld = nullptr; slot.ln = nullptr;
        slot.stringDataName.clear(); slot.intStringName.clear(); slot.intValueName.clear(); slot.editDataName.clear();
        slot.miCursor = 0; slot.miFirstVisible = 0; slot.miPendingInput = 0; slot.miBlink = -0.4f;
        slot.miFocused = false; slot.miIgnoreClick = false; slot.miSlowBlink = false; slot.miSkipChar = false;
        if (kind == "button") { slot.kind = 1; slot.button = new BfButtonNode(); slot.self_id = slot.self_id; return true; }
        if (kind == "navbutton") { slot.kind = 1; slot.nav = new BfNavigationButtonNode(); return true; }
        if (kind == "selectbutton") { slot.kind = 1; slot.sel = new BfSelectButtonNode(); return true; }
        if (kind == "bf2button") {
            std::string name = has(4) ? toks[3] : "";
            slot.kind = 2; slot.bf2 = new Bf2ButtonNode(name.c_str(), 20, 20, 20, 20); return true;
        }
        if (kind == "slider") { slot.kind = 3; slot.sld = new BfSliderNode(); return true; }
        if (kind == "fixedslider") { slot.kind = 3; slot.fsld = new BfFixedSliderNode(); return true; }
        if (kind == "bf2slider") { slot.kind = 3; slot.bf2sld = new Bf2SliderNode(); return true; }
        if (kind == "bf2fixedslider") { slot.kind = 3; slot.bf2fsld = new Bf2FixedSliderNode(); return true; }
        if (kind == "edit") { slot.kind = 4; slot.ed = new BfEditNode(); return true; }
        if (kind == "editint") { slot.kind = 4; slot.edint = new BfEditNodeInt(); return true; }
        if (kind == "bf2edit") { slot.kind = 4; slot.bf2ed = new Bf2EditNode(nullptr); return true; }
        if (kind == "listdata") { slot.kind = 5; slot.ld = new BfListBoxData("LD"); slot.ld->m_column = 0; return true; }
        if (kind == "listnode") { slot.kind = 6; slot.ln = new BfNewListBoxNode(); return true; }
        return true;
    }
    if (slot.kind == 1) {
        // Button (base / nav / select).
        if (op == "bounds" && has(6)) { rect = Rect{parseF32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), 0.0f}; return true; }
        if (op == "ext" && has(4)) { st = NodeState(parseF32(toks[2]), parseF32(toks[3]), has(5) && parseBool(toks[4])); return true; }
        if (op == "tex" && has(5)) {
            if (slot.nav) { slot.nav->m_picture = (TextureHandle)parseI32(toks[2]); slot.nav->m_overPicture = parseI32(toks[3]); slot.nav->m_clickedPicture = parseI32(toks[4]); }
            else if (slot.sel) { slot.sel->m_picture = parseI32(toks[2]); slot.sel->m_overPicture = parseI32(toks[3]); slot.sel->m_clickedPicture = parseI32(toks[4]); }
            else { slot.button->m_picture = parseI32(toks[2]); slot.button->m_overPicture = parseI32(toks[3]); }
            return true;
        }
        if (op == "action" && has(3)) {
            Action* a = actionFor(parseI32(toks[2]));
            if (slot.nav) slot.nav->m_action = a; else if (slot.sel) slot.sel->m_action = a; else slot.button->m_action = a;
            return true;
        }
        if (op == "size" && has(4)) {
            float w = parseF32(toks[2]), h = parseF32(toks[3]);
            if (slot.nav) { slot.nav->m_width = w; slot.nav->m_height = h; }
            else if (slot.sel) { slot.sel->m_width = w; slot.sel->m_height = h; }
            else { slot.button->m_width = w; slot.button->m_height = h; }
            return true;
        }
        if (op == "index" && has(3)) {
            int v = parseI32(toks[2]);
            if (slot.nav) slot.nav->m_index = v; else if (slot.sel) slot.sel->m_index = v;
            return true;
        }
        if (op == "overbutton" && has(3)) { if (slot.nav) slot.nav->m_overButton = parseBool(toks[2]); return true; }
        if (op == "datanames" && has(5)) {
            if (slot.nav) {
                slot.nav->m_overIndex = lab.anyData(toks[2]);
                slot.nav->m_clickedIndex = lab.anyData(toks[3]);
                slot.nav->m_overActive = lab.anyData(toks[4]);
            } else if (slot.sel) {
                slot.sel->m_clickedIndex = lab.anyData(toks[3]);
            }
            return true;
        }
        if (op == "field44" && has(3)) { if (slot.sel) slot.sel->m_field44 = parseBool(toks[2]); return true; }
        if (op == "update" && has(3)) {
            if (slot.nav) return slot.nav->updateSelf(&lab.sys, &st, &rect, 0.0f);
            if (slot.sel) return slot.sel->updateSelf(&lab.sys, &st, &rect, 0.0f);
            return slot.button->updateSelf(&lab.sys, &st, &rect, 0.0f);
        }
        if (op == "e1" && has(5)) {
            int first = parseI32(toks[2]);
            if (slot.nav) return slot.nav->onEvent1(&lab.sys, &rect, &st, first, 0, 0);
            if (slot.sel) return slot.sel->onEvent1(&lab.sys, &rect, &st, first, 0, 0);
            return slot.button->onEvent1(&lab.sys, &rect, &st, first, 0, 0);
        }
        if (op == "paint") {
            if (slot.nav) slot.nav->paintSelf(&lab.sys, &st, &rect, &rect, nullptr);
            else if (slot.sel) slot.sel->paintSelf(&lab.sys, &st, &rect, &rect, nullptr);
            else slot.button->paintSelf(&lab.sys, &st, &rect, &rect, nullptr);
            return true;
        }
        return true;
    }
    if (slot.kind == 2) {
        Bf2ButtonNode* c = slot.bf2;
        if (op == "bounds" && has(6)) { rect = Rect{parseF32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), 0.0f}; return true; }
        if (op == "ext" && has(4)) { st = NodeState(parseF32(toks[2]), parseF32(toks[3]), has(5) && parseBool(toks[4])); return true; }
        if (op == "tex" && has(4)) return c->setTextureForHud(parseI32(toks[2]), (TextureHandle)parseI32(toks[3]));
        if (op == "action" && has(4)) { int i = parseI32(toks[2]); if (i >= 0 && i < 4) c->m_actions[i] = actionFor(parseI32(toks[3])); return true; }
        if (op == "altaction" && has(4)) { int i = parseI32(toks[2]); if (i >= 0 && i < 4) c->m_altActions[i] = actionFor(parseI32(toks[3])); return true; }
        if (op == "mouse" && has(6)) {
            c->m_mouseAreaPosition.x = parseF32(toks[2]); c->m_mouseAreaPosition.y = parseF32(toks[3]);
            c->m_mouseAreaSize.x = parseF32(toks[4]); c->m_mouseAreaSize.y = parseF32(toks[5]);
            return true;
        }
        if (op == "debug" && has(3)) { c->m_debug = parseBool(toks[2]); return true; }
        if (op == "overcolor" && has(6)) {
            Color col = {parseF32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5])};
            return c->setMouseOverColorForHud(col);
        }
        if (op == "update") return c->updateSelf(&lab.sys, &st, &rect, 0.0f);
        if (op == "e1" && has(5)) return c->onEvent1(&lab.sys, &rect, &st, parseI32(toks[2]), parseI32(toks[3]), parseI32(toks[4]));
        if (op == "e2" && has(3)) return c->onEvent2(&lab.sys, &rect, &st, parseI32(toks[2]), 0);
        if (op == "e3" && has(3)) return c->onEvent3(&lab.sys, &rect, &st, parseI32(toks[2]), 0);
        if (op == "paint") { c->paintSelf(&lab.sys, &st, &rect, &rect, nullptr); return true; }
        return true;
    }
    if (slot.kind == 3) {
        if (op == "bounds" && has(6)) { rect = Rect{parseF32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), 0.0f}; return true; }
        if (op == "ext" && has(4)) { st = NodeState(parseF32(toks[2]), parseF32(toks[3]), has(5) && parseBool(toks[4])); return true; }
        if (op == "data" && has(3)) { slot.sliderDataName = toks[2]; syncSliderData(slot, lab); return true; }
        if (op == "nums" && has(6)) {
            float mn = parseF32(toks[2]), mx = parseF32(toks[3]), sp = parseF32(toks[4]), stp = parseF32(toks[5]);
            if (slot.sld) { slot.sld->m_minimum = mn; slot.sld->m_maximum = mx; slot.sld->m_thumbSpan = sp; }
            else if (slot.fsld) { slot.fsld->m_minimum = mn; slot.fsld->m_maximum = mx; slot.fsld->m_thumbSpan = sp; slot.fsld->m_step = stp; }
            else if (slot.bf2sld) { slot.bf2sld->m_minimum = mn; slot.bf2sld->m_maximum = mx; slot.bf2sld->m_thumbSpan = sp; }
            else { slot.bf2fsld->m_minimum = mn; slot.bf2fsld->m_maximum = mx; slot.bf2fsld->m_thumbSpan = sp; slot.bf2fsld->m_step = stp; }
            return true;
        }
        if (op == "child" && has(3)) {
            Node* ch = parseBool(toks[2]) ? static_cast<Node*>(new Bf2PictureNode(nullptr)) : nullptr;
            if (slot.sld) slot.sld->m_child1 = ch; else if (slot.fsld) slot.fsld->m_child1 = ch;
            else if (slot.bf2sld) slot.bf2sld->m_child1 = ch; else slot.bf2fsld->m_child1 = ch;
            return true;
        }
        if (op == "update" && has(3)) {
            float delta = parseF32(toks[2]);
            if (slot.sld) return slot.sld->updateSelf(&lab.sys, &st, &rect, delta);
            if (slot.fsld) return slot.fsld->updateSelf(&lab.sys, &st, &rect, delta);
            if (slot.bf2sld) return slot.bf2sld->updateSelf(&lab.sys, &st, &rect, delta);
            return slot.bf2fsld->updateSelf(&lab.sys, &st, &rect, delta);
        }
        if (op == "tick" && has(3)) {
            float delta = parseF32(toks[2]);
            if (slot.sld) return slot.sld->update(&lab.sys, &st, &rect, delta);
            if (slot.fsld) return slot.fsld->update(&lab.sys, &st, &rect, delta);
            if (slot.bf2sld) return slot.bf2sld->update(&lab.sys, &st, &rect, delta);
            return slot.bf2fsld->update(&lab.sys, &st, &rect, delta);
        }
        if (op == "e1" && has(5)) {
            int first = parseI32(toks[2]), second = parseI32(toks[4]);
            if (slot.sld) return slot.sld->onEvent1(&lab.sys, &rect, &st, first, 0, second);
            if (slot.fsld) return slot.fsld->onEvent1(&lab.sys, &rect, &st, first, 0, second);
            if (slot.bf2sld) return slot.bf2sld->onEvent1(&lab.sys, &rect, &st, first, 0, second);
            return slot.bf2fsld->onEvent1(&lab.sys, &rect, &st, first, 0, second);
        }
        if (op == "e2") {
            int first = parseI32(toks[2]);
            if (slot.sld) return slot.sld->onEvent2(&lab.sys, &rect, &st, first, 0);
            if (slot.fsld) return slot.fsld->onEvent2(&lab.sys, &rect, &st, first, 0);
            if (slot.bf2sld) return slot.bf2sld->onEvent2(&lab.sys, &rect, &st, first, 0);
            return slot.bf2fsld->onEvent2(&lab.sys, &rect, &st, first, 0);
        }
        if (op == "e3") {
            int first = parseI32(toks[2]);
            if (slot.sld) return slot.sld->onEvent3(&lab.sys, &rect, &st, first, 0);
            if (slot.fsld) return slot.fsld->onEvent3(&lab.sys, &rect, &st, first, 0);
            if (slot.bf2sld) return slot.bf2sld->onEvent3(&lab.sys, &rect, &st, first, 0);
            return slot.bf2fsld->onEvent3(&lab.sys, &rect, &st, first, 0);
        }
        return true;
    }
    if (slot.kind == 4) {
        BfEditNode* base = slot.ed ? slot.ed : (slot.edint ? static_cast<BfEditNode*>(slot.edint) : static_cast<BfEditNode*>(slot.bf2ed));
        if (op == "bounds" && has(6)) { rect = Rect{parseF32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), 0.0f}; return true; }
        if (op == "ext" && has(4)) { st = NodeState(parseF32(toks[2]), parseF32(toks[3]), has(5) && parseBool(toks[4])); return true; }
        if (op == "editdata" && has(3)) {
            EditDrv* e = lab.ensureEditData(toks[2]);
            slot.editDataName = toks[2]; slot.editDataSelf = slot.self_id;
            if (slot.edint) slot.edint->m_integerEditData = e->d;
            if (slot.ed) slot.ed->m_editData = e->d;
            if (slot.bf2ed) slot.bf2ed->m_editData = e->d;
            e->d->m_activeNode = base;
            e->d->registerNode(base);
            lab.activeIds[e->d] = slot.self_id;
            return true;
        }
        if (op == "strdata" && has(3)) {
            slot.stringDataName = toks[2]; slot.intStringName = toks[2];
            resetEditPointers(slot, lab);
            return true;
        }
        if (op == "valdata" && has(3)) {
            slot.intValueName = toks[2];
            resetEditPointers(slot, lab);
            return true;
        }
        if (op == "max" && has(3)) { base->m_maxCharacters = parseI32(toks[2]); return true; }
        if (op == "intmax" && has(3)) { if (slot.edint) slot.edint->m_integerMaxCharacters = parseI32(toks[2]); return true; }
        if (op == "minmax" && has(4)) { if (slot.edint) { slot.edint->m_integerMinimum = parseI32(toks[2]); slot.edint->m_integerMaximum = parseI32(toks[3]); } return true; }
        if (op == "action" && has(3)) {
            Action* a = actionFor(parseI32(toks[2]));
            base->m_selectAction = a;
            if (slot.edint) slot.edint->m_integerAction = a;
            return true;
        }
        if (op == "flags" && has(6)) {
            base->m_ignoreClick = parseBool(toks[2]);
            base->m_slowBlink = parseBool(toks[3]);
            base->m_limitWidth = parseBool(toks[4]);
            base->m_outline = parseBool(toks[5]);
            if (slot.edint) { slot.edint->m_integerIgnoreClick = parseBool(toks[2]); slot.edint->m_integerSlowBlink = parseBool(toks[3]); }
            slot.miIgnoreClick = parseBool(toks[2]); slot.miSlowBlink = parseBool(toks[3]);
            return true;
        }
        if (op == "color" && has(6)) {
            base->m_color.r = parseF32(toks[2]); base->m_color.g = parseF32(toks[3]);
            base->m_color.b = parseF32(toks[4]); base->m_color.a = parseF32(toks[5]);
            return true;
        }
        if (op == "focused" && has(3)) {
            bool f = parseBool(toks[2]);
            base->m_focused = f;
            if (slot.edint) slot.edint->m_integerFocused = f;
            slot.miFocused = f;
            return true;
        }
        if (op == "cursor" && has(3)) { base->m_cursor = parseI32(toks[2]); return true; }
        if (op == "update" && has(3)) {
            float delta = parseF32(toks[2]);
            if (slot.edint) return slot.edint->updateSelf(&lab.sys, &st, &rect, delta);
            if (slot.bf2ed) return slot.bf2ed->updateSelf(&lab.sys, &st, &rect, delta);
            return slot.ed->updateSelf(&lab.sys, &st, &rect, delta);
        }
        if (op == "e1" && has(5)) {
            int key = parseI32(toks[2]);
            if (slot.edint) return slot.edint->onEvent1(&lab.sys, &rect, &st, key, 1, 1);
            if (slot.bf2ed) return slot.bf2ed->onEvent1(&lab.sys, &rect, &st, key, 1, 1);
            return slot.ed->onEvent1(&lab.sys, &rect, &st, key, 1, 1);
        }
        if (op == "e4" && has(5)) {
            int ch = parseI32(toks[2]);
            if (slot.edint) return slot.edint->onEvent4(&lab.sys, &rect, &st, ch, 1, 1);
            if (slot.bf2ed) return slot.bf2ed->onEvent4(&lab.sys, &rect, &st, ch, 1, 1);
            return slot.ed->onEvent4(&lab.sys, &rect, &st, ch, 1, 1);
        }
        BfEditData* edd = nullptr;
        if (slot.edint) edd = slot.edint->m_integerEditData;
        else if (slot.bf2ed) edd = slot.bf2ed->m_editData;
        else if (slot.ed) edd = slot.ed->m_editData;
        if (op == "clear") { if (edd) edd->clear(&lab.sys); return true; }
        if (op == "dsetfocus" && has(3)) { if (edd) edd->setFocus(parseBool(toks[2])); return true; }
        if (op == "dqueuekey" && has(3)) { if (edd) edd->queueKey(parseI32(toks[2])); return true; }
        if (op == "dqueuechar" && has(3)) { if (edd) edd->queueCharacter(parseI32(toks[2])); return true; }
        if (op == "dsetcursor" && has(3)) {
            if (edd && edd->m_activeNode) edd->m_activeNode->m_cursor = parseI32(toks[2]);
            return true;
        }
        return true;
    }
    if (slot.kind == 5) {
        BfListBoxData* d = slot.ld;
        if (op == "create" && has(3)) { d->m_createAction = actionFor(parseI32(toks[2])); return true; }
        if (op == "addcol" && has(5)) return d->addColumn(parseI32(toks[2]), parseBool(toks[3]), parseBool(toks[4]));
        if (op == "addhidden") return d->addHiddenColumn();
        if (op == "addicon" && has(5)) return d->addIconColumn(parseI32(toks[2]), parseI32(toks[3]), parseBool(toks[4]));
        if (op == "append" && has(9)) return d->appendCell(parseI32(toks[2]), toks[3], parseF32(toks[4]), parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseI32(toks[8]));
        if (op == "appendpos" && has(11)) return d->appendPositionedCell(parseI32(toks[2]), toks[3], parseF32(toks[4]), parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseF32(toks[8]), parseF32(toks[9]), parseI32(toks[10]));
        if (op == "appendimg" && has(12)) return d->appendImageCell(parseI32(toks[2]), (TextureHandle)parseI32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseF32(toks[8]), parseF32(toks[9]), parseF32(toks[10]), parseF32(toks[11]));
        if (op == "setcell" && has(11)) return d->setWideCell(parseI32(toks[2]), parseI32(toks[3]), widen(toks[4]), parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseF32(toks[8]), parseI32(toks[9]), parseI32(toks[10]));
        if (op == "setposcell" && has(13)) return d->setPositionedCell(parseI32(toks[2]), parseI32(toks[3]), toks[4], parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseF32(toks[8]), parseF32(toks[9]), parseF32(toks[10]), parseI32(toks[11]), parseI32(toks[12]));
        if (op == "setimgcell" && has(14)) return d->setImageCell(parseI32(toks[2]), parseI32(toks[3]), (TextureHandle)parseI32(toks[4]), parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseF32(toks[8]), parseF32(toks[9]), parseF32(toks[10]), parseF32(toks[11]), parseF32(toks[12]), parseI32(toks[13]));
        if (op == "clearrows") return d->clearRows();
        if (op == "highlight" && has(10)) return d->setRowHighlight(parseI32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), parseF32(toks[8]), parseF32(toks[9]));
        if (op == "clearcell" && has(4)) return d->clearCell(parseI32(toks[2]), parseI32(toks[3]));
        if (op == "clearrow" && has(3)) return d->clearRow(parseI32(toks[2]));
        if (op == "copyrow" && has(4)) return d->copyRow(parseI32(toks[2]), parseI32(toks[3]));
        if (op == "moverow" && has(4)) return d->moveRow(parseI32(toks[2]), parseI32(toks[3]));
        if (op == "insertcell" && has(8)) return d->insertCell(parseI32(toks[2]), parseI32(toks[3]), toks[4], parseF32(toks[5]), parseF32(toks[6]), parseF32(toks[7]), 1.0f);
        if (op == "column" && has(3)) { d->selectActiveColumnForNode(static_cast<unsigned int>(parseI32(toks[2]))); return true; }
        if (op == "selectrow" && has(4)) {
            d->selectRow(parseI32(toks[2]), parseBool(toks[3]));
            return true;
        }
        if (op == "row" && has(3)) { d->m_row = parseI32(toks[2]); return true; }
        if (op == "cfg" && has(5)) {
            std::string what = asciiLower(toks[2]);
            if (what == "outline") d->m_outline = parseBool(toks[3]);
            else if (what == "visible") d->m_visibleRows = parseI32(toks[3]);
            else if (what == "flags") { d->m_field021 = parseBool(toks[3]); d->m_field022 = parseBool(toks[4]); }
            return true;
        }
        if (op == "bind" && has(3)) {
            (void)toks;
            return true;
        }
        return true;
    }
    if (slot.kind == 6) {
        BfNewListBoxNode* n = slot.ln;
        if (op == "bounds" && has(6)) { rect = Rect{parseF32(toks[2]), parseF32(toks[3]), parseF32(toks[4]), parseF32(toks[5]), 0.0f}; return true; }
        if (op == "ext" && has(4)) { st = NodeState(parseF32(toks[2]), parseF32(toks[3]), has(5) && parseBool(toks[4])); return true; }
        if (op == "bind") {
            if (other.kind == 5) {
                n->m_data = other.ld;
                other.ld->m_node = n;
                return true;
            }
            return true;
        }
        if (op == "cfg" && has(4)) {
            std::string what = asciiLower(toks[2]);
            if (what == "selectable") { n->m_selectable = parseBool(toks[3]); return true; }
            if (what == "border") { n->m_border = parseBool(toks[3]); return true; }
            if (what == "setfont") {
                int index = parseI32(toks[3]);
                if (index < 5 && index >= 0) n->m_fonts[index] = (FontHandle)(toks.size() > 4 ? toks[4].size() + 1 : 1);
                return index != 0;
            }
            if (what == "rowheight") { n->m_rowHeight = parseF32(toks[3]); return true; }
            if (what == "spacing") { n->m_spacing = parseF32(toks[3]); return true; }
            if (what == "bordersize") { int v = parseI32(toks[3]); n->m_top = n->m_bottom = n->m_left = n->m_right = v; return true; }
            if (what == "borderpart" && has(5)) {
                int v = parseI32(toks[3]); std::string part = toks[4];
                if (part == "top") n->m_top = v; else if (part == "bottom") n->m_bottom = v;
                else if (part == "left") n->m_left = v; else if (part == "right") n->m_right = v;
                return true;
            }
            if (what == "scrollwidth") { n->m_scrollWidth = parseF32(toks[3]); return true; }
            if (what == "scrolloffset") { n->m_scrollOffset = parseF32(toks[3]); return true; }
            if (what == "field109") { n->m_field109 = parseBool(toks[3]); return true; }
            if (what == "width") { n->m_width = parseF32(toks[3]); return true; }
            if (what == "visible") { n->m_visibleRows = parseI32(toks[3]); return true; }
            if (what == "rowcount") { n->m_rowCount = parseI32(toks[3]); return true; }
            return true;
        }
        if (op == "action" && has(4)) {
            std::string which = toks[2]; int id = parseI32(toks[3]);
            Action* a = actionFor(id);
            if (which == "select") n->m_selectAction = a;
            else if (which == "field4c") n->m_field04c = a;
            else if (which == "focus") n->m_focusAction = a;
            else if (which == "field54") n->m_field054 = a;
            return true;
        }
        if (op == "sound" && has(4)) {
            std::string which = toks[2]; int id = parseI32(toks[3]);
            if (which == "68") n->m_sound068 = id;
            else if (which == "6c") n->m_sound06c = id;
            else if (which == "70") n->m_sound070 = id;
            return true;
        }
        if (op == "enqueue" && has(3)) { n->m_pendingEvents.push_back(parseI32(toks[2])); return true; }
        if (op == "firstrow" && has(3)) { n->m_firstRow = parseI32(toks[2]); return true; }
        if (op == "field028" && has(3)) { n->m_field028 = parseF32(toks[2]); return true; }
        if (op == "field030" && has(3)) { n->m_field030 = parseF32(toks[2]); return true; }
        if (op == "field02c" && has(3)) { n->m_field02c = parseF32(toks[2]); return true; }
        if (op == "field074" && has(3)) { n->m_field074 = parseBool(toks[2]); return true; }
        if (op == "field07c" && has(3)) { n->m_field07c = parseBool(toks[2]); return true; }
        if (op == "field080" && has(3)) { n->m_field080 = parseI32(toks[2]); return true; }
        if (op == "update" && has(3)) {
            float delta = parseF32(toks[2]);
            return n->updateSelf(&lab.sys, &st, &rect, delta);
        }
        if (op == "ensure") return n->ensureSelectionVisible(&lab.sys, &rect, &st);
        if (op == "e1" && has(3)) return n->onEvent1(&lab.sys, &rect, &st, parseI32(toks[2]), 0, 0);
        if (op == "e2" && has(3)) return n->onEvent2(&lab.sys, &rect, &st, parseI32(toks[2]), 0);
        if (op == "e3" && has(3)) return n->onEvent3(&lab.sys, &rect, &st, parseI32(toks[2]), 0);
        return true;
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: oracle <script> <out.tsv>\n");
        return 2;
    }
    std::ifstream in(argv[1]);
    std::ofstream out(argv[2]);
    if (!in || !out) return 2;
    Lab lab;
    sys_global = &lab.sys;
    g_curSys = &lab.sys;
    Slot a, b;
    a.self_id = 1;
    b.self_id = 2;
    int ownerScriptId = 0;
    Rect rect = emptyRect();
    NodeState st(1.0f, 1.0f, false);
    std::string line;
    long long opIndex = 0;
    while (std::getline(in, line)) {
        std::vector<std::string> toks = tokenize(line);
        if (toks.size() < 2) continue;
        std::string target = asciiLower(toks[0]);
        std::string op = asciiLower(toks[1]);
        lab.sys.draws.clear();
        lab.sys.sounds.clear();
        lab.sys.acted = 0;
        bool res = true;
        if (target == "sys") {
            if (op == "ptr" && toks.size() >= 4) {
                float* p = lab.sys.getPointerPosition();
                p[0] = parseF32(toks[2]); p[1] = parseF32(toks[3]);
            } else if (op == "owner" && toks.size() >= 3) {
                ownerScriptId = parseI32(toks[2]);
                setOwner(lab, a, b, ownerScriptId);
            } else if (op == "lock" && toks.size() >= 3) {
                lab.sys.m_lockCount = parseI32(toks[2]);
            } else if (op == "mouse" && toks.size() >= 3) {
                lab.mouseDown = parseBool(toks[2]); dice::hfe::io::g_inputManager.dev.down = lab.mouseDown;
            } else if (op == "data" && toks.size() >= 5) {
                if (asciiLower(toks[3]) == "f") lab.setFloatData(toks[2], parseF32(toks[4]));
                else lab.setStringData(toks[2], toks[4]);
            } else if (op == "editdata" && toks.size() >= 3) {
                lab.ensureEditData(toks[2]);
            }
            out << opIndex << "\t" << op << "\tsys\t" << b2i(res) << "\t" << lab.sys.acted << "\t";
            for (size_t i = 0; i < lab.sys.sounds.size(); ++i) { if (i) out << ","; out << lab.sys.sounds[i]; }
            out << "\t";
            for (size_t i = 0; i < lab.sys.draws.size(); ++i) { if (i) out << ";"; out << lab.sys.draws[i]; }
            out << "\n";
            opIndex++;
            continue;
        }
        bool isA = target == "a";
        Slot& self = isA ? a : b;
        Slot& peer = isA ? b : a;
        // Sync owner view for C++ methods reading getPointerOwner: our setOwner stores real pointer.
        // Script 'owner' stores slot identity; before calls that compare owner, translate it.
        // We keep sys owner as a real pointer already; ownerId helper unused.
        res = runOp(lab, self, peer, rect, st, toks, op);
        // Refresh the pointer owner pointer after node creation or a method's setPointerOwner(this).
        {
            Node* o = lab.sys.getPointerOwner();
            if (o == nodeOf(a)) ownerScriptId = 1;
            else if (o == nodeOf(b)) ownerScriptId = 2;
            setOwner(lab, a, b, ownerScriptId);
        }
        int actId = lab.sys.acted;
        std::string row = std::to_string(opIndex) + "\t" + op + "\t" + (isA ? "a" : "b") + "\t" + b2i(res) + "\t" +
                          std::to_string(actId) + "\t";
        for (size_t i = 0; i < lab.sys.sounds.size(); ++i) { if (i) row += ","; row += std::to_string(lab.sys.sounds[i]); }
        row += "\t";
        for (size_t i = 0; i < lab.sys.draws.size(); ++i) { if (i) row += ";"; row += lab.sys.draws[i]; }
        row += "\t";
        row += dumpSlot(lab, self, peer);
        out << row << "\n";
        opIndex++;
    }
    return 0;
}
