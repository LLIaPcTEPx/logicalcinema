// All painting for the editor.
#include "app.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace ls {

// ------------------------------------------------------------------ palette data
const std::vector<PaletteGroup> &paletteGroups() {
    static std::vector<PaletteGroup> g = {
        {Cat::Input, {CT::Toggle, CT::Button, CT::Const, CT::Clock}},
        {Cat::Gate, {CT::And, CT::Or, CT::Not, CT::Nand, CT::Nor, CT::Xor, CT::Xnor, CT::Buffer, CT::TriState}},
        {Cat::Memory, {CT::SrNor, CT::SrNand, CT::DLatch, CT::DFF, CT::JkFF, CT::TFF, CT::Counter4}},
        {Cat::Block, {CT::Mux2, CT::Demux2, CT::Dec2to4, CT::Dec7, CT::HalfAdder, CT::FullAdder, CT::Cmp1}},
        {Cat::Display, {CT::Led, CT::Seg7, CT::Hex}},
        {Cat::Other, {CT::Probe, CT::Label}},
    };
    return g;
}

static const int kPalHeaderH = 26;
static const int kPalRowH = 27;

std::vector<std::pair<Recti, int>> App::paletteRects() const {
    std::vector<std::pair<Recti, int>> out;
    int y = rPalette.y + 8 - paletteScroll;
    for (auto &g : paletteGroups()) {
        y += kPalHeaderH;
        for (size_t i = 0; i < g.items.size(); ++i) {
            Recti r = {rPalette.x + 8, y, rPalette.w - 20, kPalRowH - 3};
            if (r.y + r.h > rPalette.y && r.y < rPalette.y + rPalette.h)
                out.push_back({r, (int)g.items[i]});
            y += kPalRowH;
        }
        y += 6;
    }
    return out;
}

int App::paletteContentHeight() const {
    int total = 8;
    for (auto &g : paletteGroups()) {
        total += kPalHeaderH;
        total += (int)g.items.size() * kPalRowH;
        total += 6;
    }
    return total;
}

// ------------------------------------------------------------------ toolbar data
std::vector<App::TBtn> App::toolbarButtons() const {
    struct Def {
        int id;
        const char *label;
    };
    static const Def defs[] = {
        {1, "Новая"}, {2, "Открыть"}, {3, "Сохранить"}, {4, "Отменить"}, {5, "Повторить"},
        {6, simRunning ? "Пауза" : "Пуск"}, {7, "Шаг"}, {8, "Сброс"},
        {9, "Заготовки"}, {10, "Библиотека"}, {11, themeIdx == 0 ? "Тема: тёмная" : "Тема: светлая"},
        {12, "−"}, {13, "100%"}, {14, "+"}, {15, "Вписать"}, {16, "Справка"},
    };
    std::vector<TBtn> out;
    int x = 10;
    for (auto &d : defs) {
        std::string label = d.label;
        if (d.id == 13) label = std::to_string((int)std::lround(cam.zoom * 100)) + "%";
        int cps = 0;
        for (size_t i = 0; i < label.size(); ++i)
            if (((unsigned char)label[i] & 0xC0) != 0x80) ++cps;
        int w = 0;
        if (d.id == 12 || d.id == 14) w = 30;
        else if (d.id == 13) w = 58;
        else w = 24 + cps * 8;
        if (d.id > 8 && d.id != 9) {
            // keep the group visually apart
        }
        out.push_back({{x, 8, w, 32}, d.id, label, true});
        x += w + 6;
        if (d.id == 5 || d.id == 8 || d.id == 11) x += 10;
    }
    return out;
}

Recti App::bottomButtonRect() const {
    return {rBottom.x + rBottom.w - 128, rBottom.y + 4, 116, rBottom.h - 8};
}

Recti App::textBoxRect() const {
    return {W / 2 - 260, H / 2 - 90, 520, 180};
}
Recti App::textOkRect() const {
    Recti b = textBoxRect();
    return {b.x + b.w - 212, b.y + b.h - 62, 94, 36};
}
Recti App::textCancelRect() const {
    Recti b = textBoxRect();
    return {b.x + b.w - 110, b.y + b.h - 62, 94, 36};
}
Recti App::libBoxRect() const {
    int h = std::min(520, rCanvas.h - 80);
    if (h < 260) h = 260;
    Recti r;
    r.w = std::min(620, rCanvas.w - 60);
    r.x = rCanvas.x + (rCanvas.w - r.w) / 2;
    r.h = h;
    r.y = rCanvas.y + (rCanvas.h - h) / 2;
    return r;
}
Recti App::libCloseRect() const {
    Recti b = libBoxRect();
    return {b.x + b.w - 46, b.y + 16, 28, 28};
}
Recti App::libSaveRect() const {
    Recti b = libBoxRect();
    return {b.x + 24, b.y + 74, 340, 36};
}
Recti App::libListRect() const {
    Recti b = libBoxRect();
    return {b.x, b.y + 122, b.w, b.h - 132};
}
Recti App::helpBoxRect() const {
    int w = std::min(680, W - 80);
    int h = std::min(500, H - 100);
    return {W / 2 - w / 2, H / 2 - h / 2, w, h};
}

// ------------------------------------------------------------------ values
int App::pinNetValue(int compIdx, bool out, int pin) const {
    if (compIdx < 0 || compIdx >= (int)circ.comps.size()) return LZ;
    if (sim.nets.netOfPin.empty()) return LZ;
    int n = sim.netOfComponentPin(circ, compIdx, out, pin);
    if (n < 0 || n >= (int)sim.netVal.size()) return LZ;
    return sim.netVal[(size_t)n];
}

static bool samePoint(Vec2i a, Vec2i b) { return a.x == b.x && a.y == b.y; }
static bool pointOnSeg(Vec2i p, Vec2i a, Vec2i b) {
    if (a.x == b.x) return p.x == a.x && p.y >= std::min(a.y, b.y) && p.y <= std::max(a.y, b.y);
    if (a.y == b.y) return p.y == a.y && p.x >= std::min(a.x, b.x) && p.x <= std::max(a.x, b.x);
    return false;
}

int App::wireValue(const Wire &w) const {
    if (w.pts.size() < 2) return LZ;
    for (size_t ci = 0; ci < circ.comps.size(); ++ci) {
        const Component &c = circ.comps[ci];
        Layout L = layoutOf(c.type, c.pos, c.varIn);
        for (size_t k = 0; k < L.inPins.size(); ++k)
            if (samePoint(L.inPins[k], w.pts.front()) || samePoint(L.inPins[k], w.pts.back()))
                return pinNetValue((int)ci, false, (int)k);
        for (size_t k = 0; k < L.outPins.size(); ++k)
            if (samePoint(L.outPins[k], w.pts.front()) || samePoint(L.outPins[k], w.pts.back()))
                return pinNetValue((int)ci, true, (int)k);
    }
    // no pin on the ends: a pin may sit on the middle of the wire
    for (size_t ci = 0; ci < circ.comps.size(); ++ci) {
        const Component &c = circ.comps[ci];
        Layout L = layoutOf(c.type, c.pos, c.varIn);
        for (size_t s = 0; s + 1 < w.pts.size(); ++s) {
            for (size_t k = 0; k < L.inPins.size(); ++k)
                if (pointOnSeg(L.inPins[k], w.pts[s], w.pts[s + 1])) return pinNetValue((int)ci, false, (int)k);
            for (size_t k = 0; k < L.outPins.size(); ++k)
                if (pointOnSeg(L.outPins[k], w.pts[s], w.pts[s + 1])) return pinNetValue((int)ci, true, (int)k);
        }
    }
    return LZ;
}

static Color valueColor(const Theme &t, int v) {
    switch (v) {
        case L1: return t.wire1;
        case L0: return t.wire0;
        case LX: return t.wireX;
        default: return t.wireZ;
    }
}

// ------------------------------------------------------------------ small widgets
void App::drawButton(Draw &d, Recti r, const std::string &label, bool primary, bool enabled) const {
    const Theme &t = th();
    bool hover = r.contains({mouseX, mouseY});
    Color bg = primary ? t.accent : (hover ? t.btnHover : t.btn);
    if (!enabled) bg = t.btn;
    d.fillRect(r, bg, 6);
    if (!primary) d.strokeRect(r, t.border, 1, 6);
    Color fg = primary ? rgb(255, 255, 255) : (enabled ? t.btnText : t.textDim);
    d.text(label, {r.x + r.w / 2, r.y + r.h / 2}, fg, 13, Align::Center);
}

static std::vector<std::string> wrapText(Draw &d, const std::string &text, int maxW, float size) {
    std::vector<std::string> lines;
    std::string cur;
    std::string word;
    for (size_t i = 0; i <= text.size(); ++i) {
        char ch = i < text.size() ? text[i] : ' ';
        if (ch == ' ' || i == text.size()) {
            if (!word.empty()) {
                std::string cand = cur.empty() ? word : cur + " " + word;
                if (d.textSize(cand, size).x > maxW && !cur.empty()) {
                    lines.push_back(cur);
                    cur = word;
                } else {
                    cur = cand;
                }
                word.clear();
            }
            if (i == text.size() && !cur.empty()) lines.push_back(cur);
        } else {
            word += ch;
        }
    }
    return lines;
}

// ------------------------------------------------------------------ main draw
void App::draw(Draw &d) {
    const Theme &t = th();
    layout();
    d.fillRect({0, 0, W, H}, t.bg);
    drawCanvas(d);
    drawPalette(d);
    drawToolbar(d);
    drawBottom(d);
    drawStatus(d);
    if (infoOpen) drawInfo(d);
    drawMenu(d);
    drawModal(d);

    if (!toast.empty()) {
        Vec2i sz = d.textSize(toast, 13);
        Recti r = {rCanvas.x + rCanvas.w / 2 - sz.x / 2 - 14, rCanvas.y + rCanvas.h - 46, sz.x + 28, 30};
        d.fillRect(r, withAlpha(t.panel, 235), 8);
        d.strokeRect(r, t.border, 1, 8);
        d.text(toast, {r.x + r.w / 2, r.y + r.h / 2}, t.text, 13, Align::Center);
    }
}

// ------------------------------------------------------------------ canvas
void App::drawCanvas(Draw &d) {
    const Theme &t = th();
    d.fillRect(rCanvas, t.canvas);
    d.pushClip(rCanvas);

    // grid
    float z = cam.zoom;
    int step = z < 0.75f ? GRID * 4 : (z < 1.2f ? GRID * 2 : GRID);
    Vec2i w0 = cam.toWorld({rCanvas.x, rCanvas.y});
    Vec2i w1 = cam.toWorld({rCanvas.x + rCanvas.w, rCanvas.y + rCanvas.h});
    int sx0 = (w0.x / step) * step;
    int sy0 = (w0.y / step) * step;
    for (int wx = sx0; wx <= w1.x + step; wx += step) {
        for (int wy = sy0; wy <= w1.y + step; wy += step) {
            Vec2i s = cam.toScreen({wx, wy});
            if (s.x < rCanvas.x || s.y < rCanvas.y || s.x > rCanvas.x + rCanvas.w || s.y > rCanvas.y + rCanvas.h)
                continue;
            d.fillRect({s.x, s.y, 1, 1}, t.grid);
        }
    }
    // medium grid every 4 cells
    {
        int mid = GRID * 4;
        int mx0 = (w0.x / mid) * mid;
        int my0 = (w0.y / mid) * mid;
        for (int wx = mx0; wx <= w1.x + mid; wx += mid) {
            Vec2i a = cam.toScreen({wx, w0.y}), b = cam.toScreen({wx, w1.y});
            d.line(a, b, t.grid, 1);
        }
        for (int wy = my0; wy <= w1.y + mid; wy += mid) {
            Vec2i a = cam.toScreen({w0.x, wy}), b = cam.toScreen({w1.x, wy});
            d.line(a, b, t.grid, 1);
        }
    }
    // strong grid every 8 cells
    if (z > 0.6f) {
        int big = GRID * 8;
        int bx0 = (w0.x / big) * big;
        int by0 = (w0.y / big) * big;
        for (int wx = bx0; wx <= w1.x + big; wx += big) {
            Vec2i a = cam.toScreen({wx, w0.y}), b = cam.toScreen({wx, w1.y});
            d.line(a, b, t.gridStrong, 1);
        }
        for (int wy = by0; wy <= w1.y + big; wy += big) {
            Vec2i a = cam.toScreen({w0.x, wy}), b = cam.toScreen({w1.x, wy});
            d.line(a, b, t.gridStrong, 1);
        }
    }

    // wires
    for (auto &w : circ.wires) drawWire(d, w, sel.count(w.id) > 0, false);

    // components
    for (auto &c : circ.comps) {
        bool s = sel.count(c.id) > 0;
        bool hov = hoverComp == c.id;
        drawComp(d, c, s, hov);
    }

    // pins
    for (size_t ci = 0; ci < circ.comps.size(); ++ci) {
        const Component &c = circ.comps[ci];
        Layout L = layoutOf(c.type, c.pos, c.varIn);
        float pr = std::max(2.5f, 3.4f * z);
        for (size_t k = 0; k < L.inPins.size(); ++k) {
            Vec2i s = cam.toScreen(L.inPins[k]);
            int v = pinNetValue((int)ci, false, (int)k);
            d.circle(s, pr, valueColor(t, v), t.compBorder, 1.f);
        }
        for (size_t k = 0; k < L.outPins.size(); ++k) {
            Vec2i s = cam.toScreen(L.outPins[k]);
            int v = pinNetValue((int)ci, true, (int)k);
            d.circle(s, pr, valueColor(t, v), t.compBorder, 1.f);
        }
    }

    // wire being drawn
    if (dragMode == 2) {
        std::vector<Vec2i> pts = routeWire(dragStartWorld, snapToGrid(dragCurWorld));
        std::vector<Vec2i> sp;
        for (auto &p : pts) sp.push_back(cam.toScreen(p));
        d.polyline(sp, withAlpha(t.accent, 200), std::max(2.f, 2.f * z));
        d.circle(cam.toScreen(snapToGrid(dragCurWorld)), 4.f, t.accent, t.accent, 1.f);
    }

    // selection box
    if (dragMode == 3) {
        Vec2i a = cam.toScreen(dragStartWorld), b = cam.toScreen(dragCurWorld);
        Recti r = {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x), std::abs(a.y - b.y)};
        d.fillRect(r, withAlpha(t.accent, 40));
        d.strokeRect(r, t.accent, 1);
    }

    // placement ghost
    if (placing) {
        Vec2i wp = snapToGrid(cam.toWorld({mouseX, mouseY}));
        Layout L = layoutOf(placeType, wp, 2);
        Vec2i s0 = cam.toScreen({L.body.x, L.body.y});
        Recti r = {s0.x, s0.y, (int)(L.body.w * z), (int)(L.body.h * z)};
        d.fillRect(r, withAlpha(t.accent, 40), 6);
        d.strokeRect(r, t.accent, 1, 6);
        d.text(spec(placeType).name, {r.x + r.w / 2, r.y + r.h / 2}, t.text, 11, Align::Center);
    }

    d.popClip();
    d.strokeRect(rCanvas, t.border, 1);
}

void App::drawWire(Draw &d, const Wire &w, bool selected, bool hover) {
    const Theme &t = th();
    (void)hover;
    if (w.pts.size() < 2) return;
    std::vector<Vec2i> sp;
    for (auto &p : w.pts) sp.push_back(cam.toScreen(p));
    float width = std::max(2.f, 2.2f * cam.zoom);
    int v = wireValue(w);
    Color col = selected ? t.accent : valueColor(t, v);
    d.polyline(sp, col, width);
    if (selected) {
        for (auto &p : sp) d.fillRect({p.x - 2, p.y - 2, 4, 4}, t.accent);
    }
}

// ------------------------------------------------------------------ component
static void drawSegments(Draw &d, Recti box, bool seg[7], Color on, Color off) {
    int x0 = box.x, x1 = box.x + box.w, y0 = box.y, y1 = box.y + box.h;
    int ym = (y0 + y1) / 2;
    float th = std::max(2.0f, box.w * 0.12f);
    auto put = [&](bool on_, Vec2i a, Vec2i b) { d.line(a, b, on_ ? on : off, th); };
    int in = (int)(th * 0.7f);
    put(seg[0], {x0 + in, y0}, {x1 - in, y0});            // a
    put(seg[1], {x1, y0 + in}, {x1, ym - in});            // b
    put(seg[2], {x1, ym + in}, {x1, y1 - in});            // c
    put(seg[3], {x0 + in, y1}, {x1 - in, y1});            // d
    put(seg[4], {x0, ym + in}, {x0, y1 - in});            // e
    put(seg[5], {x0, y0 + in}, {x0, ym - in});            // f
    put(seg[6], {x0 + in, ym}, {x1 - in, ym});            // g
}


void App::drawComp(Draw &d, const Component &c, bool selected, bool hover) {
    const Theme &t = th();
    float z = cam.zoom;
    Layout L = layoutOf(c.type, c.pos, c.varIn);
    Vec2i sp = cam.toScreen({L.body.x, L.body.y});
    Recti r = {sp.x, sp.y, (int)std::max(4.f, L.body.w * z), (int)std::max(4.f, L.body.h * z)};
    Color body = selected ? t.compBodySel : t.compBody;
    Color border = selected ? t.compBorderSel : (hover ? t.accent : t.compBorder);
    float borderW = selected ? 2.f : 1.f;
    Color fg = t.text;

    auto pinV = [&](bool out, int idx) {
        int ci = -1;
        for (size_t i = 0; i < circ.comps.size(); ++i)
            if (circ.comps[i].id == c.id) { ci = (int)i; break; }
        return ci < 0 ? LZ : pinNetValue(ci, out, idx);
    };

    switch (c.type) {
        case CT::Label: {
            Vec2i ts = d.textSize(c.text.empty() ? "Надпись" : c.text, std::max(9.f, 14.f * z));
            Recti lr = {r.x - 4, r.y, ts.x + 10, r.h};
            if (selected) {
                d.fillRect(lr, withAlpha(t.accent, 30), 4);
                d.strokeRect(lr, t.accent, 1, 4);
            }
            d.text(c.text.empty() ? "Надпись" : c.text, {lr.x + 5, lr.y + lr.h / 2},
                   c.text.empty() ? t.textDim : t.text, std::max(9.f, 14.f * z));
            break;
        }
        case CT::Led: {
            int v = pinV(false, 0);
            Color on = t.ledOn;
            Color fillc = (v == L1) ? on : (v == LX ? rgb(255, 152, 0) : rgb(84, 34, 34));
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            Vec2i ctr = {r.x + r.w / 2, r.y + r.h / 2};
            float rad = std::min(r.w, r.h) * 0.3f;
            if (v == L1) d.circle(ctr, rad * 1.6f, withAlpha(on, 55), withAlpha(on, 0), 0.f);
            d.circle(ctr, rad, fillc, t.compBorder, 1.f);
            break;
        }
        case CT::Toggle: {
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            int w = r.w, h = r.h;
            Recti track = {r.x + (int)(w * 0.16f), r.y + (int)(h * 0.28f), (int)(w * 0.68f), (int)(h * 0.44f)};
            d.fillRect(track, c.val ? withAlpha(t.wire1, 90) : t.panelAlt, track.h / 2);
            d.strokeRect(track, t.compBorder, 1, track.h / 2);
            float kn = track.h * 0.42f;
            Vec2i kc = {c.val ? track.x + track.w - (int)kn - 2 : track.x + (int)kn + 2, track.y + track.h / 2};
            d.circle(kc, kn, c.val ? t.wire1 : t.textDim, t.compBorder, 1.f);
            d.text(c.val ? "1" : "0", {r.x + r.w / 2, r.y + 6}, t.textDim, std::max(8.f, 10.f * z), Align::Center);
            break;
        }
        case CT::Button: {
            bool pressed = c.val != 0;
            d.fillRect(r, pressed ? withAlpha(t.accent, 90) : body, 6);
            d.strokeRect(r, pressed ? t.accent : border, borderW, 6);
            Vec2i ctr = {r.x + r.w / 2, r.y + r.h / 2};
            d.circle(ctr, std::min(r.w, r.h) * 0.26f, pressed ? t.accent : t.panelAlt, t.compBorder, 1.f);
            break;
        }
        case CT::Const: {
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            d.text(c.val ? "1" : "0", {r.x + r.w / 2, r.y + r.h / 2}, c.val ? t.wire1 : t.textDim,
                   std::max(11.f, 18.f * z), Align::Center, true);
            break;
        }
        case CT::Clock: {
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            int x0 = r.x + 6, x1 = r.x + r.w - 6, y0 = r.y + 8, y1 = r.y + r.h - 8;
            int xm1 = x0 + (x1 - x0) / 3, xm2 = x0 + 2 * (x1 - x0) / 3;
            std::vector<Vec2i> pts = {{x0, y1}, {xm1, y1}, {xm1, y0}, {xm2, y0}, {xm2, y1}, {x1, y1}};
            d.polyline(pts, t.accent, std::max(1.5f, 1.8f * z));
            break;
        }
        case CT::Seg7: {
            d.fillRect(r, rgb(18, 12, 12), 6);
            d.strokeRect(r, border, borderW, 6);
            bool seg[7];
            for (int i = 0; i < 7; ++i) {
                int v = pinV(false, i);
                seg[i] = (v == L1);
            }
            Recti box = {r.x + (int)(r.w * 0.18f), r.y + (int)(r.h * 0.08f),
                         (int)(r.w * 0.62f), (int)(r.h * 0.82f)};
            drawSegments(d, box, seg, rgb(255, 70, 60), rgb(48, 30, 30));
            int dp = pinV(false, 7);
            d.circle({box.x + box.w + 6, box.y + box.h - 6}, std::max(2.f, 3.f * z),
                     dp == L1 ? rgb(255, 70, 60) : rgb(48, 30, 30), rgb(0, 0, 0, 0), 0.f);
            break;
        }
        case CT::Hex: {
            d.fillRect(r, rgb(18, 12, 12), 6);
            d.strokeRect(r, border, borderW, 6);
            int val = 0, bad = 0;
            for (int i = 0; i < 4; ++i) {
                int v = pinV(false, i);
                if (v == L1) val |= 1 << i;
                else if (v != L0) bad = 1;
            }
            char digits[] = "0123456789ABCDEF";
            std::string s = bad ? "-" : std::string(1, digits[val & 15]);
            d.text(s, {r.x + r.w / 2, r.y + r.h / 2}, bad ? rgb(255, 120, 60) : rgb(255, 70, 60),
                   std::max(14.f, 34.f * z), Align::Center, true);
            break;
        }
        case CT::Probe: {
            int v = pinV(false, 0);
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            d.circle({r.x + r.w - 9, r.y + 9}, 4.f, valueColor(t, v), t.compBorder, 1.f);
            d.text(valueName(v), {r.x + r.w / 2 - 3, r.y + r.h / 2}, valueColor(t, v), std::max(10.f, 15.f * z),
                   Align::Center, true);
            break;
        }
        case CT::Counter4: {
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            d.text(std::to_string(c.q & 15), {r.x + r.w / 2, r.y + r.h / 2 - 6}, t.text,
                   std::max(12.f, 22.f * z), Align::Center, true);
            d.text("CNT", {r.x + r.w / 2, r.y + r.h - 10}, t.textDim, std::max(7.f, 9.f * z), Align::Center);
            break;
        }
        default: {
            d.fillRect(r, body, 6);
            d.strokeRect(r, border, borderW, 6);
            const Spec &s = spec(c.type);
            float symFs = std::max(8.f, (std::string(s.sym).size() > 2 ? 12.f : 17.f) * z);
            d.text(s.sym, {r.x + r.w / 2, r.y + r.h / 2}, fg, symFs, Align::Center, true);
            if ((c.type == CT::DFF || c.type == CT::JkFF || c.type == CT::TFF || c.type == CT::DLatch ||
                 c.type == CT::SrNor || c.type == CT::SrNand) &&
                z > 0.75f) {
                int q = pinV(true, 0);
                d.text(q == L1 ? "1" : (q == L0 ? "0" : "X"), {r.x + r.w - 7, r.y + 8},
                       q == L1 ? t.wire1 : t.textDim, std::max(7.f, 9.f * z), Align::Right);
            }
            break;
        }
    }

    // pin names inside the body
    if (z >= 0.85f && c.type != CT::Label && c.type != CT::Led && c.type != CT::Probe) {
        const Spec &s = spec(c.type);
        std::vector<std::string> inN, outN;
        auto split = [](const char *str) {
            std::vector<std::string> v;
            std::string cur;
            for (const char *p = str; *p; ++p) {
                if (*p == ',') { v.push_back(cur); cur.clear(); }
                else cur += *p;
            }
            if (!cur.empty()) v.push_back(cur);
            return v;
        };
        inN = split(s.inNames);
        outN = split(s.outNames);
        float pfs = std::max(7.f, 9.f * z);
        for (size_t k = 0; k < L.inPins.size() && k < inN.size(); ++k) {
            Vec2i sp2 = cam.toScreen(L.inPins[k]);
            d.text(inN[k], {sp2.x + 7, sp2.y}, t.textDim, pfs);
        }
        for (size_t k = 0; k < L.outPins.size() && k < outN.size(); ++k) {
            Vec2i sp2 = cam.toScreen(L.outPins[k]);
            d.text(outN[k], {sp2.x - 7, sp2.y}, t.textDim, pfs, Align::Right);
        }
    }
}

// ------------------------------------------------------------------ panels
void App::drawPalette(Draw &d) {
    const Theme &t = th();
    d.fillRect(rPalette, t.panel);
    d.line({rPalette.x + rPalette.w, rPalette.y}, {rPalette.x + rPalette.w, rPalette.y + rPalette.h}, t.border, 1);
    d.pushClip({rPalette.x, rPalette.y, rPalette.w - 1, rPalette.h});

    int y = rPalette.y + 8 - paletteScroll;
    for (auto &g : paletteGroups()) {
        if (y + kPalHeaderH > rPalette.y && y < rPalette.y + rPalette.h)
            d.text(categoryName(g.cat), {rPalette.x + 12, y + kPalHeaderH / 2 + 2}, t.textDim, 11, Align::Left, true);
        y += kPalHeaderH;
        for (CT ct : g.items) {
            Recti r = {rPalette.x + 8, y, rPalette.w - 20, kPalRowH - 3};
            if (r.y + r.h > rPalette.y && r.y < rPalette.y + rPalette.h) {
                bool hov = (int)ct == hoveredPalette;
                bool selp = placing && placeType == ct;
                if (selp) d.fillRect(r, t.accentSoft, 5);
                else if (hov) d.fillRect(r, t.btnHover, 5);
                d.fillRect({r.x + 6, r.y + 8, 3, r.h - 16}, spec(ct).cat == Cat::Gate ? t.accent : t.textDim, 1);
                d.text(spec(ct).name, {r.x + 16, r.y + r.h / 2}, selp ? t.text : t.btnText, 12);
            }
            y += kPalRowH;
        }
        y += 6;
    }
    d.popClip();

    int total = paletteContentHeight();
    if (total > rPalette.h) {
        int barH = std::max(30, rPalette.h * rPalette.h / total);
        int maxS = total - rPalette.h;
        int barY = rPalette.y + (int)((float)paletteScroll / std::max(1, maxS) * (rPalette.h - barH));
        d.fillRect({rPalette.x + rPalette.w - 6, barY, 4, barH}, t.border, 2);
    }
}

void App::drawToolbar(Draw &d) {
    const Theme &t = th();
    d.fillRect(rToolbar, t.panel);
    d.line({0, rToolbar.y + rToolbar.h - 1}, {rToolbar.x + rToolbar.w, rToolbar.y + rToolbar.h - 1}, t.border, 1);

    for (auto &b : toolbarButtons()) {
        bool hover = b.r.contains({mouseX, mouseY});
        bool on = (b.id == 6 && simRunning) || (b.id == 11 && themeIdx == 1);
        Color bg = hover ? t.btnHover : (on ? t.accentSoft : t.btn);
        if (b.id == 13) bg = t.panel;
        d.fillRect(b.r, bg, 6);
        if (b.id != 13) d.strokeRect(b.r, t.border, 1, 6);
        d.text(b.label, {b.r.x + b.r.w / 2, b.r.y + b.r.h / 2}, on ? t.text : t.btnText, 13, Align::Center);
    }
}

void App::drawBottom(Draw &d) {
    const Theme &t = th();
    d.fillRect(rBottom, t.panelAlt);
    d.line({rBottom.x, rBottom.y}, {rBottom.x + rBottom.w, rBottom.y}, t.border, 1);

    std::string info;
    if (sel.empty()) {
        info = placing ? std::string("Выбран компонент: ") + spec(placeType).name + " — клик по полю, чтобы поставить"
                       : std::string(kCanvasHint);
    } else if (sel.size() == 1) {
        int id = *sel.begin();
        if (Component *c = circ.find(id)) {
            info = std::string("Выбрано: ") + spec(c->type).name;
            if (c->type == CT::Clock) info += "  (период " + std::to_string(c->period * 2) + " шагов)";
        } else {
            info = "Выбран провод";
        }
    } else {
        info = "Выбрано объектов: " + std::to_string(sel.size());
    }
    d.text(info, {rBottom.x + 14, rBottom.y + rBottom.h / 2}, t.textDim, 12);

    Recti bb = bottomButtonRect();
    bool hasInfoTarget = !sel.empty() || infoCompId != 0;
    d.fillRect(bb, infoOpen ? t.accent : (bb.contains({mouseX, mouseY}) ? t.btnHover : t.btn), 6);
    d.strokeRect(bb, infoOpen ? t.accent : t.border, 1, 6);
    d.text(infoOpen ? "Скрыть инфо" : "Инфо по объекту", {bb.x + bb.w / 2, bb.y + bb.h / 2},
           infoOpen ? rgb(255, 255, 255) : (hasInfoTarget ? t.text : t.textDim), 12, Align::Center);
}

void App::drawStatus(Draw &d) {
    const Theme &t = th();
    d.fillRect(rStatus, t.panel);
    d.line({0, rStatus.y}, {rStatus.x + rStatus.w, rStatus.y}, t.border, 1);

    std::string left = circ.name;
    if (!path.empty()) {
        size_t pos = path.find_last_of("\\/");
        left += "   —   " + (pos == std::string::npos ? path : path.substr(pos + 1));
    }
    if (dirty) left += " *";
    d.text(left, {12, rStatus.y + rStatus.h / 2}, t.textDim, 11);

    std::string mid = simRunning ? "Симуляция идёт" : "Пауза";
    if (sim.oscillating) mid = "Схема не стабилизируется";
    mid += "   •   шаг " + std::to_string(sim.steps);
    d.text(mid, {rStatus.x + rStatus.w / 2, rStatus.y + rStatus.h / 2},
           sim.oscillating ? t.wireX : t.textDim, 11, Align::Center);

    char buf[160];
    std::snprintf(buf, sizeof buf, "компонентов: %d   проводов: %d   зум: %d%%", (int)circ.comps.size(),
                  (int)circ.wires.size(), (int)std::lround(cam.zoom * 100));
    d.text(buf, {rStatus.x + rStatus.w - 12, rStatus.y + rStatus.h / 2}, t.textDim, 11, Align::Right);
}

void App::drawInfo(Draw &d) {
    const Theme &t = th();
    d.fillRect(rInfo, t.panelAlt);
    d.line({rInfo.x, rInfo.y}, {rInfo.x + rInfo.w, rInfo.y}, t.border, 1);

    Component *c = circ.find(infoCompId);
    if (!c) {
        if (!sel.empty()) c = circ.find(*sel.begin());
    }
    if (!c) {
        d.text("Выбери компонент — здесь появится описание и таблица истинности",
               {rInfo.x + 16, rInfo.y + rInfo.h / 2}, t.textDim, 13);
        return;
    }
    const Spec &s = spec(c->type);
    infoCompId = c->id;

    d.text(s.name, {rInfo.x + 16, rInfo.y + 22}, t.text, 16, Align::Left, true);
    d.text(categoryName(s.cat), {rInfo.x + 16, rInfo.y + 44}, t.accent, 11);

    std::string pins = "Входы: ";
    pins += (s.inNames[0] ? s.inNames : "—");
    pins += "     Выходы: ";
    pins += (s.outNames[0] ? s.outNames : "—");
    if (isSequential(c->type)) pins += "     (есть внутреннее состояние)";
    d.text(pins, {rInfo.x + 16, rInfo.y + 62}, t.textDim, 11);

    InfoTable tb = tableFor(c->type, c->varIn);
    std::vector<int> colW;
    for (size_t col = 0; col < tb.headers.size(); ++col) {
        int w = (int)d.textSize(tb.headers[col], 11, true).x + 22;
        for (size_t r2 = 0; r2 < tb.rows.size(); ++r2)
            if (col < tb.rows[r2].size()) w = std::max(w, (int)d.textSize(tb.rows[r2][col], 11).x + 22);
        colW.push_back(w);
    }

    int textW = rInfo.w - 60;
    d.pushClip({rInfo.x + 8, rInfo.y + 72, rInfo.w - 16, rInfo.h - 80});

    std::vector<std::string> lines = wrapText(d, s.desc, textW, 12);
    int y = rInfo.y + 88 - infoScroll;
    for (auto &l : lines) {
        d.text(l, {rInfo.x + 16, y}, t.text, 12);
        y += 18;
    }
    y += 10;
    d.text("Таблица истинности:", {rInfo.x + 16, y}, t.textDim, 11, Align::Left, true);
    y += 18;
    int tx = rInfo.x + 16;
    int ty = y;
    if (!tb.headers.empty()) {
        int cx = tx;
        for (size_t i = 0; i < tb.headers.size(); ++i) {
            d.text(tb.headers[i], {cx + colW[i] / 2, ty + 9}, t.textDim, 11, Align::Center, true);
            cx += colW[i];
        }
        d.line({tx, ty + 18}, {cx, ty + 18}, t.border, 1);
        ty += 20;
        for (size_t r2 = 0; r2 < tb.rows.size(); ++r2) {
            int cx2 = tx;
            for (size_t i = 0; i < tb.rows[r2].size(); ++i) {
                d.text(tb.rows[r2][i], {cx2 + colW[i] / 2, ty + 8}, t.text, 11, Align::Center);
                cx2 += colW[i];
            }
            ty += 18;
        }
    } else {
        d.text("У этого компонента нет таблицы — смотри описание", {tx, ty + 8}, t.textDim, 11);
    }
    d.popClip();
}

// ------------------------------------------------------------------ overlays
void App::drawMenu(Draw &d) {
    if (!menuOpen) return;
    const Theme &t = th();
    d.fillRect({menuRect.x + 3, menuRect.y + 3, menuRect.w, menuRect.h}, withAlpha(t.shadow, 70), 8);
    d.fillRect(menuRect, t.panel, 8);
    d.strokeRect(menuRect, t.border, 1, 8);
    int y = menuRect.y + 8;
    for (size_t i = 0; i < menuItems.size(); ++i) {
        Recti row = {menuRect.x + 4, y, menuRect.w - 8, 26};
        bool en = menuEnabled.empty() || menuEnabled[i];
        if ((int)i == menuHover && en) d.fillRect(row, t.btnHover, 5);
        if (menuItems[i].first.empty()) {
            d.line({row.x + 8, row.y + 13}, {row.x + row.w - 8, row.y + 13}, t.border, 1);
        } else {
            d.text(menuItems[i].first, {row.x + 10, row.y + row.h / 2}, en ? t.text : t.textDim, 12);
        }
        y += 28;
    }
}

void App::drawModal(Draw &d) {
    if (modal == Modal::None) return;
    const Theme &t = th();
    d.fillRect({0, 0, W, H}, rgb(0, 0, 0, 130));

    if (modal == Modal::Text) {
        Recti box = textBoxRect();
        d.fillRect({box.x + 4, box.y + 6, box.w, box.h}, withAlpha(t.shadow, 80), 10);
        d.fillRect(box, t.panel, 10);
        d.strokeRect(box, t.border, 1, 10);
        d.text(prompt.title, {box.x + 24, box.y + 34}, t.text, 15, Align::Left, true);
        Recti field = {box.x + 24, box.y + 60, box.w - 48, 38};
        d.fillRect(field, t.panelAlt, 6);
        d.strokeRect(field, t.accent, 1, 6);
        d.text(prompt.value + "|", {field.x + 12, field.y + field.h / 2}, t.text, 14);
        d.text("Enter — сохранить, Esc — отмена", {box.x + 24, box.y + 116}, t.textDim, 11);
        drawButton(d, textOkRect(), "Готово", true, true);
        drawButton(d, textCancelRect(), "Отмена", false, true);
        return;
    }

    if (modal == Modal::Library) {
        Recti box = libBoxRect();
        d.fillRect({box.x + 4, box.y + 6, box.w, box.h}, withAlpha(t.shadow, 80), 10);
        d.fillRect(box, t.panel, 10);
        d.strokeRect(box, t.border, 1, 10);
        d.text("Библиотека схем", {box.x + 24, box.y + 30}, t.text, 16, Align::Left, true);
        d.text("Клик по строке — вставить на схему", {box.x + 24, box.y + 52}, t.textDim, 11);
        Recti close = libCloseRect();
        d.fillRect(close, close.contains({mouseX, mouseY}) ? t.btnHover : t.btn, 6);
        d.text("X", {close.x + close.w / 2, close.y + close.h / 2}, t.text, 13, Align::Center);
        drawButton(d, libSaveRect(), "Сохранить выделенное в библиотеку", false, !sel.empty());
        Recti list = libListRect();
        d.pushClip(list);
        if (library.empty()) {
            d.text("Пока пусто. Выдели схему рамкой и нажми кнопку выше.",
                   {list.x + 24, list.y + 30}, t.textDim, 12);
        }
        for (size_t i = 0; i < library.size(); ++i) {
            int yy = list.y + 8 - libScroll + (int)i * 42;
            Recti row = {list.x + 16, yy, list.w - 32, 36};
            bool hov = row.contains({mouseX, mouseY});
            d.fillRect(row, hov ? t.btnHover : t.panelAlt, 6);
            d.strokeRect(row, t.border, 1, 6);
            d.text(library[i].name, {row.x + 12, row.y + row.h / 2}, t.text, 13);
            char buf[64];
            std::snprintf(buf, sizeof buf, "%d комп.", (int)library[i].circ.comps.size());
            d.text(buf, {row.x + row.w - 60, row.y + row.h / 2}, t.textDim, 11, Align::Right);
            Recti del = {row.x + row.w - 40, row.y + 5, 32, row.h - 10};
            d.fillRect(del, del.contains({mouseX, mouseY}) ? t.wireX : t.btn, 4);
            d.text("X", {del.x + del.w / 2, del.y + del.h / 2}, del.contains({mouseX, mouseY}) ? rgb(255, 255, 255) : t.textDim,
                   11, Align::Center);
        }
        d.popClip();
        return;
    }

    if (modal == Modal::Help) {
        Recti box = helpBoxRect();
        d.fillRect({box.x + 4, box.y + 6, box.w, box.h}, withAlpha(t.shadow, 80), 10);
        d.fillRect(box, t.panel, 10);
        d.strokeRect(box, t.border, 1, 10);
        d.text("Управление", {box.x + 26, box.y + 30}, t.text, 17, Align::Left, true);
        d.text("Клик мимо окна или Esc — закрыть", {box.x + 26, box.y + 54}, t.textDim, 11);
        static const char *lines[] = {
            "Ctrl+N / Ctrl+O / Ctrl+S — новая схема / открыть / сохранить",
            "Ctrl+Shift+S — сохранить как",
            "Ctrl+Z / Ctrl+Y — отменить / повторить",
            "Ctrl+C / Ctrl+X / Ctrl+V — копировать / вырезать / вставить",
            "Ctrl+D — дублировать выделенное, Del — удалить",
            "Ctrl+A — выделить всё, Ctrl+I — панель инфо",
            "Клик по компоненту — выделить, ещё клик по переключателю — сменить 0/1",
            "Тяни от пина к пину — провод. Конец провода можно перетащить",
            "ЛКМ по пустому полю — рамка выделения",
            "Колесо — зум, СКМ — панорама, F — вписать схему",
            "Пробел — пуск/пауза, S — один шаг, R — сброс состояния",
            "Ctrl+T — светлая/тёмная тема, Ctrl+L — библиотека",
            "Правый клик по вентилю — добавить/убрать вход",
            "Правый клик по генератору — сменить период",
            "",
            "Файлы схем: *.lcs   Библиотека: library.json в папке профиля",
        };
        int y = box.y + 90 - helpScroll;
        d.pushClip({box.x + 10, box.y + 70, box.w - 20, box.h - 80});
        for (auto *l : lines) {
            d.text(l, {box.x + 26, y}, t.text, 12);
            y += 22;
        }
        d.popClip();
        return;
    }
}

} // namespace ls
