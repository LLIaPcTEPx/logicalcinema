// Scripted interaction tests: drives App the way a user would (clicks and drags)
// and checks the resulting circuit. No window involved.
#include "../src/app.h"
#include "../src/render.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace ls;

static int failures = 0;
#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FAIL [%s] %s (line %d)\n", #cond, msg, __LINE__); \
            ++failures;                                                   \
        }                                                                 \
    } while (0)

struct StubPlatform : Platform {
    bool openFile(std::string &p) override {
        p = ".scratch/test_io.lcs";
        return true;
    }
    bool saveFile(std::string &p, const std::string &) override {
        p = ".scratch/test_io.lcs";
        return true;
    }
    void message(const std::string &, const std::string &) override {}
    std::string appDataDir() override { return ".scratch/appdata"; }
};

struct NullDraw : Draw {
    void fillRect(Recti, Color, float) override {}
    void strokeRect(Recti, Color, float, float) override {}
    void line(Vec2i, Vec2i, Color, float) override {}
    void polyline(const std::vector<Vec2i> &, Color, float) override {}
    void circle(Vec2i, float, Color, Color, float) override {}
    void text(const std::string &, Vec2i, Color, float, Align, bool, bool) override {}
    Vec2i textSize(const std::string &s, float size, bool, bool) override {
        int n = 0;
        for (size_t i = 0; i < s.size(); ++i)
            if (((unsigned char)s[i] & 0xC0) != 0x80) ++n;
        return {(int)(n * size * 0.55f), (int)(size * 1.3f)};
    }
    void pushClip(Recti) override {}
    void popClip() override {}
};

static App app;
static NullDraw painter;

static Vec2i toScreen(Vec2i w) { return app.cam.toScreen(w); }

static void click(int x, int y) {
    app.mouseDown(x, y, 1, Mods{});
    app.mouseUp(x, y, 1, Mods{});
}
static void clickW(Vec2i world) {
    Vec2i s = toScreen(world);
    click(s.x, s.y);
}
static Vec2i pinWorld(int compId, bool out, int idx) {
    Component *c = app.circ.find(compId);
    Layout L = layoutOf(c->type, c->pos, c->varIn);
    return out ? L.outPins[(size_t)idx] : L.inPins[(size_t)idx];
}
static void placeAt(CT type, Vec2i world) {
    for (auto &p : app.paletteRects()) {
        if (p.second == (int)type) {
            app.mouseDown(p.first.x + p.first.w / 2, p.first.y + p.first.h / 2, 1, Mods{});
            break;
        }
    }
    clickW(world);
    app.keyDown(Key::Esc, Mods{});
}
static void dragWire(Vec2i from, Vec2i to) {
    Vec2i a = toScreen(from), b = toScreen(to);
    app.mouseDown(a.x, a.y, 1, Mods{});
    app.mouseMove((a.x + b.x) / 2, (a.y + b.y) / 2, Mods{});
    app.mouseMove(b.x, b.y, Mods{});
    app.mouseUp(b.x, b.y, 1, Mods{});
}
static void resetCamera() {
    app.cam.zoom = 1.f;
    app.cam.px = (float)app.rCanvas.x;
    app.cam.py = (float)app.rCanvas.y;
}

int main() {
    system("rm -rf .scratch/appdata && mkdir -p .scratch/appdata shots");
    StubPlatform plat;
    app.resize(1400, 860);
    app.init(&plat);
    app.newSheet();
    resetCamera();
    CHECK(app.circ.comps.empty(), "new sheet is empty");

    // --- place two components from the palette
    placeAt(CT::Toggle, {100, 100});
    placeAt(CT::And, {300, 100});
    CHECK(app.circ.comps.size() == 2, "two components placed");
    CHECK(app.circ.comps[0].type == CT::Toggle, "toggle first");
    CHECK(app.circ.comps[1].type == CT::And, "and second");
    CHECK(app.circ.comps[1].pos == snapToGrid({300, 100}), "snapped placement");

    int tog = app.circ.comps[0].id;
    int gate = app.circ.comps[1].id;

    // --- wire toggle out -> gate in0
    dragWire(pinWorld(tog, true, 0), pinWorld(gate, false, 0));
    CHECK(app.circ.wires.size() == 1, "wire created");
    app.sim.step(app.circ);
    app.sim.step(app.circ);
    CHECK(app.sim.pinValue(app.circ, 1, false, 0) == L0, "gate input follows toggle (0)");

    // --- click toggles the switch
    clickW(pinWorld(tog, true, 0) - Vec2i{24, 0});
    CHECK(app.circ.find(tog)->val == 1, "click flips the toggle");
    app.sim.step(app.circ);
    CHECK(app.sim.pinValue(app.circ, 1, false, 0) == L1, "signal reached the gate");

    // --- move the gate by dragging
    Vec2i before = app.circ.find(gate)->pos;
    {
        Vec2i a = toScreen(before + Vec2i{24, 40});
        app.mouseDown(a.x, a.y, 1, Mods{});
        app.mouseMove(a.x + 64, a.y + 48, Mods{});
        app.mouseUp(a.x + 64, a.y + 48, 1, Mods{});
    }
    CHECK(app.circ.find(gate)->pos != before, "component moved");
    CHECK((app.circ.find(gate)->pos.x - before.x) % GRID == 0, "moved along the grid");
    app.doUndo();
    CHECK(app.circ.find(gate) != nullptr, "undo keeps the circuit sane");
    app.doRedo();

    // --- select all, copy, paste
    size_t n = app.circ.comps.size();
    app.selectAll();
    app.copySel();
    app.pasteClip();
    CHECK(app.circ.comps.size() == n * 2, "paste duplicates components");
    app.doUndo();
    CHECK(app.circ.comps.size() == n, "undo removes the paste");

    // --- duplicate
    app.sel.clear();
    app.sel.insert(gate);
    size_t w0 = app.circ.wires.size();
    app.duplicateSel();
    CHECK(app.circ.comps.size() == n + 1, "duplicate adds one component");
    (void)w0;

    // --- extra inputs on a gate
    app.sel.clear();
    app.sel.insert(gate);
    app.applyMenu(MA_AddInput);
    CHECK(app.circ.find(gate)->varIn == 3, "gate grew a third input");
    app.applyMenu(MA_RemoveInput);
    CHECK(app.circ.find(gate)->varIn == 2, "gate lost it again");

    // --- second wire to the same gate
    dragWire(pinWorld(tog, true, 0), pinWorld(gate, false, 1));
    CHECK(app.circ.wires.size() == 2, "second wire created");

    // --- delete selection
    app.sel.clear();
    app.sel.insert(gate);
    app.deleteSel();
    CHECK(app.circ.find(gate) == nullptr, "component deleted");

    // --- info drawer via the bottom button
    app.sel.clear();
    app.sel.insert(tog);
    Recti bb = app.bottomButtonRect();
    click(bb.x + bb.w / 2, bb.y + bb.h / 2);
    CHECK(app.infoOpen, "info drawer opened");
    app.draw(painter);   // must not crash with the panel open
    app.infoCompId = tog;
    app.draw(painter);
    app.sel.clear();
    app.draw(painter);

    // --- templates
    size_t before2 = app.circ.comps.size();
    app.insertTemplate(3);   // counter template
    CHECK(app.circ.comps.size() > before2, "template inserted");
    app.draw(painter);

    // --- library round trip
    size_t libBefore = app.library.size();
    app.sel.clear();
    for (auto &c : app.circ.comps) app.sel.insert(c.id);
    app.saveSelectionToLibrary();
    CHECK(app.modal == Modal::Text, "name prompt opened");
    app.keyChar('M');
    app.keyChar('y');
    Recti okBtn = app.textOkRect();
    click(okBtn.x + okBtn.w / 2, okBtn.y + okBtn.h / 2);
    CHECK(app.modal == Modal::None, "prompt closed");
    CHECK(app.library.size() == libBefore + 1, "library got an entry");
    CHECK(app.library[0].name.size() >= 2 && app.library[0].name.substr(app.library[0].name.size() - 2) == "My",
          "typed text landed in the name field");

    app.modal = Modal::Library;
    app.draw(painter);
    Recti list = app.libListRect();
    size_t compsBefore = app.circ.comps.size();
    click(list.x + 40, list.y + 20);
    CHECK(app.modal == Modal::None, "library closed after insert");
    CHECK(app.circ.comps.size() > compsBefore, "library entry inserted");
    app.draw(painter);

    // --- save and load through the platform
    app.saveSheet(false);
    CHECK(!app.path.empty(), "file saved");
    size_t savedComps = app.circ.comps.size();
    app.newSheet();
    CHECK(app.circ.comps.empty(), "cleared for load");
    app.openSheet();
    CHECK(app.circ.comps.size() == savedComps, "loaded back the same sheet");

    // --- help overlay draws
    app.modal = Modal::Help;
    app.draw(painter);
    app.keyDown(Key::Esc, Mods{});
    CHECK(app.modal == Modal::None, "help closed with Esc");

    // --- context menu opens and closes
    app.cam.zoom = 1.f;
    app.cam.px = (float)app.rCanvas.x;
    app.cam.py = (float)app.rCanvas.y;
    if (!app.circ.comps.empty()) {
        Vec2i c0 = app.circ.comps[0].pos + Vec2i{20, 20};
        Vec2i s = toScreen(c0);
        app.mouseDown(s.x, s.y, 2, Mods{});
        CHECK(app.menuOpen, "context menu opened");
        app.draw(painter);
        app.keyDown(Key::Esc, Mods{});
        CHECK(!app.menuOpen, "context menu closed");
    }

    // --- drag a wire end onto another pin
    if (app.circ.wires.size() > 0) {
        app.cam.zoom = 1.f;
        app.cam.px = (float)app.rCanvas.x;
        app.cam.py = (float)app.rCanvas.y;
        Wire w = app.circ.wires[0];
        Vec2i end = w.pts.back();
        Vec2i s = toScreen(end);
        app.mouseDown(s.x, s.y, 1, Mods{});
        app.mouseMove(s.x + 32, s.y, Mods{});
        app.mouseMove(s.x + 32, s.y + 48, Mods{});
        app.mouseUp(s.x + 32, s.y + 48, 1, Mods{});
        Wire *wn = app.circ.findWire(w.id);
        CHECK(wn == nullptr || wn->pts.back() != end, "wire endpoint moved");
        app.draw(painter);
    }

    // --- left over states must not crash the painter
    app.placing = true;
    app.placeType = CT::DFF;
    app.mouseMove(app.rCanvas.x + 300, app.rCanvas.y + 300, Mods{});
    app.draw(painter);
    app.placing = false;
    app.dragMode = 3;
    app.dragStartWorld = {10, 10};
    app.dragCurWorld = {200, 200};
    app.draw(painter);
    app.dragMode = 0;
    app.themeIdx = 1;
    app.draw(painter);

    if (failures == 0) {
        std::printf("all interaction checks passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
