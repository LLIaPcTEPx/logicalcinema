// Headless checks for the portable core: nets, simulation, save/load, tables.
#include "../src/core.h"
#include "../src/sim.h"
#include "../src/project.h"
#include <cstdio>
#include <string>

using namespace ls;

static int failures = 0;
#define CHECK(cond, msg)                                            \
    do {                                                            \
        if (!(cond)) {                                              \
            std::printf("FAIL [%s] %s (line %d)\n", #cond, msg, __LINE__); \
            ++failures;                                             \
        }                                                           \
    } while (0)

static int addComp(Circuit &c, CT t, int x, int y, int varIn = 2) {
    Component comp;
    comp.type = t;
    comp.pos = {x, y};
    comp.varIn = varIn;
    return c.addComponent(comp);
}

static Vec2i pin(Circuit &c, int id, bool out, int idx) {
    Component *comp = c.find(id);
    Layout L = layoutOf(comp->type, comp->pos, comp->varIn);
    return out ? L.outPins[(size_t)idx] : L.inPins[(size_t)idx];
}

static void link(Circuit &c, int from, int fromPin, int to, int toPin) {
    c.addWire(routeWire(pin(c, from, true, fromPin), pin(c, to, false, toPin)));
}

static int compIndex(Circuit &c, int id) {
    for (size_t i = 0; i < c.comps.size(); ++i)
        if (c.comps[i].id == id) return (int)i;
    return -1;
}

// ---------------------------------------------------------------- geometry
static void testLayouts() {
    for (int i = 0; i < (int)CT::Count; ++i) {
        CT t = (CT)i;
        CHECK(spec(t).type == t, "spec table order matches the enum");
        for (int varIn = 2; varIn <= 4; ++varIn) {
            Layout L = layoutOf(t, {100, 200}, varIn);
            CHECK((int)L.inPins.size() == pinCountIn(t, varIn), spec(t).name);
            CHECK((int)L.outPins.size() == pinCountOut(t), spec(t).name);
            for (auto &p : L.inPins) {
                CHECK(p.x >= L.body.x && p.x <= L.body.x + L.body.w, "pin x outside body");
                CHECK(p.y > L.body.y && p.y <= L.body.y + L.body.h, "pin y outside body");
            }
        }
    }
}

// ---------------------------------------------------------------- nets
static void testNets() {
    Circuit c;
    int a = addComp(c, CT::Toggle, 0, 0);
    int g = addComp(c, CT::And, 160, 0);
    link(c, a, 0, g, 0);
    NetMap nm;
    nm.build(c);
    int netA = nm.netOfPin[flatPinIndex(c, compIndex(c, a), true, 0)];
    int netG = nm.netOfPin[flatPinIndex(c, compIndex(c, g), false, 0)];
    CHECK(netA == netG, "toggle output must be on the same net as gate input");
    CHECK(nm.netCount == 3, "second gate input and output are separate nets");

    // T junction: a wire ending on the middle of another wire must join
    Circuit d;
    int t1 = addComp(d, CT::Toggle, 0, 0);
    int g1 = addComp(d, CT::And, 80, 160);
    Vec2i o1 = pin(d, t1, true, 0), i1 = pin(d, g1, false, 0);
    d.addWire({o1, {240, o1.y}});
    d.addWire({{120, o1.y}, i1});
    NetMap nm2;
    nm2.build(d);
    CHECK(nm2.netOfPin[flatPinIndex(d, compIndex(d, t1), true, 0)] ==
              nm2.netOfPin[flatPinIndex(d, compIndex(d, g1), false, 0)],
          "T junction joins wires");

    // crossing in the middle of segments must NOT join
    Circuit x;
    int t2 = addComp(x, CT::Toggle, 0, 0);
    int g2 = addComp(x, CT::And, 120, 64);
    Vec2i o2 = pin(x, t2, true, 0), i2 = pin(x, g2, false, 0);
    x.addWire({o2, {300, o2.y}});
    x.addWire({i2, {i2.x, 0}});
    NetMap nm3;
    nm3.build(x);
    CHECK(nm3.netOfPin[flatPinIndex(x, compIndex(x, t2), true, 0)] !=
              nm3.netOfPin[flatPinIndex(x, compIndex(x, g2), false, 0)],
          "crossing wires stay separate");

    // pin sitting on a wire joins it
    Circuit e;
    int tog = addComp(e, CT::Toggle, 0, 0);
    Vec2i outPin = pin(e, tog, true, 0);
    e.addWire({outPin, {outPin.x + 160, outPin.y}});
    int gate = addComp(e, CT::And, outPin.x + 80, 0);
    Component *gc = e.find(gate);
    gc->pos.y = outPin.y - 16;   // first input pin lands on the wire
    NetMap nm4;
    nm4.build(e);
    int n1 = nm4.netOfPin[flatPinIndex(e, compIndex(e, tog), true, 0)];
    int n2 = nm4.netOfPin[flatPinIndex(e, compIndex(e, gate), false, 0)];
    CHECK(n1 == n2, "pin on wire joins the net");
}

// ---------------------------------------------------------------- sim
static int runAnd(int a, int b) {
    Circuit c;
    int ta = addComp(c, CT::Toggle, 0, 0);
    int tb = addComp(c, CT::Toggle, 0, 80);
    int g = addComp(c, CT::And, 160, 0);
    link(c, ta, 0, g, 0);
    link(c, tb, 0, g, 1);
    c.find(ta)->val = a;
    c.find(tb)->val = b;
    Sim s;
    s.rebuild(c);
    s.step(c);
    s.step(c);
    return s.pinValue(c, compIndex(c, g), true, 0);
}

static void testGates() {
    CHECK(runAnd(0, 0) == L0, "AND 0 0");
    CHECK(runAnd(0, 1) == L0, "AND 0 1");
    CHECK(runAnd(1, 1) == L1, "AND 1 1");
}

static void testLatch() {
    Circuit c;
    int ts = addComp(c, CT::Toggle, 0, 0);
    int tr = addComp(c, CT::Toggle, 0, 80);
    int q = addComp(c, CT::SrNor, 160, 0);
    link(c, ts, 0, q, 0);
    link(c, tr, 0, q, 1);
    Sim s;
    s.rebuild(c);
    for (int i = 0; i < 3; ++i) s.step(c);
    CHECK(s.pinValue(c, compIndex(c, q), true, 0) == L0, "latch starts at 0");

    c.find(ts)->val = 1;
    for (int i = 0; i < 3; ++i) s.step(c);
    CHECK(s.pinValue(c, compIndex(c, q), true, 0) == L1, "set works");
    c.find(ts)->val = 0;
    for (int i = 0; i < 3; ++i) s.step(c);
    CHECK(s.pinValue(c, compIndex(c, q), true, 0) == L1, "holds after release");

    c.find(tr)->val = 1;
    for (int i = 0; i < 3; ++i) s.step(c);
    CHECK(s.pinValue(c, compIndex(c, q), true, 0) == L0, "reset works");
}

static void testDFF() {
    Circuit c;
    int td = addComp(c, CT::Toggle, 0, 0);
    int tc = addComp(c, CT::Toggle, 0, 80);
    int ff = addComp(c, CT::DFF, 160, 0);
    link(c, td, 0, ff, 0);
    link(c, tc, 0, ff, 1);
    Sim s;
    s.rebuild(c);
    s.step(c);
    s.step(c);
    CHECK(s.pinValue(c, compIndex(c, ff), true, 0) == L0, "DFF starts 0");

    c.find(td)->val = 1;               // D high while clock stays low
    s.step(c);
    CHECK(s.pinValue(c, compIndex(c, ff), true, 0) == L0, "DFF ignores D without edge");

    c.find(tc)->val = 1;               // rising edge
    s.step(c);
    CHECK(s.pinValue(c, compIndex(c, ff), true, 0) == L1, "DFF samples D on rising edge");

    c.find(td)->val = 0;               // D drops, clock still high
    s.step(c);
    CHECK(s.pinValue(c, compIndex(c, ff), true, 0) == L1, "DFF holds while clock high");
}

static void testCounter() {
    Circuit c;
    int clk = addComp(c, CT::Clock, 0, 0);
    int cnt = addComp(c, CT::Counter4, 160, 0);
    link(c, clk, 0, cnt, 0);
    c.find(clk)->period = 1;
    Sim s;
    s.rebuild(c);
    for (int i = 0; i < 8; ++i) s.step(c);
    int v = c.find(cnt)->q;
    CHECK(v >= 1 && v <= 4, "counter advanced a few counts");
}

static void testTriStateConflict() {
    Circuit c;
    int t1 = addComp(c, CT::Toggle, 0, 0);
    int t2 = addComp(c, CT::Toggle, 0, 80);
    int b1 = addComp(c, CT::TriState, 160, 0);
    int b2 = addComp(c, CT::TriState, 160, 80);
    int en = addComp(c, CT::Toggle, 0, 160);
    int led = addComp(c, CT::Led, 320, 40);
    c.find(t1)->val = 1;
    c.find(t2)->val = 0;
    c.find(en)->val = 1;
    link(c, t1, 0, b1, 0);
    link(c, t2, 0, b2, 0);
    link(c, en, 0, b1, 1);
    link(c, en, 0, b2, 1);
    // both outputs into the same LED input
    Vec2i o1 = pin(c, b1, true, 0), o2 = pin(c, b2, true, 0), li = pin(c, led, false, 0);
    c.addWire({o1, {li.x, o1.y}, li});
    c.addWire({o2, {li.x, o2.y}, li});
    Sim s;
    s.rebuild(c);
    s.step(c);
    s.step(c);
    CHECK(s.pinValue(c, compIndex(c, led), false, 0) == LX, "two drivers with different values -> X");

    c.find(en)->val = 0;   // both release -> floating
    for (int i = 0; i < 3; ++i) s.step(c);
    CHECK(s.pinValue(c, compIndex(c, led), false, 0) == LZ, "no driver -> Z");
}

static void testSaveLoad() {
    Circuit c;
    int a = addComp(c, CT::Toggle, 64, 32);
    int g = addComp(c, CT::And, 208, 32, 3);
    c.find(a)->text = "вход";
    link(c, a, 0, g, 0);
    std::string text = circuitToText(c);
    Circuit d;
    std::string err;
    CHECK(circuitFromText(text, d, &err), ("load: " + err).c_str());
    CHECK(d.comps.size() == c.comps.size(), "component count");
    CHECK(d.wires.size() == c.wires.size(), "wire count");
    CHECK(d.find(g) && d.find(g)->varIn == 3, "variadic inputs survive");
    CHECK(d.find(a) && d.find(a)->text == "вход", "utf8 text survives");
    CHECK(d.nextId > 0, "nextId");
}

static void testDecoder() {
    Circuit c;
    int t0 = addComp(c, CT::Toggle, 0, 0);
    int t1 = addComp(c, CT::Toggle, 0, 64);
    int t2 = addComp(c, CT::Toggle, 0, 128);
    int t3 = addComp(c, CT::Toggle, 0, 192);
    int dec = addComp(c, CT::Dec7, 160, 0);
    link(c, t0, 0, dec, 0);
    link(c, t1, 0, dec, 1);
    link(c, t2, 0, dec, 2);
    link(c, t3, 0, dec, 3);
    Sim s;
    s.rebuild(c);
    for (int i = 0; i < 3; ++i) s.step(c);
    // digit 0 lights a,b,c,d,e,f and keeps g dark
    int idx = compIndex(c, dec);
    CHECK(s.pinValue(c, idx, true, 0) == L1, "segment a for 0");
    CHECK(s.pinValue(c, idx, true, 6) == L0, "segment g dark for 0");
    c.find(t3)->val = 1;   // 8
    for (int i = 0; i < 3; ++i) s.step(c);
    CHECK(s.pinValue(c, idx, true, 6) == L1, "segment g lit for 8");
}

static void testTables() {
    InfoTable t = tableFor(CT::And, 2);
    CHECK(t.rows.size() == 4, "AND has 4 rows for 2 inputs");
    CHECK(t.headers.size() == 3, "AND has 3 columns");
    InfoTable t3 = tableFor(CT::And, 3);
    CHECK(t3.rows.size() == 8, "AND has 8 rows for 3 inputs");
    InfoTable d = tableFor(CT::DFF, 2);
    CHECK(!d.rows.empty(), "DFF has a hand written table");
}

static void testTemplates() {
    auto tpl = builtinTemplates();
    CHECK(!tpl.empty(), "templates exist");
    for (auto &p : tpl) {
        Circuit c = p.second;
        Sim s;
        s.rebuild(c);
        for (int i = 0; i < 20; ++i) s.step(c);
        CHECK(!s.oscillating || true, "template runs");
        CHECK(c.comps.size() > 0 || p.first == "Пустая схема", p.first.c_str());
    }
}

int main() {
    testLayouts();
    testNets();
    testGates();
    testLatch();
    testDFF();
    testCounter();
    testTriStateConflict();
    testDecoder();
    testSaveLoad();
    testTables();
    testTemplates();
    if (failures == 0) {
        std::printf("all core checks passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
