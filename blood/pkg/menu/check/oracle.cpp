// C++ parity oracle compiling the real Code/BF2/External/BFMeme toolkit sources.
// Drives real dice::meme::System, TransformNode, SplitNode, PictureNode, CullNode,
// EffectNode, ShowEffectNode, ColorEffect, AlphaFadeEffect, BlendFuncEffect, MoveEffect,
// SliderNode, LogicalData/EqualData/NotEqualData/LessData/LessEqualData/AndData/OrData/NotData,
// and records every drawn element's exact order, kind, name, place, size, quad corners, color and blend.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#define private public
#define protected public
#include "External/BFMeme/System.h"
#include "External/BFMeme/EventQueue.h"
#include "External/BFMeme/Node.h"
#include "External/BFMeme/TransformNode.h"
#include "External/BFMeme/SplitNode.h"
#include "External/BFMeme/PictureNode.h"
#include "External/BFMeme/CullNode.h"
#include "External/BFMeme/EffectNode.h"
#include "External/BFMeme/ShowEffectNode.h"
#include "External/BFMeme/SliderNode.h"
#include "External/BFMeme/Effect.h"
#include "External/BFMeme/ColorEffect.h"
#include "External/BFMeme/AlphaFadeEffect.h"
#include "External/BFMeme/BlendFuncEffect.h"
#include "External/BFMeme/MoveEffect.h"
#include "External/BFMeme/Quad.h"
#include "External/BFMeme/Style.h"
#include "External/BFMeme/Data.h"
#include "External/BFMeme/BoolData.h"
#include "External/BFMeme/IntData.h"
#include "External/BFMeme/FloatData.h"
#include "External/BFMeme/LogicalData.h"
#include "External/BFMeme/AndData.h"
#include "External/BFMeme/OrData.h"
#include "External/BFMeme/NotData.h"
#include "External/BFMeme/EqualData.h"
#include "External/BFMeme/NotEqualData.h"
#include "External/BFMeme/LessData.h"
#include "External/BFMeme/LessEqualData.h"
#include "External/BFMeme/NamedObjectRegistry.h"
#include "External/BFMeme/TypeDescriptor.h"
#undef protected
#undef private

// Minimal symbols referenced by Node.cpp / System.cpp / NamedObjectRegistry.cpp (never called during update/paint).
#include "Core/Debug.h"
namespace dice { namespace hfe {
Debug::Debug(DebugType, const std::string&, int, const std::string&) {}
Debug::~Debug() {}
} }
namespace dice { namespace meme {
class Bf2ButtonNode { public: static TypeDescriptor* getClassType(); bool releasePointerForHud(); };
class Bf2ObjectMarkerNode { public: static TypeDescriptor* getClassType(); bool clearShowFlagsForHud(); };
class Bf2EditNode { public: static TypeDescriptor* getClassType(); };
class BfEditNode { public: static TypeDescriptor* getClassType(); };
class BfEditNodeInt { public: bool releaseIntegerFocus(System*, const Rect*, const NodeState*); };
class PathNode : public Node { public: virtual bool resetTransition(); };
TypeDescriptor* Bf2ButtonNode::getClassType() { return nullptr; }
bool Bf2ButtonNode::releasePointerForHud() { return false; }
TypeDescriptor* Bf2ObjectMarkerNode::getClassType() { return nullptr; }
bool Bf2ObjectMarkerNode::clearShowFlagsForHud() { return false; }
TypeDescriptor* Bf2EditNode::getClassType() { return nullptr; }
TypeDescriptor* BfEditNode::getClassType() { return nullptr; }
bool BfEditNodeInt::releaseIntegerFocus(System*, const Rect*, const NodeState*) { return false; }
bool PathNode::resetTransition() { return false; }
bool saveNamedObject(System*, Object*&) { return false; }
class Pointer { public: static TypeDescriptor* getClassType(); };
TypeDescriptor* Pointer::getClassType() { return nullptr; }
bool positionPointer(System*, Pointer*, float, float) { return false; }
bool updatePointer(System*, Pointer*, float) { return true; }
bool paintPointer(System*, Pointer*) { return true; }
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
} }

using namespace dice::meme;

namespace {

std::string asciiLower(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool isBuilderCommand(const std::string& cmd, const std::string& name) {
    static const std::string prefix = "hudbuilder.";
    return cmd.size() == prefix.size() + name.size()
        && cmd.compare(0, prefix.size(), prefix) == 0
        && cmd.compare(prefix.size(), name.size(), name) == 0;
}

float parseF32(const std::string& s) {
    if (s.empty()) return 0.0f;
    return static_cast<float>(std::strtod(s.c_str(), nullptr));
}

int parseI32(const std::string& s) {
    if (s.empty()) return 0;
    return static_cast<int>(std::strtol(s.c_str(), nullptr, 10));
}

struct DrawRecord {
    unsigned order;
    std::string kind;
    std::string name;
    Rect bounds;
    Quad quad;
};

// Concrete BFMeme System subclass that records every drawn quad and holds HUD variables.
class OracleSystem : public System {
public:
    OracleSystem(float w, float h) : System(w, h) {}

    bool drawTexture(TextureHandle, Quad* quad) override {
        DrawRecord r;
        r.order = static_cast<unsigned>(draws.size());
        r.kind = currentKind.empty() ? "pic" : currentKind;
        r.name = currentName;
        r.bounds = currentBounds;
        r.quad = *quad;
        draws.push_back(r);
        return true;
    }

    bool drawCharacter(int, FontHandle, Quad* quad) override {
        DrawRecord r;
        r.order = static_cast<unsigned>(draws.size());
        r.kind = "chr";
        r.name = currentName;
        r.bounds = currentBounds;
        r.quad = *quad;
        draws.push_back(r);
        return true;
    }

    float getVarFloat(const std::string& name) const {
        auto it = varsFloat.find(asciiLower(name));
        return it == varsFloat.end() ? 0.0f : it->second;
    }

    void setVarFloat(const std::string& name, float v) {
        varsFloat[asciiLower(name)] = v;
    }

    void setVarString(const std::string& name, const std::string& v) {
        varsString[asciiLower(name)] = v;
    }

    std::map<std::string, float> varsFloat;
    std::map<std::string, std::string> varsString;
    std::vector<DrawRecord> draws;
    std::string currentName;
    std::string currentKind;
    Rect currentBounds{0, 0, 0, 0, 0};
};

// Named Data reading from OracleSystem::varsFloat.
class NamedVarData : public Data {
public:
    explicit NamedVarData(const std::string& var) : Data(nullptr), varName(var) {}
    float getFloat(System* sys) override {
        return static_cast<OracleSystem*>(sys)->getVarFloat(varName);
    }
    std::string varName;
};

// Thin named wrappers over the real BFMeme nodes so getName() returns their script name
// and paintSelf records the exact bounds/name/kind passed through the real BFMeme traversal.
class NamedSplitNode : public SplitNode {
public:
    explicit NamedSplitNode(const std::string& n) : SplitNode(), nameStr(n) {}
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    std::string nameStr;
};

class NamedTransformNode : public TransformNode {
public:
    NamedTransformNode(const std::string& n, float x, float y, float w, float h)
        : TransformNode(), nameStr(n), baseX(x), baseY(y), offX(0.0f), offY(0.0f) {
        m_position.x = x;
        m_position.y = y;
        m_size.x = w;
        m_size.y = h;
    }
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    void syncPos() {
        m_position.x = baseX + offX;
        m_position.y = baseY + offY;
    }
    std::string nameStr;
    float baseX, baseY, offX, offY;
};

class NamedPictureNode : public PictureNode {
public:
    NamedPictureNode(const std::string& n, const std::string& k)
        : PictureNode(1), nameStr(n), drawKind(k), rotationDeg(0.0f), cx(0.0f), cy(0.0f) {}
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    void paintSelf(System* system, const NodeState*, const Rect* bounds,
                   const Rect* clip, RenderContext* context) override {
        auto* os = static_cast<OracleSystem*>(system);
        os->currentName = nameStr;
        os->currentKind = drawKind;
        os->currentBounds = *bounds;
        if (drawKind == "lst") {
            Quad q(bounds, clip);
            os->drawTexture(0, &q);
            return;
        }
        Quad q(bounds, clip);
        if (rotationDeg != 0.0f) {
            float rad = static_cast<float>(static_cast<double>(rotationDeg) * 0.017453292519943295);
            float center[2] = {bounds->x + cx, bounds->y + cy};
            rotateQuad(&q, center, rad);
        }
        drawContextTexture(context, system, m_texture, &q);
    }
    std::string nameStr;
    std::string drawKind;
    float rotationDeg, cx, cy;
};

class NamedCullNode : public CullNode {
public:
    NamedCullNode(const std::string& n, Data* d) : CullNode(), nameStr(n) {
        m_data = d;
    }
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    std::string nameStr;
};

class NamedEffectNode : public EffectNode {
public:
    NamedEffectNode(const std::string& n, Effect* e) : EffectNode(e), nameStr(n) {}
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    std::string nameStr;
};

class NamedShowEffectNode : public ShowEffectNode {
public:
    NamedShowEffectNode(const std::string& n, Effect* e) : ShowEffectNode(e), nameStr(n) {}
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    std::string nameStr;
};

class NamedTransformListNode : public Node {
public:
    explicit NamedTransformListNode(const std::string& n) : Node(), nameStr(n) {}
    const char* getName() override { return nameStr.c_str(); }
    bool slot_0x24() override { return true; }
    bool update(System* system, const NodeState* state, const Rect* bounds, float delta) override {
        float y = 0.0f;
        for (Node* ch : children) {
            if (auto* t = dynamic_cast<NamedTransformNode*>(ch)) {
                t->baseX = 0.0f;
                t->baseY = y;
                t->syncPos();
                y += t->m_size.y;
            }
        }
        return Node::update(system, state, bounds, delta);
    }
    std::string nameStr;
    std::vector<Node*> children;
};

// Builder matching Bf2HudBuilder's exact insertNode/registerNode/wrapper mechanics using real BFMeme nodes.
struct OracleBuilder {
    OracleSystem& sys;
    Node* cursorGfx = nullptr;
    Node* cursorTxt = nullptr;
    Node* activeData = nullptr;
    std::string activeNodeName = "NULL";
    std::string lastParent = "NULL";
    bool syncTxtCursor = true;

    std::map<std::string, Node*> namedExact;
    std::map<std::string, Node*> namedLower;
    std::vector<NamedCullNode*> allCulls;

    explicit OracleBuilder(OracleSystem& s) : sys(s) {}

    void registerName(Node* n) {
        if (!n) return;
        const char* nm = n->getName();
        if (!nm || !nm[0]) return;
        std::string s(nm);
        namedExact[s] = n;
        namedLower[asciiLower(s)] = n;
    }

    Node* findNode(const std::string& name) {
        auto it = namedExact.find(name);
        if (it != namedExact.end()) return it->second;
        auto it2 = namedLower.find(asciiLower(name));
        if (it2 != namedLower.end()) return it2->second;
        return nullptr;
    }

    Node* initRoot(const std::string& rootName) {
        if (Node* existing = findNode(rootName)) return existing;
        auto* n = new NamedSplitNode(rootName);
        registerName(n);
        if (!sys.getRootNode()) {
            sys.getRootNode() = n;
        } else {
            Node* cur = sys.getRootNode();
            while (cur->getChild(0)) cur = cur->getChild(0);
            cur->setChild(0, n);
        }
        activeNodeName = rootName;
        return n;
    }

    Node* findLastNode(const std::string& parent) {
        Node* cur = findNode(parent);
        if (!cur) return nullptr;
        if (cur->getChildCount() > 1) {
            if (!cur->getChild(1)) return nullptr;
            cur = cur->getChild(1);
        }
        while (cur->getChild(0)) cur = cur->getChild(0);
        return cur;
    }

    Node* findPredecessor(const std::string& parent, const std::string& name) {
        Node* cur = findNode(parent);
        if (!cur || !cur->getChild(0)) return nullptr;
        do {
            Node* ch = cur->getChild(0);
            if (ch && ch->slot_0x24() && ch->getName() && name == ch->getName()) return cur;
            cur = ch;
        } while (cur && cur->getChild(0));
        return nullptr;
    }

    bool insertNode(const std::string& parent, Node* node, int mode) {
        if (parent != lastParent) {
            lastParent = parent;
            cursorGfx = nullptr;
            cursorTxt = nullptr;
        }
        if (!cursorGfx && !cursorTxt) {
            Node* last = findLastNode(parent);
            cursorGfx = last;
            cursorTxt = last;
            syncTxtCursor = true;
        }
        if (mode == 0 || mode == 1) {
            Node* cursor = (mode == 0) ? cursorGfx : cursorTxt;
            if (cursor) {
                node->setChild(0, cursor->getChild(0));
                cursor->setChild(0, node);
            } else {
                Node* p = findNode(parent);
                if (!p || p->getChildCount() <= 1) return false;
                node->setChild(0, p->getChild(1));
                p->setChild(1, node);
            }
            if (mode == 0) {
                cursorGfx = node;
                if (syncTxtCursor) cursorTxt = node;
            } else {
                cursorTxt = node;
                syncTxtCursor = false;
            }
            return true;
        }
        if (mode == 2) {
            Node* last = findLastNode(parent);
            if (last) {
                node->setChild(0, last->getChild(0));
                last->setChild(0, node);
                return true;
            }
            Node* p = findNode(parent);
            if (!p || p->getChildCount() <= 1) return false;
            node->setChild(0, p->getChild(1));
            p->setChild(1, node);
            return true;
        }
        return false;
    }

    bool setActiveObject(const std::string&, const std::string& name) {
        Node* f = findNode(name);
        if (!f) { activeData = nullptr; return false; }
        activeData = f;
        activeNodeName = name;
        return true;
    }

    bool registerNode(const std::string& parent, Node* node, Node* data, int mode) {
        activeNodeName = "NULL";
        if (!findNode(parent)) initRoot(parent);
        if (!insertNode(parent, node, mode) || !node) return false;
        registerName(node);
        if (data) {
            registerName(data);
            if (!setActiveObject(parent, data->getName())) return false;
            activeNodeName = node->getName();
            return true;
        }
        return setActiveObject(parent, node->getName());
    }

    bool wrapActive(Node* wrapper) {
        Node* n = findNode(activeNodeName);
        if (!n) return false;
        wrapper->setChild(0, n->getChild(1));
        n->setChild(1, wrapper);
        registerName(wrapper);
        return true;
    }

    bool wrapCullNext(Node* wrapper) {
        Node* cull = findNode(activeNodeName + "CullNode");
        if (!cull) return false;
        wrapper->setChild(0, cull->getChild(0));
        cull->setChild(0, wrapper);
        registerName(wrapper);
        return true;
    }

    void execTokens(const std::vector<std::string>& toks) {
        if (toks.empty()) return;
        std::string cmd = asciiLower(toks[0]);
        if (cmd == "rem") return;

        if (cmd == "hudbuilder.createsplitnode" && toks.size() >= 3) {
            if (findPredecessor(toks[1], toks[2])) return;
            registerNode(toks[1], new NamedSplitNode(toks[2]), nullptr, 2);
        } else if (cmd == "hudbuilder.createtransformnode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            registerNode(toks[1], t, nullptr, 2);
        } else if (cmd == "hudbuilder.createpicturenode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "PictureNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createtextnode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "TextNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 1);
        } else if (cmd == "hudbuilder.createbuttonnode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "ButtonNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createbarnode" && toks.size() >= 8) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "BarNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[4])), float(parseI32(toks[5])),
                                             float(parseI32(toks[6])), float(parseI32(toks[7])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createcompassnode" && toks.size() >= 8) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "CompassNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[4])), float(parseI32(toks[5])),
                                             float(parseI32(toks[6])), float(parseI32(toks[7])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createlistnode" && toks.size() >= 9) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "ListNode", "lst");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createeditnode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "EditNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createslidernode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* s = new SliderNode();
            s->m_minimum = parseF32(toks[3]);
            s->m_maximum = parseF32(toks[4]);
            s->m_thumbSpan = parseF32(toks[5]);
            auto* t = new NamedTransformNode(toks[2], 0, 0, 0, 0);
            t->setChild(1, s);
            registerNode(toks[1], t, nullptr, 0);
        } else if (cmd == "hudbuilder.createtransformlistnode" && toks.size() >= 8) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* tl = new NamedTransformListNode(toks[2] + "TransformListNode");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, tl);
            registerNode(toks[1], t, tl, 0);
        } else if (cmd == "hudbuilder.createmapnode" && toks.size() >= 3) {
            auto* p = new NamedPictureNode(toks[2], "pic");
            auto* t = new NamedTransformNode(toks[1], 0, 0, 800, 600);
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createminimapnode" && toks.size() >= 7) {
            auto* p = new NamedPictureNode(toks[2], "pic");
            auto* t = new NamedTransformNode(toks[1], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createobjectmarkernode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "MarkerNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createobjectselectionnode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "SelectionNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createhovernode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "HoverNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createtilenode" && toks.size() >= 7) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "TileNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[3])), float(parseI32(toks[4])),
                                             float(parseI32(toks[5])), float(parseI32(toks[6])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (cmd == "hudbuilder.createoccupiednode" && toks.size() >= 8) {
            if (findPredecessor(toks[1], toks[2])) return;
            auto* p = new NamedPictureNode(toks[2] + "OccupiedNode", "pic");
            auto* t = new NamedTransformNode(toks[2], float(parseI32(toks[4])), float(parseI32(toks[5])),
                                             float(parseI32(toks[6])), float(parseI32(toks[7])));
            t->setChild(1, p);
            registerNode(toks[1], t, p, 0);
        } else if (isBuilderCommand(cmd, "newlayer")) {
            cursorGfx = nullptr;
            cursorTxt = nullptr;
        } else if (cmd == "hudbuilder.setactiveobject" && toks.size() >= 3) {
            setActiveObject(toks[1], toks[2]);
        } else if (cmd == "hudbuilder.setnodepos" && toks.size() >= 3) {
            if (auto* t = dynamic_cast<NamedTransformNode*>(findNode(activeNodeName))) {
                t->baseX = float(parseI32(toks[1]));
                t->baseY = float(parseI32(toks[2]));
                t->syncPos();
            }
        } else if (cmd == "hudbuilder.setnodeoffset" && toks.size() >= 3) {
            if (auto* t = dynamic_cast<NamedTransformNode*>(findNode(activeNodeName))) {
                t->offX = float(parseI32(toks[1]));
                t->offY = float(parseI32(toks[2]));
                t->syncPos();
            }
        } else if (cmd == "hudbuilder.setnodesize" && toks.size() >= 3) {
            if (auto* t = dynamic_cast<NamedTransformNode*>(findNode(activeNodeName))) {
                t->m_size.x = float(parseI32(toks[1]));
                t->m_size.y = float(parseI32(toks[2]));
            }
        } else if (cmd == "hudbuilder.setnodecolor" && toks.size() >= 5) {
            std::string cname = activeNodeName + "ColorEffect";
            float r = parseF32(toks[1]), g = parseF32(toks[2]), b = parseF32(toks[3]), a = parseF32(toks[4]);
            if (auto* ex = dynamic_cast<NamedEffectNode*>(findNode(cname))) {
                if (auto* ce = dynamic_cast<ColorEffect*>(ex->m_effect)) {
                    ce->m_color = Color{r, g, b, a};
                }
                return;
            }
            wrapActive(new NamedEffectNode(cname, new ColorEffect(r, g, b, a)));
        } else if (cmd == "hudbuilder.setnodeshowvariable" && toks.size() >= 2) {
            std::string cname = activeNodeName + "CullNode";
            Data* d = new NamedVarData(toks[1]);
            if (auto* ex = dynamic_cast<NamedCullNode*>(findNode(cname))) {
                ex->m_data = d;
                return;
            }
            auto* c = new NamedCullNode(cname, d);
            allCulls.push_back(c);
            wrapActive(c);
        } else if (cmd == "hudbuilder.setnodelogicshowvariable" && toks.size() >= 4) {
            std::string cname = activeNodeName + "CullNode";
            Data* lhs = new NamedVarData(toks[2]);
            Data* rhs = new IntData(parseI32(toks[3]), nullptr);
            std::string op = asciiLower(toks[1]);
            Data* expr = lhs;
            if (op == "equal") { auto* e = new EqualData(nullptr); e->setData(lhs, rhs); expr = e; }
            else if (op == "notequal") { auto* e = new NotEqualData(); e->setData(lhs, rhs); expr = e; }
            else if (op == "less") { auto* e = new LessData(); e->setData(lhs, rhs); expr = e; }
            else if (op == "lessequal") { auto* e = new LessEqualData(); e->setData(lhs, rhs); expr = e; }
            else if (op == "and") { auto* e = new AndData(nullptr); e->setData(lhs, rhs); expr = e; }
            else if (op == "or") { auto* e = new OrData(nullptr); e->setData(lhs, rhs); expr = e; }
            else if (op == "not") { auto* e = new NotData(nullptr); e->m_first = lhs; expr = e; }
            auto* c = new NamedCullNode(cname, expr);
            allCulls.push_back(c);
            wrapActive(c);
        } else if (cmd == "hudbuilder.setnodeintime" && toks.size() >= 2) {
            if (auto* ex = dynamic_cast<NamedCullNode*>(findNode(activeNodeName + "CullNode"))) {
                ex->m_inTime = parseF32(toks[1]);
            }
        } else if (cmd == "hudbuilder.setnodeouttime" && toks.size() >= 2) {
            if (auto* ex = dynamic_cast<NamedCullNode*>(findNode(activeNodeName + "CullNode"))) {
                ex->m_outTime = parseF32(toks[1]);
            }
        } else if (isBuilderCommand(cmd, "addnodealphashoweffect")) {
            std::string cname = activeNodeName + "AlphaShowEffect";
            if (!findNode(cname)) wrapCullNext(new NamedShowEffectNode(cname, new AlphaFadeEffect()));
        } else if (cmd == "hudbuilder.addnodeblendeffect" && toks.size() >= 3) {
            std::string cname = activeNodeName + "BlendEffect";
            if (!findNode(cname)) wrapActive(new NamedEffectNode(cname, new BlendFuncEffect(parseI32(toks[1]), parseI32(toks[2]))));
        } else if (cmd == "hudbuilder.addnodemoveshoweffect" && toks.size() >= 3) {
            std::string cname = activeNodeName + "MoveEffect";
            if (!findNode(cname)) {
                wrapCullNext(new NamedShowEffectNode(cname, new MoveEffect(
                    new FloatData(parseF32(toks[1]), nullptr),
                    new IntData(parseI32(toks[2]), nullptr))));
            }
        } else if (cmd == "hudbuilder.setpicturenoderotation" && toks.size() >= 2) {
            if (auto* p = dynamic_cast<NamedPictureNode*>(activeData)) {
                p->rotationDeg = parseF32(toks[1]);
            }
        } else if (cmd == "hudbuilder.setpicturenodecenterpoint" && toks.size() >= 3) {
            if (auto* p = dynamic_cast<NamedPictureNode*>(activeData)) {
                p->cx = parseF32(toks[1]);
                p->cy = parseF32(toks[2]);
            }
        } else if (cmd == "hudbuilder.addtransformlistnode" && toks.size() >= 2) {
            if (auto* tl = dynamic_cast<NamedTransformListNode*>(activeData)) {
                if (Node* ch = findNode(toks[1])) tl->children.push_back(ch);
            }
        } else if (cmd == "huditems.setbool" && toks.size() >= 3) {
            sys.setVarFloat(toks[1], parseI32(toks[2]) != 0 ? 1.0f : 0.0f);
        } else if (cmd == "huditems.setfloat" && toks.size() >= 3) {
            sys.setVarFloat(toks[1], parseF32(toks[2]));
        } else if (cmd == "huditems.setstring" && toks.size() >= 3) {
            sys.setVarString(toks[1], toks[2]);
        }
    }
};

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> out;
    size_t i = 0, n = line.size();
    while (i < n) {
        while (i < n && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r' || line[i] == '\n')) ++i;
        if (i >= n) break;
        if (line[i] == '"') {
            ++i;
            size_t start = i;
            while (i < n && line[i] != '"') ++i;
            out.emplace_back(line.substr(start, i - start));
            if (i < n && line[i] == '"') ++i;
        } else {
            size_t start = i;
            while (i < n && line[i] != ' ' && line[i] != '\t' && line[i] != '\r' && line[i] != '\n') ++i;
            out.emplace_back(line.substr(start, i - start));
        }
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: cpp-oracle <commands.con> <out.tsv> [delta] [all_visible]\n");
        return 2;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::fprintf(stderr, "cpp-oracle: failed to open %s\n", argv[1]);
        return 1;
    }
    float delta = argc >= 4 ? parseF32(argv[3]) : 1.0f;
    bool allVis = argc >= 5 ? (parseI32(argv[4]) != 0) : false;

    OracleSystem sys(800.0f, 600.0f);
    sys.m_eventQueue = new EventQueue(10);
    OracleBuilder builder(sys);
    builder.initRoot("IngameHud");

    std::string line;
    int inRem = 0;
    while (std::getline(in, line)) {
        auto toks = tokenize(line);
        if (toks.empty()) continue;
        std::string head = asciiLower(toks[0]);
        if (head == "beginrem") { ++inRem; continue; }
        if (head == "endrem") { if (inRem > 0) --inRem; continue; }
        if (inRem == 0) builder.execTokens(toks);
    }

    if (allVis) {
        for (NamedCullNode* c : builder.allCulls) c->m_fade = 1.0f;
    } else {
        sys.update(delta);
    }
    sys.paint();

    std::FILE* out = std::fopen(argv[2], "wb");
    if (!out) {
        std::fprintf(stderr, "cpp-oracle: failed to open %s\n", argv[2]);
        return 1;
    }
    for (const auto& d : sys.draws) {
        const auto& b = d.bounds;
        const auto& c0 = d.quad.corners[0];
        const auto& c2 = d.quad.corners[2];
        std::fprintf(out, "%u\t%s\t%s\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%d\t%d\n",
                     d.order, d.kind.c_str(), d.name.c_str(),
                     b.x, b.y, b.width, b.height, b.z,
                     c0.x, c0.y, c2.x, c2.y,
                     c0.color.r, c0.color.g, c0.color.b, c0.color.a,
                     d.quad.state08, d.quad.state0c);
    }
    std::fclose(out);
    return 0;
}
