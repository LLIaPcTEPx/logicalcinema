#include "core.h"
#include <map>
#include <cmath>

namespace ls {

// ------------------------------------------------------------------ catalog
static const Spec kSpecs[] = {
    {CT::Toggle, "toggle", "Переключатель", Cat::Input, 0, 1, false, "0/1", "",
     "Q", "Ручной вход. Один клик — состояние меняется на противоположное. Держит своё значение, пока его не переключат."},
    {CT::Button, "button", "Кнопка", Cat::Input, 0, 1, false, "BTN", "",
     "Q", "Пока кнопка зажата мышью — на выходе 1, отпустил — 0. Удобно для ручной подачи импульса."},
    {CT::Const, "const", "Константа", Cat::Input, 0, 1, false, "VCC", "",
     "Q", "Постоянный уровень. Правый клик по компоненту переключает 0 и 1. По сути это питание и земля в одном флаконе."},
    {CT::Clock, "clock", "Генератор", Cat::Input, 0, 1, false, "CLK", "",
     "CLK", "Тактовый генератор. Выдаёт меандр, период задаётся в свойствах (правый клик). Нужен для триггеров и счётчиков."},

    {CT::And, "and", "И (AND)", Cat::Gate, 2, 1, true, "&", "A,B,C,D", "Y",
     "Выход 1 только когда ВСЕ входы равны 1. Хочешь больше входов — правый клик по вентилю, «Добавить вход»."},
    {CT::Or, "or", "ИЛИ (OR)", Cat::Gate, 2, 1, true, "≥1", "A,B,C,D", "Y",
     "Выход 1, если хотя бы один вход равен 1. Число входов меняется от 2 до 4."},
    {CT::Not, "not", "НЕ (NOT)", Cat::Gate, 1, 1, false, "¬", "A", "Y",
     "Инвертор. Выход всегда противоположен входу: 1 → 0, 0 → 1."},
    {CT::Nand, "nand", "И-НЕ (NAND)", Cat::Gate, 2, 1, true, "⊼", "A,B,C,D", "Y",
     "Инвертированное И. Выход 0 только когда все входы 1. Базовый кирпич всей цифровой логики."},
    {CT::Nor, "nor", "ИЛИ-НЕ (NOR)", Cat::Gate, 2, 1, true, "⊽", "A,B,C,D", "Y",
     "Инвертированное ИЛИ. Выход 1 только когда все входы 0."},
    {CT::Xor, "xor", "Исключающее ИЛИ (XOR)", Cat::Gate, 2, 1, true, "⊕", "A,B,C,D", "Y",
     "Выход 1, когда единиц на входах нечётное число. Основа сумматоров."},
    {CT::Xnor, "xnor", "Исключающее ИЛИ-НЕ (XNOR)", Cat::Gate, 2, 1, true, "⊙", "A,B,C,D", "Y",
     "Обратный XOR: выход 1, когда единиц чётное число. По сути сравнение на равенство."},
    {CT::Buffer, "buffer", "Повторитель", Cat::Gate, 1, 1, false, "1", "A", "Y",
     "Просто передаёт сигнал дальше, но развязывает цепи: вход не тянет за собой соседей по линии."},
    {CT::TriState, "tristate", "Тристэйт-буфер", Cat::Gate, 2, 1, false, "Z", "A,EN", "Y",
     "Пропускает A на выход, только когда EN=1. Иначе уходит в высокий импеданс (Z) и не мешает другим драйверам на линии."},

    {CT::SrNor, "srnor", "RS-защёлка (NOR)", Cat::Memory, 2, 2, false, "RS", "S,R", "Q,!Q",
     "Ячейка памяти на двух элементах ИЛИ-НЕ. S=1 ставит единицу, R=1 сбрасывает. S=R=1 запрещён — состояние ломается."},
    {CT::SrNand, "srnand", "RS-защёлка (NAND)", Cat::Memory, 2, 2, false, "RS", "S,R", "Q,!Q",
     "Ячейка памяти на элементах И-НЕ. Здесь входы инвертированы: S=0 ставит, R=0 сбрасывает, S=R=0 запрещено."},
    {CT::DLatch, "dlatch", "D-защёлка", Cat::Memory, 2, 2, false, "DL", "D,E", "Q,!Q",
     "Прозрачная защёлка. Пока E=1, выход повторяет D; когда E падает в 0, последнее значение запоминается."},
    {CT::DFF, "dff", "D-триггер", Cat::Memory, 2, 2, false, "DFF", "D,C", "Q,!Q",
     "Запоминает D по фронту C (переход 0 → 1). Обычный тактируемый триггер, из него собирают регистры и счётчики."},
    {CT::JkFF, "jkff", "JK-триггер", Cat::Memory, 3, 2, false, "JK", "J,K,C", "Q,!Q",
     "Универсальный триггер. J=1 ставит, K=1 сбрасывает, J=K=1 переключает на каждом фронте такта."},
    {CT::TFF, "tff", "T-триггер", Cat::Memory, 2, 2, false, "T", "T,C", "Q,!Q",
     "Тумблер по такту: при T=1 выход меняется на противоположный на каждом фронте C. Делитель частоты на два."},
    {CT::Counter4, "counter4", "Счётчик 4 бита", Cat::Memory, 2, 4, false, "CNT", "C,RST", "Q0,Q1,Q2,Q3",
     "Считает фронты на C: 0,1,2,...15 и снова с нуля. RST=1 сбрасывает в 0. Выход разложен на четыре бита."},

    {CT::Mux2, "mux2", "Мультиплексор 2→1", Cat::Block, 3, 1, false, "MUX", "A,B,S", "Y",
     "Выбирает один из двух входов: S=0 — на выход идёт A, S=1 — B."},
    {CT::Demux2, "demux2", "Демультиплексор 1→2", Cat::Block, 2, 2, false, "DMX", "D,S", "Y0,Y1",
     "Разводит вход D на один из двух выходов по адресу S."},
    {CT::Dec2to4, "dec24", "Дешифратор 2→4", Cat::Block, 2, 4, false, "DC", "A,B", "Y0,Y1,Y2,Y3",
     "Включает ровно один выход по номеру, собранному из A и B. Адрес 0 → Y0, адрес 3 → Y3."},
    {CT::HalfAdder, "halfadder", "Полусумматор", Cat::Block, 2, 2, false, "+", "A,B", "S,C",
     "Складывает два бита: S — сумма по модулю 2, C — перенос в старший разряд."},
    {CT::FullAdder, "fulladder", "Полный сумматор", Cat::Block, 3, 2, false, "+C", "A,B,Cin", "S,Cout",
     "Складывает три бита с учётом переноса на входе. Из таких собирается многоразрядный сумматор."},
    {CT::Cmp1, "cmp1", "Компаратор", Cat::Block, 2, 3, false, "=", "A,B", "EQ,GT,LT",
     "Сравнивает два бита и поднимает один из трёх выходов: равно, больше, меньше."},

    {CT::Led, "led", "Светодиод", Cat::Display, 1, 0, false, "LED", "A", "",
     "Простейший индикатор. Горит при 1, тухнет при 0, мигает оранжевым при конфликте на линии."},
    {CT::Seg7, "seg7", "Семисегментный индикатор", Cat::Display, 8, 0, false, "8", "a,b,c,d,e,f,g,dp", "",
     "Классический семисегментный дисплей. Каждый сегмент — отдельный вход. Чтобы показывать цифры, ставь рядом дешифратор."},
    {CT::Hex, "hex", "Hex-индикатор 4 бита", Cat::Display, 4, 0, false, "HEX", "D0,D1,D2,D3", "",
     "Дисплей со встроенным дешифратором. На вход четыре бита — на экране цифра от 0 до F."},
    {CT::Probe, "probe", "Зонд", Cat::Other, 1, 0, false, "P", "A", "",
     "Показывает логическое состояние линии: 0, 1, X (конфликт) или Z (обрыв). Незаменим при отладке."},
    {CT::Label, "label", "Надпись", Cat::Other, 0, 0, false, "T", "", "",
     "Текстовая пометка на схеме. Правый клик — «Изменить текст», Ctrl+E — тоже."},
    {CT::Dec7, "dec7", "Дешифратор 7 сегментов", Cat::Block, 4, 7, false, "BCD", "D0,D1,D2,D3", "a,b,c,d,e,f,g",
     "Принимает двоичный код 0..9 и зажигает нужные сегменты. Ставь его перед семисегментным индикатором."},
};

const Spec &spec(CT t) {
    int i = static_cast<int>(t);
    static const Spec dummy{CT::Label, "label", "?", Cat::None, 0, 0, false, "", "", "", ""};
    if (i < 0 || i >= static_cast<int>(CT::Count)) return dummy;
    return kSpecs[i];
}

const Spec *specById(const char *id) {
    if (!id) return nullptr;
    for (int i = 0; i < static_cast<int>(CT::Count); ++i)
        if (std::string(kSpecs[i].id) == id) return &kSpecs[i];
    return nullptr;
}

int pinCountIn(CT t, int varIn) {
    const Spec &s = spec(t);
    if (s.variadic) return std::max(2, std::min(4, varIn));
    return s.pinsIn;
}
int pinCountOut(CT t) { return spec(t).pinsOut; }

const char *categoryName(Cat c) {
    switch (c) {
        case Cat::Input: return "Входы";
        case Cat::Gate: return "Вентили";
        case Cat::Memory: return "Память и триггеры";
        case Cat::Block: return "Блоки";
        case Cat::Display: return "Индикация";
        case Cat::Other: return "Разное";
        default: return "";
    }
}
Cat categoryOf(CT t) { return spec(t).cat; }

// ------------------------------------------------------------------ layout
static Layout fixedBox(Vec2i pos, int w, int h, int nIn, int nOut, int inY0, int inStep, int outY0, int outStep) {
    Layout L;
    L.body = {pos.x, pos.y, w, h};
    for (int i = 0; i < nIn; ++i) L.inPins.push_back({pos.x, pos.y + inY0 + i * inStep});
    for (int i = 0; i < nOut; ++i) L.outPins.push_back({pos.x + w, pos.y + outY0 + i * outStep});
    return L;
}

Layout layoutOf(CT t, Vec2i pos, int varIn) {
    int nIn = pinCountIn(t, varIn), nOut = pinCountOut(t);
    switch (t) {
        case CT::Not:
        case CT::Buffer:
            return fixedBox(pos, 48, 48, 1, 1, 24, 0, 24, 0);
        case CT::TriState:
            return fixedBox(pos, 48, 48, 2, 1, 16, 16, 24, 0);
        case CT::Toggle:
        case CT::Button:
        case CT::Const:
        case CT::Clock:
            return fixedBox(pos, 48, 32, 0, 1, 0, 0, 16, 0);
        case CT::Led:
        case CT::Probe:
            return fixedBox(pos, 40, 32, 1, 0, 16, 0, 0, 0);
        case CT::And: case CT::Or: case CT::Nand: case CT::Nor: case CT::Xor: case CT::Xnor:
            return fixedBox(pos, 48, 16 * (nIn + 1), nIn, 1, 16, 16, 8 * (nIn + 1), 0);
        case CT::SrNor:
        case CT::SrNand:
        case CT::DLatch:
        case CT::DFF:
        case CT::TFF:
            return fixedBox(pos, 64, 48, 2, 2, 16, 16, 16, 16);
        case CT::JkFF:
            return fixedBox(pos, 64, 64, 3, 2, 16, 16, 16, 16);
        case CT::Counter4:
            return fixedBox(pos, 80, 80, 2, 4, 16, 16, 16, 16);
        case CT::Mux2:
            return fixedBox(pos, 48, 64, 3, 1, 16, 16, 32, 0);
        case CT::Demux2:
            return fixedBox(pos, 48, 64, 2, 2, 16, 32, 16, 32);
        case CT::Dec2to4:
            return fixedBox(pos, 48, 80, 2, 4, 16, 16, 16, 16);
        case CT::HalfAdder:
            return fixedBox(pos, 48, 48, 2, 2, 16, 16, 16, 16);
        case CT::FullAdder:
            return fixedBox(pos, 48, 64, 3, 2, 16, 16, 32, 32);
        case CT::Cmp1:
            return fixedBox(pos, 48, 64, 2, 3, 16, 16, 16, 16);
        case CT::Seg7:
            return fixedBox(pos, 64, 144, 8, 0, 16, 16, 0, 0);
        case CT::Dec7:
            return fixedBox(pos, 64, 128, 4, 7, 16, 16, 16, 16);
        case CT::Hex:
            return fixedBox(pos, 64, 80, 4, 0, 16, 16, 0, 0);
        case CT::Label: {
            Layout L;
            L.body = {pos.x, pos.y, 96, 16};
            return L;
        }
        default: {
            Layout L;
            L.body = {pos.x, pos.y, 48, 48};
            (void)nOut;
            return L;
        }
    }
}

// ------------------------------------------------------------------ circuit
Component *Circuit::find(int id) {
    for (auto &c : comps)
        if (c.id == id) return &c;
    return nullptr;
}
const Component *Circuit::find(int id) const {
    for (auto &c : comps)
        if (c.id == id) return &c;
    return nullptr;
}
Wire *Circuit::findWire(int id) {
    for (auto &w : wires)
        if (w.id == id) return &w;
    return nullptr;
}
int Circuit::addComponent(const Component &c) {
    Component copy = c;
    copy.id = nextId++;
    copy.inV.assign(pinCountIn(copy.type, copy.varIn), 3);
    copy.outV.assign(pinCountOut(copy.type), 3);
    comps.push_back(copy);
    return copy.id;
}
int Circuit::addWire(const std::vector<Vec2i> &pts) {
    if (pts.size() < 2) return 0;
    Wire w;
    w.id = nextId++;
    w.pts = pts;
    wires.push_back(w);
    return w.id;
}
void Circuit::remove(std::vector<int> ids) {
    comps.erase(std::remove_if(comps.begin(), comps.end(),
                               [&](const Component &c) { return std::find(ids.begin(), ids.end(), c.id) != ids.end(); }),
                comps.end());
    wires.erase(std::remove_if(wires.begin(), wires.end(),
                               [&](const Wire &w) { return std::find(ids.begin(), ids.end(), w.id) != ids.end(); }),
                wires.end());
}
std::vector<int> Circuit::idsOfAll() const {
    std::vector<int> r;
    for (auto &c : comps) r.push_back(c.id);
    for (auto &w : wires) r.push_back(w.id);
    return r;
}
Recti Circuit::bounds() const {
    if (comps.empty() && wires.empty()) return {0, 0, GRID * 20, GRID * 12};
    int minx = 1 << 30, miny = 1 << 30, maxx = -(1 << 30), maxy = -(1 << 30);
    for (auto &c : comps) {
        Layout L = layoutOf(c.type, c.pos, c.varIn);
        minx = std::min(minx, L.body.x);
        miny = std::min(miny, L.body.y);
        maxx = std::max(maxx, L.body.x + L.body.w);
        maxy = std::max(maxy, L.body.y + L.body.h);
    }
    for (auto &w : wires)
        for (auto &p : w.pts) {
            minx = std::min(minx, p.x);
            miny = std::min(miny, p.y);
            maxx = std::max(maxx, p.x);
            maxy = std::max(maxy, p.y);
        }
    return {minx, miny, maxx - minx, maxy - miny};
}
void Circuit::syncRuntime() {
    for (auto &c : comps) {
        size_t ni = (size_t)pinCountIn(c.type, c.varIn), no = (size_t)pinCountOut(c.type);
        if (c.inV.size() != ni) c.inV.assign(ni, 3);
        if (c.outV.size() != no) c.outV.assign(no, 3);
    }
}

// ------------------------------------------------------------------ nets
static int findRoot(std::vector<int> &p, int a) {
    while (p[a] != a) {
        p[a] = p[p[a]];
        a = p[a];
    }
    return a;
}
static void unite(std::vector<int> &p, int a, int b) {
    a = findRoot(p, a);
    b = findRoot(p, b);
    if (a != b) p[a] = b;
}

static bool onSegment(Vec2i p, Vec2i a, Vec2i b) {
    if (a.x == b.x) {
        if (p.x != a.x) return false;
        return p.y >= std::min(a.y, b.y) && p.y <= std::max(a.y, b.y);
    }
    if (a.y == b.y) {
        if (p.y != a.y) return false;
        return p.x >= std::min(a.x, b.x) && p.x <= std::max(a.x, b.x);
    }
    // diagonal fallback (shouldn't happen, wires are orthogonal)
    double dx = b.x - a.x, dy = b.y - a.y;
    double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy);
    if (t < 0 || t > 1) return false;
    double px = a.x + t * dx, py = a.y + t * dy;
    return std::abs(px - p.x) < 0.01 && std::abs(py - p.y) < 0.01;
}

void NetMap::build(const Circuit &c) {
    pinBase.assign(c.comps.size(), 0);
    netOfPin.clear();

    struct Pt {
        Vec2i p;
        int wire;   // wire index or -1
        int flat;   // flat pin index or -1
    };
    std::vector<Pt> pts;
    int f = 0;
    for (size_t i = 0; i < c.comps.size(); ++i) {
        pinBase[i] = f;
        Layout L = layoutOf(c.comps[i].type, c.comps[i].pos, c.comps[i].varIn);
        for (size_t k = 0; k < L.inPins.size(); ++k) pts.push_back({L.inPins[k], -1, f + (int)k});
        f += (int)L.inPins.size();
        for (size_t k = 0; k < L.outPins.size(); ++k) pts.push_back({L.outPins[k], -1, f + (int)k});
        f += (int)L.outPins.size();
    }
    const int nPins = f;
    netOfPin.assign(nPins, 0);

    std::vector<int> wireRep(c.wires.size(), -1);
    for (size_t wi = 0; wi < c.wires.size(); ++wi) {
        const auto &w = c.wires[wi];
        if (w.pts.size() < 2) continue;
        wireRep[wi] = (int)pts.size();
        pts.push_back({w.pts.front(), (int)wi, -1});
        pts.push_back({w.pts.back(), (int)wi, -1});
    }

    std::vector<int> dsu(pts.size());
    for (size_t i = 0; i < dsu.size(); ++i) dsu[i] = (int)i;

    // both ends of one wire are the same net
    for (size_t wi = 0; wi < c.wires.size(); ++wi)
        if (wireRep[wi] >= 0) unite(dsu, wireRep[wi], wireRep[wi] + 1);

    // coincident points belong together
    {
        std::map<std::pair<int, int>, int> byPos;
        for (size_t i = 0; i < pts.size(); ++i) {
            auto key = std::make_pair(pts[i].p.x, pts[i].p.y);
            auto it = byPos.find(key);
            if (it == byPos.end()) byPos[key] = (int)i;
            else unite(dsu, it->second, (int)i);
        }
    }

    // a point lying on another wire's segment taps that wire (T junction / pin on wire)
    for (size_t wi = 0; wi < c.wires.size(); ++wi) {
        if (wireRep[wi] < 0) continue;
        const auto &w = c.wires[wi];
        for (size_t s = 0; s + 1 < w.pts.size(); ++s) {
            Vec2i a = w.pts[s], b = w.pts[s + 1];
            for (size_t i = 0; i < pts.size(); ++i) {
                if (pts[i].wire == (int)wi) continue;
                if (onSegment(pts[i].p, a, b)) unite(dsu, (int)i, wireRep[wi]);
            }
        }
    }

    // compact net ids
    std::map<int, int> rootToNet;
    netCount = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        if (pts[i].flat < 0) continue;
        int r = findRoot(dsu, (int)i);
        auto it = rootToNet.find(r);
        if (it == rootToNet.end()) { it = rootToNet.insert({r, netCount++}).first; }
        netOfPin[pts[i].flat] = it->second;
    }
}

int flatPinIndex(const Circuit &c, int compIdx, bool out, int pin) {
    int f = 0;
    for (int i = 0; i < compIdx; ++i) {
        f += pinCountIn(c.comps[i].type, c.comps[i].varIn);
        f += pinCountOut(c.comps[i].type);
    }
    int inCount = pinCountIn(c.comps[compIdx].type, c.comps[compIdx].varIn);
    return out ? f + inCount + pin : f + pin;
}

PinAddr pinAtPoint(const Circuit &c, Vec2i pt, int radius) {
    PinAddr best;
    int bestD = radius * radius + 1;
    for (size_t i = 0; i < c.comps.size(); ++i) {
        Layout L = layoutOf(c.comps[i].type, c.comps[i].pos, c.comps[i].varIn);
        for (size_t k = 0; k < L.inPins.size(); ++k) {
            int dx = L.inPins[k].x - pt.x, dy = L.inPins[k].y - pt.y;
            int d = dx * dx + dy * dy;
            if (d < bestD) { bestD = d; best = {(int)i, false, (int)k}; }
        }
        for (size_t k = 0; k < L.outPins.size(); ++k) {
            int dx = L.outPins[k].x - pt.x, dy = L.outPins[k].y - pt.y;
            int d = dx * dx + dy * dy;
            if (d < bestD) { bestD = d; best = {(int)i, true, (int)k}; }
        }
    }
    return best;
}

static int distToSeg2(Vec2i p, Vec2i a, Vec2i b) {
    int dx = b.x - a.x, dy = b.y - a.y;
    int len2 = dx * dx + dy * dy;
    if (len2 == 0) {
        int ex = p.x - a.x, ey = p.y - a.y;
        return ex * ex + ey * ey;
    }
    int t = ((p.x - a.x) * dx + (p.y - a.y) * dy);
    double tt = (double)t / (double)len2;
    if (tt < 0) tt = 0;
    if (tt > 1) tt = 1;
    double cx = a.x + tt * dx, cy = a.y + tt * dy;
    double ex = p.x - cx, ey = p.y - cy;
    return (int)(ex * ex + ey * ey);
}

WireHit wireAtPoint(const Circuit &c, Vec2i pt, int radius) {
    WireHit h;
    int bestD = radius * radius + 1;
    for (size_t wi = 0; wi < c.wires.size(); ++wi) {
        const auto &w = c.wires[wi];
        for (size_t s = 0; s + 1 < w.pts.size(); ++s) {
            int d = distToSeg2(pt, w.pts[s], w.pts[s + 1]);
            if (d < bestD) { bestD = d; h.wire = w.id; h.seg = (int)s; }
        }
    }
    return h;
}

int componentAtPoint(const Circuit &c, Vec2i pt) {
    for (int i = (int)c.comps.size() - 1; i >= 0; --i) {
        Layout L = layoutOf(c.comps[i].type, c.comps[i].pos, c.comps[i].varIn);
        if (L.body.contains(pt)) return c.comps[i].id;
    }
    return -1;
}

Vec2i snapToGrid(Vec2i p) { return {(int)std::floor((double)p.x / GRID + 0.5) * GRID, (int)std::floor((double)p.y / GRID + 0.5) * GRID}; }

std::vector<Vec2i> routeWire(Vec2i a, Vec2i b) {
    std::vector<Vec2i> pts;
    pts.push_back(a);
    if (a == b) return pts;
    if (a.x == b.x || a.y == b.y) {
        pts.push_back(b);
        return pts;
    }
    int midX = ((a.x + b.x) / 2) / GRID * GRID;
    if (midX == a.x) midX += GRID;
    pts.push_back({midX, a.y});
    pts.push_back({midX, b.y});
    pts.push_back(b);
    return pts;
}

Circuit extract(const Circuit &src, const std::vector<int> &ids) {
    Circuit sub;
    sub.name = "Буфер обмена";
    std::vector<const Component *> picked;
    int minx = 1 << 30, miny = 1 << 30;
    for (auto &c : src.comps)
        if (std::find(ids.begin(), ids.end(), c.id) != ids.end()) {
            picked.push_back(&c);
            minx = std::min(minx, c.pos.x - GRID);
            miny = std::min(miny, c.pos.y - GRID);
        }
    if (picked.empty()) { minx = 0; miny = 0; }
    for (auto *c : picked) {
        Component copy = *c;
        copy.pos.x -= minx;
        copy.pos.y -= miny;
        copy.inV.clear();
        copy.outV.clear();
        sub.addComponent(copy);
    }
    for (auto &w : src.wires) {
        if (std::find(ids.begin(), ids.end(), w.id) == ids.end()) continue;
        std::vector<Vec2i> pts = w.pts;
        for (auto &p : pts) { p.x -= minx; p.y -= miny; }
        sub.addWire(pts);
    }
    return sub;
}

void pasteInto(Circuit &dst, const Circuit &sub, Vec2i at, std::vector<int> *newIds) {
    std::map<int, int> map;
    for (auto &c : sub.comps) {
        Component copy = c;
        copy.pos = {c.pos.x + at.x, c.pos.y + at.y};
        int id = dst.addComponent(copy);
        map[c.id] = id;
        if (newIds) newIds->push_back(id);
    }
    for (auto &w : sub.wires) {
        std::vector<Vec2i> pts = w.pts;
        for (auto &p : pts) { p.x += at.x; p.y += at.y; }
        int id = dst.addWire(pts);
        if (newIds) newIds->push_back(id);
    }
}

} // namespace ls
