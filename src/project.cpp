#include "project.h"
#include "json.h"
#include <fstream>
#include <sstream>

namespace ls {

// ------------------------------------------------------------------ circuit <-> json
static JValue circuitToJson(const Circuit &c) {
    JValue o = JValue::makeObj();
    o.set("name", JValue::makeStr(c.name));
    JValue arr = JValue::makeArr();
    for (auto &comp : c.comps) {
        JValue j = JValue::makeObj();
        j.set("id", JValue::makeNum(comp.id));
        j.set("type", JValue::makeStr(spec(comp.type).id));
        j.set("x", JValue::makeNum(comp.pos.x));
        j.set("y", JValue::makeNum(comp.pos.y));
        if (comp.varIn != 2) j.set("in", JValue::makeNum(comp.varIn));
        if (comp.val) j.set("val", JValue::makeNum(comp.val));
        if (comp.period != 2) j.set("period", JValue::makeNum(comp.period));
        if (!comp.text.empty()) j.set("text", JValue::makeStr(comp.text));
        arr.push(j);
    }
    o.set("components", arr);

    JValue warr = JValue::makeArr();
    for (auto &w : c.wires) {
        if (w.pts.size() < 2) continue;
        JValue j = JValue::makeObj();
        j.set("id", JValue::makeNum(w.id));
        JValue pts = JValue::makeArr();
        for (auto &p : w.pts) {
            JValue pair = JValue::makeArr();
            pair.push(JValue::makeNum(p.x));
            pair.push(JValue::makeNum(p.y));
            pts.push(pair);
        }
        j.set("pts", pts);
        warr.push(j);
    }
    o.set("wires", warr);
    return o;
}

static bool circuitFromJson(const JValue &j, Circuit &c, std::string *err) {
    c = Circuit();
    c.name = j.getStr("name", "Без имени 1");
    const JValue *comps = j.get("components");
    if (!comps || comps->type != JValue::Arr) {
        if (err) *err = "в файле нет списка компонентов";
        return false;
    }
    int maxId = 0;
    for (auto &jc : comps->arr) {
        const Spec *sp = specById(jc.getStr("type", "").c_str());
        if (!sp) {
            if (err) *err = "неизвестный тип компонента: " + jc.getStr("type", "?");
            return false;
        }
        Component comp;
        comp.type = sp->type;
        comp.id = (int)jc.getNum("id", 0);
        comp.pos = {(int)jc.getNum("x", 0), (int)jc.getNum("y", 0)};
        comp.varIn = (int)jc.getNum("in", 2);
        comp.val = (int)jc.getNum("val", 0);
        comp.period = (int)jc.getNum("period", 2);
        comp.text = jc.getStr("text", "");
        if (comp.varIn < 2) comp.varIn = 2;
        if (comp.varIn > 4) comp.varIn = 4;
        if (comp.period < 1) comp.period = 1;
        if (comp.id <= 0) comp.id = ++maxId;
        maxId = std::max(maxId, comp.id);
        comp.inV.assign(pinCountIn(comp.type, comp.varIn), 3);
        comp.outV.assign(pinCountOut(comp.type), 3);
        c.comps.push_back(comp);
    }
    const JValue *wires = j.get("wires");
    if (wires && wires->type == JValue::Arr) {
        for (auto &jw : wires->arr) {
            const JValue *pts = jw.get("pts");
            if (!pts || pts->type != JValue::Arr || pts->arr.size() < 2) continue;
            Wire w;
            w.id = (int)jw.getNum("id", 0);
            for (auto &jp : pts->arr) {
                if (jp.type != JValue::Arr || jp.arr.size() < 2) continue;
                w.pts.push_back({(int)jp.arr[0].num, (int)jp.arr[1].num});
            }
            if (w.pts.size() < 2) continue;
            if (w.id <= 0) w.id = ++maxId;
            maxId = std::max(maxId, w.id);
            c.wires.push_back(w);
        }
    }
    c.nextId = maxId + 1;
    return true;
}

std::string circuitToText(const Circuit &c) {
    JValue root = JValue::makeObj();
    root.set("format", JValue::makeStr("logic-sandbox"));
    root.set("version", JValue::makeNum(1));
    root.set("sheet", JValue::makeStr(c.name));
    root.set("grid", JValue::makeNum(GRID));
    root.set("circuit", circuitToJson(c));
    return jsonWrite(root, true);
}

bool circuitFromText(const std::string &text, Circuit &c, std::string *err) {
    JValue root;
    std::string perr;
    if (!jsonParse(text, root, &perr)) {
        if (err) *err = "файл повреждён: " + perr;
        return false;
    }
    const JValue *jc = root.get("circuit");
    if (!jc) {
        if (err) *err = "это не файл схемы";
        return false;
    }
    if (!circuitFromJson(*jc, c, err)) return false;
    c.name = root.getStr("sheet", c.name);
    c.syncRuntime();
    return true;
}

bool saveCircuitFile(const Circuit &c, const std::string &path, std::string *err) {
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        if (err) *err = "не удалось открыть файл для записи";
        return false;
    }
    f.write(circuitToText(c).data(), (std::streamsize)circuitToText(c).size());
    if (!f) {
        if (err) *err = "ошибка записи файла";
        return false;
    }
    return true;
}

bool loadCircuitFile(Circuit &c, const std::string &path, std::string *err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (err) *err = "не удалось открыть файл";
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return circuitFromText(ss.str(), c, err);
}

// ------------------------------------------------------------------ library
std::string libraryToText(const std::vector<LibItem> &items) {
    JValue root = JValue::makeObj();
    root.set("format", JValue::makeStr("logic-sandbox-library"));
    root.set("version", JValue::makeNum(1));
    JValue arr = JValue::makeArr();
    for (auto &it : items) {
        JValue j = JValue::makeObj();
        j.set("name", JValue::makeStr(it.name));
        j.set("circuit", circuitToJson(it.circ));
        arr.push(j);
    }
    root.set("items", arr);
    return jsonWrite(root, true);
}

bool libraryFromText(const std::string &text, std::vector<LibItem> &items, std::string *err) {
    items.clear();
    JValue root;
    std::string perr;
    if (!jsonParse(text, root, &perr)) {
        if (err) *err = perr;
        return false;
    }
    const JValue *arr = root.get("items");
    if (!arr || arr->type != JValue::Arr) return true;   // empty library is fine
    for (auto &j : arr->arr) {
        LibItem it;
        it.name = j.getStr("name", "Без имени");
        const JValue *jc = j.get("circuit");
        if (!jc) continue;
        std::string e;
        if (!circuitFromJson(*jc, it.circ, &e)) continue;
        items.push_back(it);
    }
    return true;
}

// ------------------------------------------------------------------ templates
namespace {
struct Builder {
    Circuit c;
    int add(CT t, int x, int y, int varIn = 2, const char *text = nullptr) {
        Component comp;
        comp.type = t;
        comp.pos = {x, y};
        comp.varIn = varIn;
        if (text) comp.text = text;
        return c.addComponent(comp);
    }
    Component *get(int id) { return c.find(id); }
    Layout lay(int id) {
        Component *comp = c.find(id);
        return layoutOf(comp->type, comp->pos, comp->varIn);
    }
    void link(int fromId, int fromPin, int toId, int toPin) {
        Layout a = lay(fromId), b = lay(toId);
        c.addWire(routeWire(a.outPins[fromPin], b.inPins[toPin]));
    }
    void linkOut(int fromId, int fromPin, int toId, int toPin) {   // display has only inputs
        Layout a = lay(fromId), b = lay(toId);
        c.addWire(routeWire(a.outPins[fromPin], b.inPins[toPin]));
    }
};
} // namespace

std::vector<std::pair<std::string, Circuit>> builtinTemplates() {
    std::vector<std::pair<std::string, Circuit>> t;

    {   // gates showcase
        Builder b;
        b.c.name = "Вентили";
        int tA = b.add(CT::Toggle, 64, 96);
        int tB = b.add(CT::Toggle, 64, 160);
        int gates[3] = {b.add(CT::And, 208, 96), b.add(CT::Or, 208, 224), b.add(CT::Xor, 208, 352)};
        int leds[3] = {b.add(CT::Led, 352, 104), b.add(CT::Led, 352, 232), b.add(CT::Led, 352, 360)};
        for (int i = 0; i < 3; ++i) {
            b.link(tA, 0, gates[i], 0);
            b.link(tB, 0, gates[i], 1);
            b.link(gates[i], 0, leds[i], 0);
        }
        t.push_back({"Вентили: AND / OR / XOR", b.c});
    }
    {   // RS latch
        Builder b;
        b.c.name = "RS-защёлка";
        int tS = b.add(CT::Toggle, 64, 96, 2, "S");
        int tR = b.add(CT::Toggle, 64, 192, 2, "R");
        int q = b.add(CT::SrNor, 208, 112);
        int lq = b.add(CT::Led, 352, 120);
        int lqn = b.add(CT::Led, 352, 152);
        b.link(tS, 0, q, 0);
        b.link(tR, 0, q, 1);
        b.link(q, 0, lq, 0);
        b.link(q, 1, lqn, 0);
        t.push_back({"RS-защёлка на NOR", b.c});
    }
    {   // blinker
        Builder b;
        b.c.name = "Мигалка";
        int clk = b.add(CT::Clock, 96, 96);
        int led = b.add(CT::Led, 224, 104);
        b.link(clk, 0, led, 0);
        t.push_back({"Мигалка", b.c});
    }
    {   // counter + hex display
        Builder b;
        b.c.name = "Счётчик 0..F";
        int clk = b.add(CT::Clock, 64, 96);
        int cnt = b.add(CT::Counter4, 160, 96);
        int hex = b.add(CT::Hex, 288, 96);
        b.link(clk, 0, cnt, 0);
        for (int i = 0; i < 4; ++i) b.link(cnt, i, hex, i);
        t.push_back({"Счётчик 0..F с индикатором", b.c});
    }
    {   // half adder
        Builder b;
        b.c.name = "Полусумматор";
        int tA = b.add(CT::Toggle, 64, 96, 2, "A");
        int tB = b.add(CT::Toggle, 64, 192, 2, "B");
        int ha = b.add(CT::HalfAdder, 208, 128);
        int lS = b.add(CT::Led, 352, 136);
        int lC = b.add(CT::Led, 352, 168);
        b.link(tA, 0, ha, 0);
        b.link(tB, 0, ha, 1);
        b.link(ha, 0, lS, 0);
        b.link(ha, 1, lC, 0);
        t.push_back({"Полусумматор", b.c});
    }
    {   // mux
        Builder b;
        b.c.name = "Мультиплексор";
        int tA = b.add(CT::Toggle, 64, 96, 2, "A");
        int tB = b.add(CT::Toggle, 64, 160, 2, "B");
        int tS = b.add(CT::Toggle, 64, 224, 2, "S");
        int mx = b.add(CT::Mux2, 208, 128);
        int led = b.add(CT::Led, 352, 152);
        b.link(tA, 0, mx, 0);
        b.link(tB, 0, mx, 1);
        b.link(tS, 0, mx, 2);
        b.link(mx, 0, led, 0);
        t.push_back({"Мультиплексор 2→1", b.c});
    }
    {   // empty sandbox
        Builder b;
        b.c.name = "Пустая схема";
        t.push_back({"Пустая схема", b.c});
    }
    return t;
}

} // namespace ls
