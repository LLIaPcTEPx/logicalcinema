// Offscreen renderer for development: paints the real UI into a PNG so the layout
// can be inspected without a Windows box. Not part of the game build.
#include "../src/app.h"
#include "../src/render.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

using namespace ls;

// ------------------------------------------------------------------ PNG out
static unsigned long crcTable[256];
static void crcInit() {
    for (unsigned long n = 0; n < 256; n++) {
        unsigned long c = n;
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
        crcTable[n] = c;
    }
}
static unsigned long crc32(const unsigned char *buf, size_t len) {
    unsigned long c = 0xFFFFFFFFUL;
    for (size_t i = 0; i < len; i++) c = crcTable[(c ^ buf[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFUL;
}
static void put32(std::vector<unsigned char> &v, unsigned long x) {
    v.push_back((unsigned char)(x >> 24));
    v.push_back((unsigned char)(x >> 16));
    v.push_back((unsigned char)(x >> 8));
    v.push_back((unsigned char)x);
}
static void chunk(std::vector<unsigned char> &out, const char *type, const std::vector<unsigned char> &data) {
    put32(out, (unsigned long)data.size());
    std::vector<unsigned char> body;
    for (int i = 0; i < 4; i++) body.push_back((unsigned char)type[i]);
    body.insert(body.end(), data.begin(), data.end());
    out.insert(out.end(), body.begin(), body.end());
    put32(out, crc32(body.data(), body.size()));
}

struct FB {
    int w = 0, h = 0;
    std::vector<unsigned char> px;   // RGB
    void init(int W, int H) {
        w = W;
        h = H;
        px.assign((size_t)w * h * 3, 0);
    }
    void blend(int x, int y, Color c) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        size_t i = ((size_t)y * w + x) * 3;
        float a = c.a / 255.f;
        px[i + 0] = (unsigned char)(px[i + 0] * (1 - a) + c.r * a);
        px[i + 1] = (unsigned char)(px[i + 1] * (1 - a) + c.g * a);
        px[i + 2] = (unsigned char)(px[i + 2] * (1 - a) + c.b * a);
    }
    void save(const char *path) {
        std::vector<unsigned char> raw;
        raw.reserve((size_t)h * (w * 3 + 1));
        for (int y = 0; y < h; y++) {
            raw.push_back(0);
            raw.insert(raw.end(), px.begin() + (size_t)y * w * 3, px.begin() + (size_t)(y + 1) * w * 3);
        }
        std::vector<unsigned char> z;
        z.push_back(0x78);
        z.push_back(0x01);
        size_t pos = 0;
        while (pos < raw.size()) {
            size_t n = std::min<size_t>(65535, raw.size() - pos);
            bool last = pos + n >= raw.size();
            z.push_back(last ? 1 : 0);
            z.push_back((unsigned char)(n & 0xFF));
            z.push_back((unsigned char)(n >> 8));
            z.push_back((unsigned char)(~n & 0xFF));
            z.push_back((unsigned char)((~n >> 8) & 0xFF));
            z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
            pos += n;
        }
        unsigned long a1 = 1, a2 = 0;
        for (unsigned char c : raw) {
            a1 = (a1 + c) % 65521;
            a2 = (a2 + a1) % 65521;
        }
        put32(z, (a2 << 16) | a1);

        std::vector<unsigned char> out = {137, 80, 78, 71, 13, 10, 26, 10};
        std::vector<unsigned char> ihdr;
        put32(ihdr, (unsigned long)w);
        put32(ihdr, (unsigned long)h);
        ihdr.push_back(8);
        ihdr.push_back(2);
        ihdr.push_back(0);
        ihdr.push_back(0);
        ihdr.push_back(0);
        chunk(out, "IHDR", ihdr);
        chunk(out, "IDAT", z);
        chunk(out, "IEND", {});
        FILE *f = std::fopen(path, "wb");
        if (!f) return;
        std::fwrite(out.data(), 1, out.size(), f);
        std::fclose(f);
    }
};

// ------------------------------------------------------------------ painter
struct SWDraw : Draw {
    FB fb;
    std::vector<Recti> clips;

    bool visible(int x, int y) const {
        if (x < 0 || y < 0 || x >= fb.w || y >= fb.h) return false;
        if (clips.empty()) return true;
        const Recti &r = clips.back();
        return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }
    void fillRect(Recti r, Color c, float radius) override {
        if (c.a == 0) return;
        int rad = (int)radius;
        for (int y = r.y; y < r.y + r.h; y++) {
            for (int x = r.x; x < r.x + r.w; x++) {
                if (rad > 0) {
                    int dx = 0, dy = 0;
                    if (x < r.x + rad) dx = r.x + rad - x;
                    else if (x >= r.x + r.w - rad) dx = x - (r.x + r.w - rad - 1);
                    if (y < r.y + rad) dy = r.y + rad - y;
                    else if (y >= r.y + r.h - rad) dy = y - (r.y + r.h - rad - 1);
                    if (dx && dy && dx * dx + dy * dy > rad * rad) continue;
                }
                if (visible(x, y)) fb.blend(x, y, c);
            }
        }
    }
    void strokeRect(Recti r, Color c, float width, float radius) override {
        (void)radius;
        int wd = std::max(1, (int)width);
        for (int y = r.y; y < r.y + r.h; y++)
            for (int x = r.x; x < r.x + r.w; x++)
                if (x < r.x + wd || x >= r.x + r.w - wd || y < r.y + wd || y >= r.y + r.h - wd)
                    if (visible(x, y)) fb.blend(x, y, c);
    }
    void line(Vec2i a, Vec2i b, Color c, float width) override {
        float half = std::max(0.5f, width / 2.f);
        int x0 = (int)std::floor(std::min(a.x, b.x) - half), x1 = (int)std::ceil(std::max(a.x, b.x) + half);
        int y0 = (int)std::floor(std::min(a.y, b.y) - half), y1 = (int)std::ceil(std::max(a.y, b.y) + half);
        float dx = (float)(b.x - a.x), dy = (float)(b.y - a.y);
        float len2 = dx * dx + dy * dy;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float px = x + 0.5f - a.x, py = y + 0.5f - a.y;
                float t = len2 > 0 ? (px * dx + py * dy) / len2 : 0;
                t = std::max(0.f, std::min(1.f, t));
                float ex = px - t * dx, ey = py - t * dy;
                if (ex * ex + ey * ey <= half * half && visible(x, y)) fb.blend(x, y, c);
            }
    }
    void polyline(const std::vector<Vec2i> &pts, Color c, float width) override {
        for (size_t i = 0; i + 1 < pts.size(); ++i) line(pts[i], pts[i + 1], c, width);
    }
    void circle(Vec2i c, float r, Color fill, Color stroke, float strokeW) override {
        for (int y = (int)(c.y - r - 1); y <= (int)(c.y + r + 1); y++)
            for (int x = (int)(c.x - r - 1); x <= (int)(c.x + r + 1); x++) {
                float d = std::sqrt((x + 0.5f - c.x) * (x + 0.5f - c.x) + (y + 0.5f - c.y) * (y + 0.5f - c.y));
                if (d <= r - std::max(0.5f, strokeW) && fill.a && visible(x, y)) fb.blend(x, y, fill);
                else if (stroke.a && std::abs(d - r) < std::max(0.6f, strokeW * 0.7f) && visible(x, y))
                    fb.blend(x, y, stroke);
            }
    }
    void text(const std::string &s, Vec2i pos, Color c, float size, Align align, bool bold, bool mono) override {
        (void)bold;
        (void)mono;
        int n = 0;
        for (size_t i = 0; i < s.size(); ++i)
            if (((unsigned char)s[i] & 0xC0) != 0x80) ++n;
        int cw = (int)(size * 0.55f);
        int wdt = n * cw;
        int hgt = (int)(size * 0.74f);
        int x = pos.x;
        if (align == Align::Center) x -= wdt / 2;
        else if (align == Align::Right) x -= wdt;
        int y = pos.y - hgt / 2;
        // silhouette: one bar per character, so text extents stay visible
        int ci = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            unsigned char ch = (unsigned char)s[i];
            if ((ch & 0xC0) == 0x80) continue;
            if (s[i] != ' ') {
                Recti g = {x + ci * cw, y, std::max(1, cw - 2), hgt};
                fillRect(g, withAlpha(c, 110), 1);
            }
            ci++;
        }
    }
    Vec2i textSize(const std::string &s, float size, bool bold, bool mono) override {
        (void)bold;
        (void)mono;
        int n = 0;
        for (size_t i = 0; i < s.size(); ++i)
            if (((unsigned char)s[i] & 0xC0) != 0x80) ++n;
        return {(int)(n * size * 0.55f), (int)(size * 1.3f)};
    }
    void pushClip(Recti r) override {
        if (!clips.empty()) {
            Recti p = clips.back();
            Recti n;
            n.x = std::max(p.x, r.x);
            n.y = std::max(p.y, r.y);
            n.w = std::min(p.x + p.w, r.x + r.w) - n.x;
            n.h = std::min(p.y + p.h, r.y + r.h) - n.y;
            if (n.w < 0) n.w = 0;
            if (n.h < 0) n.h = 0;
            clips.push_back(n);
        } else {
            clips.push_back(r);
        }
    }
    void popClip() override {
        if (!clips.empty()) clips.pop_back();
    }
};

// ------------------------------------------------------------------ stub platform
struct StubPlatform : Platform {
    bool openFile(std::string &) override { return false; }
    bool saveFile(std::string &, const std::string &) override { return false; }
    void message(const std::string &, const std::string &) override {}
    std::string appDataDir() override { return "."; }
};

static void shot(App &app, SWDraw &p, const char *path) {
    p.fb.init(app.W, app.H);
    p.clips.clear();
    app.draw(p);
    p.fb.save(path);
    std::printf("wrote %s\n", path);
}

int main() {
    crcInit();
    StubPlatform plat;
    App app;
    SWDraw painter;
    app.resize(1420, 880);
    app.init(&plat);
    app.resize(1420, 880);
    app.fitView();

    for (int i = 0; i < 40; ++i) app.frame(0.02);
    shot(app, painter, "shots/01_dark.png");

    // select the counter and open the info drawer
    int counterIdx = -1;
    for (size_t i = 0; i < app.circ.comps.size(); ++i)
        if (app.circ.comps[i].type == CT::Counter4) counterIdx = (int)i;
    if (counterIdx >= 0) {
        Layout L = layoutOf(app.circ.comps[counterIdx].type, app.circ.comps[counterIdx].pos,
                            app.circ.comps[counterIdx].varIn);
        Vec2i ctr = L.body.center();
        Vec2i sp = app.cam.toScreen(ctr);
        app.mouseDown(sp.x, sp.y, 1, Mods{});
        app.mouseUp(sp.x, sp.y, 1, Mods{});
        Recti bb = app.bottomButtonRect();
        app.mouseDown(bb.x + bb.w / 2, bb.y + bb.h / 2, 1, Mods{});
        app.mouseUp(bb.x + bb.w / 2, bb.y + bb.h / 2, 1, Mods{});
    }
    for (int i = 0; i < 15; ++i) app.frame(0.02);
    shot(app, painter, "shots/02_info.png");

    // place a gate via the palette
    app.mouseDown(app.rBottom.x + 4, app.rBottom.y + 4, 1, Mods{});
    for (auto &pr : app.paletteRects()) {
        if (pr.second == (int)CT::And) {
            app.mouseDown(pr.first.x + pr.first.w / 2, pr.first.y + pr.first.h / 2, 1, Mods{});
            break;
        }
    }
    app.mouseDown(app.rCanvas.x + 200, app.rCanvas.y + 120, 1, Mods{});
    app.mouseUp(app.rCanvas.x + 200, app.rCanvas.y + 120, 1, Mods{});
    app.keyDown(Key::Esc, Mods{});
    shot(app, painter, "shots/03_placing.png");

    // light theme
    app.themeIdx = 1;
    shot(app, painter, "shots/04_light.png");

    // context menu on the counter
    app.themeIdx = 0;
    if (counterIdx >= 0) {
        Layout L = layoutOf(app.circ.comps[counterIdx].type, app.circ.comps[counterIdx].pos,
                            app.circ.comps[counterIdx].varIn);
        Vec2i sp = app.cam.toScreen(L.body.center());
        app.mouseDown(sp.x, sp.y, 2, Mods{});
    }
    shot(app, painter, "shots/05_menu.png");

    // library and help
    app.mouseDown(4, 4, 1, Mods{});
    app.shortcut('l', Mods{true, false, false});
    shot(app, painter, "shots/06_library.png");
    app.keyDown(Key::Esc, Mods{});
    app.shortcut('h', Mods{true, false, false});
    shot(app, painter, "shots/07_help.png");
    app.keyDown(Key::Esc, Mods{});

    // --- a sheet with the display chain and every kind of memory cell
    app.newSheet();
    app.infoOpen = false;
    auto addC = [&](CT t, int x, int y, int vin = 2, const char *txt = nullptr) {
        Component c;
        c.type = t;
        c.pos = {x, y};
        c.varIn = vin;
        if (txt) c.text = txt;
        return app.circ.addComponent(c);
    };
    auto pinp = [&](int id, bool out, int k) {
        Component *c = app.circ.find(id);
        Layout L = layoutOf(c->type, c->pos, c->varIn);
        return out ? L.outPins[(size_t)k] : L.inPins[(size_t)k];
    };
    auto linkc = [&](int a, int ap, int b, int bp) {
        app.circ.addWire(routeWire(pinp(a, true, ap), pinp(b, false, bp)));
    };
    int clk = addC(CT::Clock, 64, 96);
    int cnt = addC(CT::Counter4, 144, 96);
    int dec = addC(CT::Dec7, 256, 96);
    int seg = addC(CT::Seg7, 352, 80);
    linkc(clk, 0, cnt, 0);
    for (int i = 0; i < 4; ++i) linkc(cnt, i, dec, i);
    for (int i = 0; i < 7; ++i) linkc(dec, i, seg, i);

    int tog = addC(CT::Toggle, 64, 320, 2, "CNT");
    int dff = addC(CT::DFF, 176, 288);
    int jk = addC(CT::JkFF, 176, 368);
    int sr = addC(CT::SrNor, 176, 448);
    int led1 = addC(CT::Led, 320, 296);
    int led2 = addC(CT::Led, 320, 392);
    int led3 = addC(CT::Led, 320, 456);
    int probe = addC(CT::Probe, 320, 512);
    linkc(clk, 0, dff, 1);
    linkc(tog, 0, dff, 0);
    linkc(dff, 0, led1, 0);
    linkc(clk, 0, jk, 2);
    linkc(jk, 0, led2, 0);
    linkc(tog, 0, sr, 0);
    linkc(sr, 0, led3, 0);
    linkc(sr, 1, probe, 0);
    int mux = addC(CT::Mux2, 448, 288);
    int led4 = addC(CT::Led, 528, 296);
    linkc(tog, 0, mux, 0);
    linkc(clk, 0, mux, 1);
    linkc(clk, 0, mux, 2);
    linkc(mux, 0, led4, 0);
    addC(CT::Label, 448, 400, 2, "Демо-плата");
    app.sim.rebuild(app.circ);
    for (int i = 0; i < 25; ++i) app.frame(0.05);
    app.fitView();
    shot(app, painter, "shots/08_parts.png");
    return 0;
}
