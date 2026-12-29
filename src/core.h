// Logic Sandbox - core types, component catalog and circuit model.
// Portable C++17, no dependencies.
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>

namespace ls {

// ------------------------------------------------------------------ basics
struct Vec2i {
    int x = 0, y = 0;
};
inline Vec2i operator+(Vec2i a, Vec2i b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2i operator-(Vec2i a, Vec2i b) { return {a.x - b.x, a.y - b.y}; }
inline bool operator==(Vec2i a, Vec2i b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Vec2i a, Vec2i b) { return !(a == b); }

struct Recti {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(Vec2i p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
    Vec2i center() const { return {x + w / 2, y + h / 2}; }
};
inline Recti operator+(Recti r, Vec2i d) { return {r.x + d.x, r.y + d.y, r.w, r.h}; }

constexpr int GRID = 16;              // logical grid step in world pixels

// ------------------------------------------------------------------ catalog
enum class Cat { Input, Gate, Memory, Block, Display, Other, None };

enum class CT {
    Toggle, Button, Const, Clock,
    And, Or, Not, Nand, Nor, Xor, Xnor, Buffer, TriState,
    SrNor, SrNand, DLatch, DFF, JkFF, TFF, Counter4,
    Mux2, Demux2, Dec2to4, HalfAdder, FullAdder, Cmp1,
    Led, Seg7, Hex, Probe, Label, Dec7,
    Count
};

struct Spec {
    CT type;
    const char *id;          // stable id used in save files
    const char *name;        // russian display name
    Cat cat;
    int pinsIn;              // pin count for fixed parts, minimum for variadic
    int pinsOut;
    bool variadic;           // gate that can grow inputs 2..4
    const char *sym;         // short glyph drawn inside the body
    const char *inNames;     // comma separated
    const char *outNames;
    const char *desc;        // russian description for the info panel
};

const Spec &spec(CT t);
const Spec *specById(const char *id);
int pinCountIn(CT t, int varIn);
int pinCountOut(CT t);
const char *categoryName(Cat c);
Cat categoryOf(CT t);

// Pin geometry. All offsets are relative to component origin (world px).
struct Layout {
    Recti body;
    std::vector<Vec2i> inPins;
    std::vector<Vec2i> outPins;
};
Layout layoutOf(CT t, Vec2i pos, int varIn);

// ------------------------------------------------------------------ circuit
struct Component {
    int id = 0;
    CT type = CT::And;
    Vec2i pos{};
    int varIn = 2;           // for variadic gates
    int val = 0;             // toggle / constant state
    int period = 2;          // clock half period in simulation steps
    std::string text;        // label text / user note
    // runtime state (not saved)
    int q = 0;
    int prevClk = -1;
    int ph = 0;
    std::vector<int> inV;
    std::vector<int> outV;
};

struct Wire {
    int id = 0;
    std::vector<Vec2i> pts;
};

struct Circuit {
    std::vector<Component> comps;
    std::vector<Wire> wires;
    int nextId = 1;
    std::string name = "Без имени 1";

    Component *find(int id);
    const Component *find(int id) const;
    Wire *findWire(int id);
    int addComponent(const Component &c);   // assigns id
    int addWire(const std::vector<Vec2i> &pts); // assigns id
    void remove(std::vector<int> ids);      // component + wire ids
    std::vector<int> idsOfAll() const;
    Recti bounds() const;
    void syncRuntime();                     // resize runtime arrays
};

// Net extraction by geometry. Connection rule:
//   two points connect when they coincide, or a point sits on a wire segment.
//   wires crossing inside their segments do NOT connect.
struct NetMap {
    std::vector<int> netOfPin;   // flat pin index -> net index
    std::vector<int> pinBase;    // per component -> flat index of first pin
    int netCount = 0;

    void build(const Circuit &c);
};

// Pin address helpers used by the editor and the simulator.
struct PinAddr {
    int comp = -1;   // component index in circuit
    bool out = false;
    int pin = 0;
    bool valid() const { return comp >= 0; }
};

int flatPinIndex(const Circuit &c, int compIdx, bool out, int pin);
PinAddr pinAtPoint(const Circuit &c, Vec2i pt, int radius);
// Returns wire id and segment index whose polyline passes through pt.
struct WireHit { int wire = -1; int seg = -1; };
WireHit wireAtPoint(const Circuit &c, Vec2i pt, int radius);
int componentAtPoint(const Circuit &c, Vec2i pt);   // returns comp id or -1
Vec2i snapToGrid(Vec2i p);

// Builds an orthogonal wire route from a to b.
std::vector<Vec2i> routeWire(Vec2i a, Vec2i b);

// Copy the given ids (comps + wires whose both ends are inside) into a fresh circuit
// with coordinates shifted so that the top-left is (0,0)-ish.
Circuit extract(const Circuit &src, const std::vector<int> &ids);
void pasteInto(Circuit &dst, const Circuit &sub, Vec2i at, std::vector<int> *newIds);

} // namespace ls
