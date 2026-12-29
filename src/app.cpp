#include "app.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace ls {

const char *kCanvasHint = "ЛКМ — выбрать  •  перетащить пин — провод  •  колесо — зум  •  СКМ — панорама";

// ------------------------------------------------------------------ theme
static Theme makeDark() {
    Theme t;
    t.bg = rgb(16, 19, 24);
    t.panel = rgb(24, 28, 35);
    t.panelAlt = rgb(31, 36, 44);
    t.border = rgb(43, 49, 59);
    t.text = rgb(220, 227, 237);
    t.textDim = rgb(138, 149, 165);
    t.accent = rgb(76, 154, 255);
    t.accentSoft = rgb(38, 62, 94);
    t.canvas = rgb(14, 17, 21);
    t.grid = rgb(30, 35, 43);
    t.gridStrong = rgb(40, 47, 57);
    t.compBody = rgb(35, 40, 51);
    t.compBodySel = rgb(43, 53, 66);
    t.compBorder = rgb(57, 65, 79);
    t.compBorderSel = rgb(76, 154, 255);
    t.wire0 = rgb(90, 100, 114);
    t.wire1 = rgb(61, 220, 132);
    t.wireX = rgb(255, 95, 86);
    t.wireZ = rgb(56, 63, 73);
    t.ledOn = rgb(255, 77, 77);
    t.btn = rgb(33, 39, 47);
    t.btnHover = rgb(43, 51, 62);
    t.btnDown = rgb(53, 80, 111);
    t.btnText = rgb(219, 226, 236);
    t.shadow = rgb(0, 0, 0, 110);
    return t;
}
static Theme makeLight() {
    Theme t;
    t.bg = rgb(240, 243, 248);
    t.panel = rgb(255, 255, 255);
    t.panelAlt = rgb(247, 249, 252);
    t.border = rgb(216, 223, 233);
    t.text = rgb(22, 32, 46);
    t.textDim = rgb(93, 107, 125);
    t.accent = rgb(22, 103, 214);
    t.accentSoft = rgb(206, 224, 247);
    t.canvas = rgb(251, 252, 254);
    t.grid = rgb(228, 234, 242);
    t.gridStrong = rgb(206, 216, 228);
    t.compBody = rgb(255, 255, 255);
    t.compBodySel = rgb(232, 241, 253);
    t.compBorder = rgb(195, 205, 219);
    t.compBorderSel = rgb(22, 103, 214);
    t.wire0 = rgb(139, 151, 168);
    t.wire1 = rgb(23, 163, 74);
    t.wireX = rgb(217, 48, 37);
    t.wireZ = rgb(196, 205, 217);
    t.ledOn = rgb(229, 57, 53);
    t.btn = rgb(238, 242, 247);
    t.btnHover = rgb(226, 233, 242);
    t.btnDown = rgb(206, 224, 247);
    t.btnText = rgb(28, 39, 53);
    t.shadow = rgb(20, 30, 45, 44);
    return t;
}
const Theme &themeDark() {
    static Theme t = makeDark();
    return t;
}
const Theme &themeLight() {
    static Theme t = makeLight();
    return t;
}
const Theme &App::th() const { return themeIdx == 0 ? themeDark() : themeLight(); }

// ------------------------------------------------------------------ camera
Vec2i Cam::toScreen(Vec2i w) const {
    return {(int)std::lround(w.x * zoom + px), (int)std::lround(w.y * zoom + py)};
}
Vec2i Cam::toWorld(Vec2i s) const {
    if (zoom <= 0.01f) return {0, 0};
    return {(int)std::lround((s.x - px) / zoom), (int)std::lround((s.y - py) / zoom)};
}

// ------------------------------------------------------------------ layout
void App::layout() {
    const int toolbarH = 48, statusH = 26, bottomH = 30, paletteW = 206;
    int infoH = infoOpen ? 216 : 0;
    rToolbar = {0, 0, W, toolbarH};
    rPalette = {0, toolbarH, paletteW, H - toolbarH - statusH};
    rStatus = {0, H - statusH, W, statusH};
    rBottom = {paletteW, H - statusH - bottomH, W - paletteW, bottomH};
    rInfo = {paletteW, H - statusH - bottomH - infoH, W - paletteW, infoH};
    rCanvas = {paletteW, toolbarH, W - paletteW, H - toolbarH - statusH - bottomH - infoH};
    if (rCanvas.h < 80) rCanvas.h = 80;
}

void App::resize(int w, int h) {
    W = std::max(640, w);
    H = std::max(420, h);
    layout();
}

static void appendUtf8(std::string &s, unsigned cp) {
    if (cp < 0x80) s += (char)cp;
    else if (cp < 0x800) {
        s += (char)(0xC0 | (cp >> 6));
        s += (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        s += (char)(0xE0 | (cp >> 12));
        s += (char)(0x80 | ((cp >> 6) & 0x3F));
        s += (char)(0x80 | (cp & 0x3F));
    } else {
        s += (char)(0xF0 | (cp >> 18));
        s += (char)(0x80 | ((cp >> 12) & 0x3F));
        s += (char)(0x80 | ((cp >> 6) & 0x3F));
        s += (char)(0x80 | (cp & 0x3F));
    }
}

// ------------------------------------------------------------------ init
void App::init(Platform *p) {
    platform = p;
    templates = builtinTemplates();
    loadLibrary();
    for (size_t i = 0; i < templates.size(); ++i)
        if (templates[i].first.find("Счётчик") != std::string::npos) {
            circ = templates[i].second;
            circ.name = "Счётчик 0..F";
            break;
        }
    if (circ.comps.empty()) {
        circ = Circuit();
        circ.name = "Без имени 1";
    }
    undoStack.clear();
    UndoEntry e;
    e.circ = circ;
    undoStack.push_back(e);
    undoPos = 0;
    dirty = false;
    layout();
    sim.rebuild(circ);
    sim.resetStates(circ);
    fitView();
}

void App::fitView() {
    layout();
    Recti b = circ.bounds();
    float margin = 50.f;
    float fitX = (rCanvas.w - margin * 2) / std::max(1.f, (float)b.w);
    float fitY = (rCanvas.h - margin * 2) / std::max(1.f, (float)b.h);
    float z = std::min(fitX, fitY);
    z = std::min(z, 1.4f);
    cam.zoom = std::max(0.35f, z);
    float cx = b.x + b.w * 0.5f, cy = b.y + b.h * 0.5f;
    cam.px = rCanvas.x + rCanvas.w * 0.5f - cx * cam.zoom;
    cam.py = rCanvas.y + rCanvas.h * 0.5f - cy * cam.zoom;
}

void App::zoomBy(float factor, Vec2i about) {
    float oldZoom = cam.zoom;
    float nz = std::max(0.35f, std::min(3.0f, oldZoom * factor));
    cam.px = about.x - (about.x - cam.px) * (nz / oldZoom);
    cam.py = about.y - (about.y - cam.py) * (nz / oldZoom);
    cam.zoom = nz;
}

// ------------------------------------------------------------------ frame
void App::frame(double dt) {
    if (toastTimer > 0) {
        toastTimer -= dt;
        if (toastTimer <= 0) toast.clear();
    }
    if (!simRunning) return;
    simAcc += dt;
    double stepDt = 1.0 / std::max(1, stepRate);
    int guard = 0;
    while (simAcc >= stepDt && guard < 40) {
        sim.step(circ);
        simAcc -= stepDt;
        ++guard;
    }
    if (simAcc > stepDt * 4) simAcc = 0;
}

void App::singleStep() {
    sim.step(circ);
    setToast("Шаг " + std::to_string(sim.steps));
}

void App::resetSim() {
    sim.resetStates(circ);
    simAcc = 0;
    setToast("Состояние сброшено");
}

void App::reseed() { sim.rebuild(circ); }

void App::setToast(const std::string &s) {
    toast = s;
    toastTimer = 2.4;
}

// ------------------------------------------------------------------ undo
void App::pushUndo() {
    UndoEntry e;
    e.circ = circ;
    for (int id : sel) e.sel.push_back(id);
    if (undoPos >= 0 && undoPos + 1 < (int)undoStack.size()) undoStack.resize((size_t)undoPos + 1);
    undoStack.push_back(e);
    if (undoStack.size() > 120) undoStack.erase(undoStack.begin());
    undoPos = (int)undoStack.size() - 1;
    dirty = true;
}
void App::doUndo() {
    if (undoPos <= 0) {
        setToast("Отменять больше нечего");
        return;
    }
    --undoPos;
    circ = undoStack[(size_t)undoPos].circ;
    sel.clear();
    for (int id : undoStack[(size_t)undoPos].sel) sel.insert(id);
    circ.syncRuntime();
    sim.rebuild(circ);
    sim.resetStates(circ);
    setToast("Отменено");
}
void App::doRedo() {
    if (undoPos + 1 >= (int)undoStack.size()) {
        setToast("Повторять нечего");
        return;
    }
    ++undoPos;
    circ = undoStack[(size_t)undoPos].circ;
    sel.clear();
    for (int id : undoStack[(size_t)undoPos].sel) sel.insert(id);
    circ.syncRuntime();
    sim.rebuild(circ);
    sim.resetStates(circ);
    setToast("Повторено");
}

// ------------------------------------------------------------------ edit ops
Component *App::selSingle() {
    if (sel.size() != 1) return nullptr;
    return circ.find(*sel.begin());
}

void App::newSheet() {
    Circuit empty;
    empty.name = "Без имени " + std::to_string((int)undoStack.size() + 1);
    circ = empty;
    sel.clear();
    path.clear();
    infoOpen = false;
    layout();
    sim.rebuild(circ);
    sim.resetStates(circ);
    undoStack.clear();
    UndoEntry e;
    e.circ = circ;
    undoStack.push_back(e);
    undoPos = 0;
    dirty = false;
    fitView();
    setToast("Новая схема");
}

void App::openSheet() {
    std::string p;
    if (!platform->openFile(p)) return;
    Circuit loaded;
    std::string err;
    if (!loadCircuitFile(loaded, p, &err)) {
        platform->message("Не получилось открыть", err);
        return;
    }
    circ = loaded;
    circ.syncRuntime();
    sel.clear();
    path = p;
    sim.rebuild(circ);
    sim.resetStates(circ);
    undoStack.clear();
    UndoEntry e;
    e.circ = circ;
    undoStack.push_back(e);
    undoPos = 0;
    dirty = false;
    fitView();
    setToast("Открыто: " + circ.name);
}

void App::saveSheet(bool forceDialog) {
    std::string p = path;
    if (p.empty() || forceDialog) {
        if (!platform->saveFile(p, circ.name)) return;
    }
    std::string err;
    if (!saveCircuitFile(circ, p, &err)) {
        platform->message("Не получилось сохранить", err);
        return;
    }
    path = p;
    dirty = false;
    setToast("Сохранено: " + circ.name);
}

void App::copySel() {
    if (sel.empty()) {
        setToast("Ничего не выбрано");
        return;
    }
    std::vector<int> ids(sel.begin(), sel.end());
    clipboard = extract(circ, ids);
    setToast("Скопировано: " + std::to_string(clipboard.comps.size()) + " шт.");
}
void App::cutSel() {
    if (sel.empty()) return;
    copySel();
    deleteSel();
}
void App::pasteClip() {
    if (clipboard.comps.empty() && clipboard.wires.empty()) {
        setToast("Буфер пуст");
        return;
    }
    Vec2i c = cam.toWorld({rCanvas.x + rCanvas.w / 2, rCanvas.y + rCanvas.h / 2});
    Vec2i at = {(int)(std::floor(c.x / (float)GRID) * GRID) - 48, (int)(std::floor(c.y / (float)GRID) * GRID) - 48};
    std::vector<int> newIds;
    pasteInto(circ, clipboard, at, &newIds);
    sel.clear();
    for (int id : newIds) sel.insert(id);
    sim.rebuild(circ);
    pushUndo();
    setToast("Вставлено");
}
void App::duplicateSel() {
    if (sel.empty()) {
        setToast("Ничего не выбрано");
        return;
    }
    std::vector<int> ids(sel.begin(), sel.end());
    Circuit sub = extract(circ, ids);
    std::vector<int> newIds;
    pasteInto(circ, sub, {GRID * 2, GRID * 2}, &newIds);
    sel.clear();
    for (int id : newIds) sel.insert(id);
    sim.rebuild(circ);
    pushUndo();
    setToast("Дублировано");
}
void App::deleteSel() {
    if (sel.empty()) return;
    std::vector<int> ids(sel.begin(), sel.end());
    circ.remove(ids);
    sel.clear();
    sim.rebuild(circ);
    pushUndo();
    setToast("Удалено");
}
void App::selectAll() {
    sel.clear();
    for (auto &c : circ.comps) sel.insert(c.id);
    for (auto &w : circ.wires) sel.insert(w.id);
    setToast("Выбрано: " + std::to_string(sel.size()));
}

void App::insertCircuit(const Circuit &c) {
    Vec2i center = cam.toWorld({rCanvas.x + rCanvas.w / 2, rCanvas.y + rCanvas.h / 2});
    Recti b = c.bounds();
    Vec2i at = {center.x - b.w / 2 - b.x, center.y - b.h / 2 - b.y};
    at.x = (int)(std::floor(at.x / (float)GRID) * GRID);
    at.y = (int)(std::floor(at.y / (float)GRID) * GRID);
    std::vector<int> newIds;
    pasteInto(circ, c, at, &newIds);
    sel.clear();
    for (int id : newIds) sel.insert(id);
    sim.rebuild(circ);
    pushUndo();
}

void App::insertTemplate(int index) {
    if (index < 0 || index >= (int)templates.size()) return;
    insertCircuit(templates[(size_t)index].second);
    setToast("Вставлена заготовка: " + templates[(size_t)index].first);
}

// ------------------------------------------------------------------ library
static std::string joinPath(const std::string &a, const char *name) {
    if (a.empty()) return name;
    char last = a.back();
    if (last == '\\' || last == '/') return a + name;
    return a + "\\" + name;
}

void App::loadLibrary() {
    library.clear();
    if (!platform) return;
    std::string p = joinPath(platform->appDataDir(), "library.json");
    FILE *f = std::fopen(p.c_str(), "rb");
    if (!f) return;
    std::string text;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    std::fclose(f);
    std::string err;
    libraryFromText(text, library, &err);
}

void App::storeLibrary() {
    if (!platform) return;
    std::string p = joinPath(platform->appDataDir(), "library.json");
    FILE *f = std::fopen(p.c_str(), "wb");
    if (!f) {
        setToast("Не удалось записать библиотеку");
        return;
    }
    std::string text = libraryToText(library);
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

void App::saveSelectionToLibrary() {
    if (sel.empty()) {
        setToast("Сначала выдели схему целиком");
        return;
    }
    prompt.open = true;
    prompt.action = 1;
    prompt.title = "Название в библиотеке";
    prompt.value = circ.name;
    modal = Modal::Text;
}

void App::insertFromLibrary(int index) {
    if (index < 0 || index >= (int)library.size()) return;
    insertCircuit(library[(size_t)index].circ);
    setToast("Вставлено из библиотеки: " + library[(size_t)index].name);
    modal = Modal::None;
}

// ------------------------------------------------------------------ helpers
static bool rectIntersects(Recti a, Recti b) {
    return !(a.x + a.w < b.x || b.x + b.w < a.x || a.y + a.h < b.y || b.y + b.h < a.y);
}
static Recti rectFromPoints(Vec2i a, Vec2i b) {
    Recti r;
    r.x = std::min(a.x, b.x);
    r.y = std::min(a.y, b.y);
    r.w = std::abs(a.x - b.x);
    r.h = std::abs(a.y - b.y);
    return r;
}

// ------------------------------------------------------------------ input
void App::mouseDown(int x, int y, int button, Mods m) {
    mouseX = x;
    mouseY = y;
    mouseBtn = button;
    movedSinceDown = false;
    dragStartScreen = {x, y};
    dragCurScreen = {x, y};

    // modals first
    if (modal != Modal::None) {
        if (modal == Modal::Text) {
            Recti ok = textOkRect();
            Recti cancel = textCancelRect();
            if (ok.contains({x, y})) {
                std::string val = prompt.value;
                int act = prompt.action;
                int target = infoCompId;
                modal = Modal::None;
                prompt.open = false;
                if (act == 1) {
                    std::vector<int> ids(sel.begin(), sel.end());
                    Circuit sub = extract(circ, ids);
                    if (val.empty()) val = "Схема";
                    library.push_back({val, sub});
                    storeLibrary();
                    setToast("В библиотеке: " + val);
                } else if (act == 2) {
                    Component *c = circ.find(target);
                    if (c) {
                        c->text = val;
                        pushUndo();
                    }
                } else if (act == 3) {
                    circ.name = val;
                    pushUndo();
                }
            } else if (cancel.contains({x, y})) {
                modal = Modal::None;
                prompt.open = false;
            }
            return;
        }
        if (modal == Modal::Library) {
            if (libCloseRect().contains({x, y})) {
                modal = Modal::None;
                return;
            }
            Recti saveBtn = libSaveRect();
            if (saveBtn.contains({x, y})) {
                saveSelectionToLibrary();
                return;
            }
            Recti list = libListRect();
            int rowH = 42;
            for (size_t i = 0; i < library.size(); ++i) {
                int yy = list.y + 8 - libScroll + (int)i * rowH;
                Recti row = {list.x + 8, yy, list.w - 16, rowH - 6};
                if (row.y + row.h < list.y || row.y > list.y + list.h) continue;
                if (row.contains({x, y})) {
                    Recti del = {row.x + row.w - 40, row.y + 5, 32, row.h - 10};
                    if (del.contains({x, y})) {
                        library.erase(library.begin() + (long)i);
                        storeLibrary();
                        setToast("Удалено из библиотеки");
                    } else {
                        insertFromLibrary((int)i);
                    }
                    return;
                }
            }
            return;
        }
        if (modal == Modal::Help) {
            if (helpScroll >= 0) modal = Modal::None;
            return;
        }
    }

    if (menuOpen) {
        if (menuRect.contains({x, y})) {
            int idx = (y - menuRect.y - 8) / 28;
            if (idx >= 0 && idx < (int)menuItems.size() && (menuEnabled.empty() || menuEnabled[(size_t)idx])) {
                int act = menuItems[(size_t)idx].second;
                menuOpen = false;
                applyMenu(act);
            }
            return;
        }
        menuOpen = false;
    }

    if (rToolbar.contains({x, y})) {
        for (auto &b : toolbarButtons()) {
            if (!b.r.contains({x, y}) || !b.enabled) continue;
            switch (b.id) {
                case 1: newSheet(); break;
                case 2: openSheet(); break;
                case 3: saveSheet(m.shift); break;
                case 4: doUndo(); break;
                case 5: doRedo(); break;
                case 6: toggleSim(); break;
                case 7: singleStep(); break;
                case 8: resetSim(); break;
                case 9: {
                    menuItems.clear();
                    menuEnabled.clear();
                    for (size_t i = 0; i < templates.size(); ++i) {
                        menuItems.push_back({templates[i].first, MA_Template + (int)i});
                        menuEnabled.push_back(1);
                    }
                    menuOpen = true;
                    menuRect = {b.r.x, b.r.y + b.r.h + 4, 300, (int)menuItems.size() * 28 + 16};
                    if (menuRect.x + menuRect.w > W) menuRect.x = W - menuRect.w - 8;
                    menuAt = {menuRect.x, menuRect.y};
                    break;
                }
                case 10: modal = Modal::Library; libScroll = 0; break;
                case 11: themeIdx = 1 - themeIdx; break;
                case 12: zoomBy(0.85f, {rCanvas.x + rCanvas.w / 2, rCanvas.y + rCanvas.h / 2}); break;
                case 13: cam.zoom = 1.0f; break;
                case 14: zoomBy(1.18f, {rCanvas.x + rCanvas.w / 2, rCanvas.y + rCanvas.h / 2}); break;
                case 15: fitView(); break;
                case 16: modal = Modal::Help; helpScroll = 0; break;
                default: break;
            }
            return;
        }
        return;
    }

    if (rPalette.contains({x, y})) {
        for (auto &p : paletteRects()) {
            if (p.second >= 0 && p.first.contains({x, y})) {
                placeType = (CT)p.second;
                placing = true;
                setToast("Клик по полю ставит компонент. Esc — выход");
                return;
            }
        }
        return;
    }

    if (rBottom.contains({x, y})) {
        if (bottomButtonRect().contains({x, y})) {
            infoOpen = !infoOpen;
            layout();
        }
        return;
    }
    if (rInfo.contains({x, y})) return;
    if (!rCanvas.contains({x, y})) return;

    Vec2i wp = cam.toWorld({x, y});

    if (placing && button == 1) {
        Component comp;
        comp.type = placeType;
        comp.pos = snapToGrid(wp);
        if (placeType == CT::Label) comp.text = "Надпись";
        int id = circ.addComponent(comp);
        sel.clear();
        sel.insert(id);
        sim.rebuild(circ);
        pushUndo();
        justPlaced = true;
        return;
    }

    if (button == 3) {
        dragMode = 4;
        panStartScreen = {x, y};
        return;
    }

    if (button == 2) {
        int cid = componentAtPoint(circ, wp);
        if (cid > 0) {
            if (sel.find(cid) == sel.end()) {
                sel.clear();
                sel.insert(cid);
            }
        } else {
            WireHit wh = wireAtPoint(circ, wp, 7);
            if (wh.wire > 0) {
                if (sel.find(wh.wire) == sel.end()) {
                    sel.clear();
                    sel.insert(wh.wire);
                }
            } else {
                sel.clear();
            }
        }
        openContextMenu(x, y);
        return;
    }

    // start drawing a wire from a pin
    PinAddr pa = pinAtPoint(circ, wp, (int)std::max(7.f, 10.f / cam.zoom));
    if (pa.valid()) {
        dragMode = 2;
        wireFrom = pa;
        Component *c = &circ.comps[(size_t)pa.comp];
        Layout L = layoutOf(c->type, c->pos, c->varIn);
        dragStartWorld = pa.out ? L.outPins[(size_t)pa.pin] : L.inPins[(size_t)pa.pin];
        dragCurWorld = wp;
        return;
    }

    // drag an existing wire end
    {
        int bestW = -1, bestEnd = 0;
        float bestD = 10.f / cam.zoom + 4.f;
        for (auto &w : circ.wires) {
            if (w.pts.size() < 2) continue;
            for (int e = 0; e < 2; ++e) {
                Vec2i p = e == 0 ? w.pts.front() : w.pts.back();
                float d = std::sqrt((float)((p.x - wp.x) * (p.x - wp.x) + (p.y - wp.y) * (p.y - wp.y)));
                if (d < bestD) {
                    bestD = d;
                    bestW = w.id;
                    bestEnd = e;
                }
            }
        }
        if (bestW > 0) {
            dragMode = 5;
            dragWireId = bestW;
            dragWireEnd = bestEnd;
            Wire *w = circ.findWire(bestW);
            if (w) dragStartWorld = (bestEnd == 0) ? w->pts.front() : w->pts.back();
            sel.clear();
            sel.insert(bestW);
            return;
        }
    }

    int cid = componentAtPoint(circ, wp);
    if (cid > 0) {
        if (m.shift) {
            if (sel.find(cid) != sel.end()) sel.erase(cid);
            else sel.insert(cid);
        } else if (sel.find(cid) == sel.end()) {
            sel.clear();
            sel.insert(cid);
        }
        Component *comp = circ.find(cid);
        if (comp && comp->type == CT::Button) {
            comp->val = 1;
            return;
        }
        dragMode = 1;
        dragStartWorld = wp;
        dragComps.clear();
        dragWires.clear();
        for (int id : sel) {
            Component *c = circ.find(id);
            if (c) dragComps.push_back({id, c->pos});
            Wire *w = circ.findWire(id);
            if (w) dragWires.push_back({id, w->pts});
        }
        return;
    }

    WireHit wh = wireAtPoint(circ, wp, 7);
    if (wh.wire > 0) {
        if (m.shift) {
            if (sel.find(wh.wire) != sel.end()) sel.erase(wh.wire);
            else sel.insert(wh.wire);
        } else if (sel.find(wh.wire) == sel.end()) {
            sel.clear();
            sel.insert(wh.wire);
        }
        dragMode = 1;
        dragStartWorld = wp;
        dragComps.clear();
        dragWires.clear();
        if (Wire *w = circ.findWire(wh.wire)) dragWires.push_back({wh.wire, w->pts});
        return;
    }

    if (!m.shift) sel.clear();
    dragMode = 3;
    dragStartWorld = wp;
    dragCurWorld = wp;
}

void App::mouseMove(int x, int y, Mods m) {
    mouseX = x;
    mouseY = y;

    if (dragMode == 4) {
        cam.px += (float)(x - panStartScreen.x);
        cam.py += (float)(y - panStartScreen.y);
        panStartScreen = {x, y};
        return;
    }
    if (std::abs(x - dragStartScreen.x) > 3 || std::abs(y - dragStartScreen.y) > 3) movedSinceDown = true;

    if (dragMode == 2) {
        dragCurWorld = cam.toWorld({x, y});
        return;
    }
    if (dragMode == 1) {
        Vec2i cur = cam.toWorld({x, y});
        int dx = (int)std::lround((cur.x - dragStartWorld.x) / (float)GRID) * GRID;
        int dy = (int)std::lround((cur.y - dragStartWorld.y) / (float)GRID) * GRID;
        for (auto &dc : dragComps) {
            if (Component *c = circ.find(dc.first)) c->pos = {dc.second.x + dx, dc.second.y + dy};
        }
        for (auto &dw : dragWires) {
            Wire *w = circ.findWire(dw.first);
            if (!w) continue;
            w->pts = dw.second;
            for (auto &p : w->pts) { p.x += dx; p.y += dy; }
        }
        if (movedSinceDown) sim.rebuild(circ);
        return;
    }
    if (dragMode == 3) {
        dragCurWorld = cam.toWorld({x, y});
        return;
    }
    if (dragMode == 5) {
        Wire *w = circ.findWire(dragWireId);
        if (w) {
            Vec2i cur = cam.toWorld({x, y});
            Vec2i origin = cam.toWorld(dragStartScreen);
            Vec2i want = {dragStartWorld.x + (cur.x - origin.x), dragStartWorld.y + (cur.y - origin.y)};
            Vec2i target = snapToGrid(want);
            PinAddr snap = pinAtPoint(circ, target, 8);
            if (snap.valid()) {
                Component *c = &circ.comps[(size_t)snap.comp];
                Layout L = layoutOf(c->type, c->pos, c->varIn);
                target = snap.out ? L.outPins[(size_t)snap.pin] : L.inPins[(size_t)snap.pin];
            }
            if (dragWireEnd == 0) w->pts.front() = target;
            else w->pts.back() = target;
            sim.rebuild(circ);
        }
        return;
    }

    Vec2i wp = cam.toWorld({x, y});
    hoverComp = rCanvas.contains({x, y}) ? componentAtPoint(circ, wp) : -1;
    hoveredToolbar = -1;
    for (auto &b : toolbarButtons())
        if (b.r.contains({x, y})) hoveredToolbar = b.id;
    hoveredPalette = -1;
    for (auto &p : paletteRects())
        if (p.second >= 0 && p.first.contains({x, y})) hoveredPalette = p.second;
    if (menuOpen) {
        menuHover = (y - menuRect.y - 8) / 28;
        if (menuHover < 0 || menuHover >= (int)menuItems.size()) menuHover = -1;
    }
    (void)m;
}

void App::mouseUp(int x, int y, int button, Mods m) {
    Vec2i wp = cam.toWorld({x, y});
    if (justPlaced) {
        justPlaced = false;
        dragMode = 0;
        return;
    }

    if (dragMode == 2) {
        Vec2i from = dragStartWorld;
        PinAddr target = pinAtPoint(circ, wp, (int)std::max(7.f, 10.f / cam.zoom));
        bool ok = false;
        Vec2i to = wp;
        if (target.valid() &&
            !(target.comp == wireFrom.comp && target.pin == wireFrom.pin && target.out == wireFrom.out)) {
            Component *c = &circ.comps[(size_t)target.comp];
            Layout L = layoutOf(c->type, c->pos, c->varIn);
            to = target.out ? L.outPins[(size_t)target.pin] : L.inPins[(size_t)target.pin];
            ok = true;
        } else {
            WireHit wh = wireAtPoint(circ, wp, 8);
            if (wh.wire > 0) {
                Wire *w = circ.findWire(wh.wire);
                if (w && wh.seg + 1 < (int)w->pts.size()) {
                    Vec2i a = w->pts[(size_t)wh.seg], b = w->pts[(size_t)wh.seg + 1];
                    if (a.x == b.x) to = {a.x, std::min(std::max(std::min(a.y, b.y), wp.y), std::max(a.y, b.y))};
                    else to = {std::min(std::max(std::min(a.x, b.x), wp.x), std::max(a.x, b.x)), a.y};
                    ok = true;
                }
            }
        }
        if (ok && movedSinceDown) {
            circ.addWire(routeWire(from, to));
            sim.rebuild(circ);
            pushUndo();
        }
        dragMode = 0;
        return;
    }
    if (dragMode == 1) {
        dragMode = 0;
        if (movedSinceDown) pushUndo();
        else if (button == 1 && rCanvas.contains({x, y})) canvasClick(m);
        return;
    }
    if (dragMode == 3) {
        Recti box = rectFromPoints(dragStartWorld, wp);
        if (box.w > 4 || box.h > 4) {
            if (!m.shift) sel.clear();
            for (auto &c : circ.comps) {
                Layout L = layoutOf(c.type, c.pos, c.varIn);
                if (rectIntersects(L.body, box)) sel.insert(c.id);
            }
            for (auto &w : circ.wires) {
                bool all = !w.pts.empty();
                for (auto &p : w.pts)
                    if (!box.contains(p)) all = false;
                if (all) sel.insert(w.id);
            }
        }
        dragMode = 0;
        return;
    }
    if (dragMode == 5) {
        if (movedSinceDown) pushUndo();
        dragMode = 0;
        return;
    }
    if (dragMode == 4) {
        dragMode = 0;
        return;
    }

    if (button == 1 && !movedSinceDown && rCanvas.contains({x, y})) canvasClick(m);
    (void)m;
}

void App::wheel(int x, int y, int delta, Mods m) {
    (void)m;
    if (modal == Modal::Library) {
        libScroll = std::max(0, libScroll - delta * 44);
        return;
    }
    if (modal == Modal::Help) {
        helpScroll = std::max(0, helpScroll - delta * 44);
        return;
    }
    if (modal != Modal::None) return;

    if (rPalette.contains({x, y})) {
        int total = paletteContentHeight();
        int maxS = std::max(0, total - rPalette.h + 10);
        paletteScroll = std::max(0, std::min(maxS, paletteScroll - delta * 52));
        return;
    }
    if (rInfo.contains({x, y})) {
        infoScroll = std::max(0, std::min(4000, infoScroll - delta * 52));
        return;
    }
    if (!rCanvas.contains({x, y})) return;
    zoomBy(delta > 0 ? 1.12f : 0.894f, {x, y});
}

void App::keyDown(Key k, Mods m) {
    if (k == Key::Esc) {
        if (modal != Modal::None) {
            modal = Modal::None;
            prompt.open = false;
            return;
        }
        if (menuOpen) {
            menuOpen = false;
            return;
        }
        if (placing) {
            placing = false;
            setToast("Размещение отменено");
            return;
        }
        if (dragMode != 0) {
            dragMode = 0;
            return;
        }
        sel.clear();
        return;
    }
    if (modal == Modal::Text) {
        if (k == Key::Enter) {
            Recti ok = textOkRect();
            mouseDown(ok.x + ok.w / 2, ok.y + ok.h / 2, 1, m);
            return;
        }
        if (k == Key::Backspace) {
            if (!prompt.value.empty()) {
                size_t i = prompt.value.size();
                while (i > 0 && ((unsigned char)prompt.value[i - 1] & 0xC0) == 0x80) --i;
                if (i > 0) --i;
                prompt.value.erase(i);
            }
            return;
        }
        return;
    }
    if (k == Key::Delete) {
        deleteSel();
        return;
    }
    if (k == Key::Left || k == Key::Right || k == Key::Up || k == Key::Down) {
        int dx = (k == Key::Left) ? -GRID : (k == Key::Right ? GRID : 0);
        int dy = (k == Key::Up) ? -GRID : (k == Key::Down ? GRID : 0);
        if (!sel.empty()) {
            for (int id : sel) {
                if (Component *c = circ.find(id)) { c->pos.x += dx; c->pos.y += dy; }
                if (Wire *w = circ.findWire(id))
                    for (auto &p : w->pts) { p.x += dx; p.y += dy; }
            }
            sim.rebuild(circ);
            pushUndo();
        }
        return;
    }
    (void)m;
}

void App::shortcut(int ch, Mods m) {
    if (modal == Modal::Text) return;
    if (ch >= 'A' && ch <= 'Z') ch = ch - 'A' + 'a';
    if (m.ctrl) {
        switch (ch) {
            case 'n': newSheet(); break;
            case 'o': openSheet(); break;
            case 's': saveSheet(m.shift); break;
            case 'z': m.shift ? doRedo() : doUndo(); break;
            case 'y': doRedo(); break;
            case 'c': copySel(); break;
            case 'x': cutSel(); break;
            case 'v': pasteClip(); break;
            case 'd': duplicateSel(); break;
            case 'a': selectAll(); break;
            case 'i':
                infoOpen = !infoOpen;
                layout();
                break;
            case 'l':
                modal = Modal::Library;
                libScroll = 0;
                break;
            case 'h':
                modal = Modal::Help;
                helpScroll = 0;
                break;
            case 't': themeIdx = 1 - themeIdx; break;
            case 'e':
                if (Component *c = selSingle()) {
                    infoCompId = c->id;
                    prompt.open = true;
                    prompt.action = 2;
                    prompt.title = "Текст надписи";
                    prompt.value = c->text;
                    modal = Modal::Text;
                }
                break;
            default: break;
        }
        return;
    }
    switch (ch) {
        case ' ': toggleSim(); break;
        case 's': singleStep(); break;
        case 'f': fitView(); break;
        case 'r': resetSim(); break;
        case 'i':
            infoOpen = !infoOpen;
            layout();
            break;
        case '+':
        case '=':
            zoomBy(1.15f, {rCanvas.x + rCanvas.w / 2, rCanvas.y + rCanvas.h / 2});
            break;
        case '-':
            zoomBy(0.87f, {rCanvas.x + rCanvas.w / 2, rCanvas.y + rCanvas.h / 2});
            break;
        case '0': cam.zoom = 1.0f; break;
        default: break;
    }
}

void App::keyChar(unsigned cp) {
    if (modal == Modal::Text) {
        if (cp >= 32 && cp != 127) appendUtf8(prompt.value, cp);
        if (prompt.value.size() > 240) {
            while (prompt.value.size() > 240) prompt.value.pop_back();
        }
    }
}

void App::canvasClick(Mods m) {
    (void)m;
    Vec2i wp = cam.toWorld({mouseX, mouseY});
    int cid = componentAtPoint(circ, wp);
    if (cid > 0) {
        infoCompId = cid;
        Component *c = circ.find(cid);
        if (!c) return;
        if (c->type == CT::Toggle || c->type == CT::Const) {
            c->val = c->val ? 0 : 1;
            pushUndo();
        } else if (c->type == CT::Button) {
            c->val = 0;
        }
    }
}

void App::openContextMenu(int x, int y) {
    menuItems.clear();
    menuEnabled.clear();
    bool hasSel = !sel.empty();
    Component *single = selSingle();
    auto add = [&](const char *label, int action, bool en = true) {
        menuItems.push_back({label, action});
        menuEnabled.push_back(en ? 1 : 0);
    };
    add("Дублировать        Ctrl+D", MA_Duplicate, hasSel);
    add("Копировать         Ctrl+C", MA_Copy, hasSel);
    add("Вырезать           Ctrl+X", MA_Cut, hasSel);
    add("Вставить            Ctrl+V", MA_Paste, !(clipboard.comps.empty() && clipboard.wires.empty()));
    add("Удалить                Del", MA_Delete, hasSel);
    add("", MA_None, false);
    bool gate = single && spec(single->type).variadic;
    add("Добавить вход", MA_AddInput, gate && single->varIn < 4);
    add("Убрать вход", MA_RemoveInput, gate && single->varIn > 2);
    bool sw = single && (single->type == CT::Toggle || single->type == CT::Const);
    add("Переключить 0/1", MA_ToggleValue, sw);
    bool lbl = single && single->type == CT::Label;
    add("Изменить текст", MA_EditText, lbl);
    bool clk = single && single->type == CT::Clock;
    add("Период генератора", MA_ClockPeriod, clk);
    add("Инфо по компоненту", MA_Info, single != nullptr);
    add("Имя схемы…", MA_RenameSheet, true);

    menuOpen = true;
    menuRect = {x, y, 250, (int)menuItems.size() * 28 + 16};
    if (menuRect.x + menuRect.w > W) menuRect.x = W - menuRect.w - 8;
    if (menuRect.y + menuRect.h > H) menuRect.y = H - menuRect.h - 8;
    if (menuRect.x < 4) menuRect.x = 4;
    if (menuRect.y < 4) menuRect.y = 4;
    menuAt = {menuRect.x, menuRect.y};
}

void App::applyMenu(int action) {
    Component *single = selSingle();
    switch (action) {
        case MA_Duplicate: duplicateSel(); break;
        case MA_Copy: copySel(); break;
        case MA_Cut: cutSel(); break;
        case MA_Paste: pasteClip(); break;
        case MA_Delete: deleteSel(); break;
        case MA_Info:
            if (single) {
                infoCompId = single->id;
                infoOpen = true;
                layout();
            }
            break;
        case MA_AddInput:
            if (single && single->varIn < 4) {
                single->varIn++;
                single->inV.push_back(LZ);
                sim.rebuild(circ);
                pushUndo();
            }
            break;
        case MA_RemoveInput:
            if (single && single->varIn > 2) {
                single->varIn--;
                if (!single->inV.empty()) single->inV.pop_back();
                sim.rebuild(circ);
                pushUndo();
            }
            break;
        case MA_ToggleValue:
            if (single) {
                single->val = single->val ? 0 : 1;
                pushUndo();
            }
            break;
        case MA_EditText:
            if (single) {
                infoCompId = single->id;
                prompt.open = true;
                prompt.action = 2;
                prompt.title = "Текст надписи";
                prompt.value = single->text;
                modal = Modal::Text;
            }
            break;
        case MA_RenameSheet:
            prompt.open = true;
            prompt.action = 3;
            prompt.title = "Название схемы";
            prompt.value = circ.name;
            modal = Modal::Text;
            break;
        case MA_ClockPeriod:
            if (single) {
                single->period = single->period >= 8 ? 1 : single->period * 2;
                setToast("Полупериод генератора: " + std::to_string(single->period) + " шаг(ов)");
                pushUndo();
            }
            break;
        default:
            if (action >= MA_Template) insertTemplate(action - MA_Template);
            break;
    }
}

} // namespace ls
