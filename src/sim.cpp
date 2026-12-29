#include "sim.h"
#include <cstdio>

namespace ls {

const char *valueName(int v) {
    switch (v) {
        case L0: return "0";
        case L1: return "1";
        case LX: return "X";
        default: return "Z";
    }
}

bool isSequential(CT t) {
    switch (t) {
        case CT::SrNor: case CT::SrNand: case CT::DLatch: case CT::DFF:
        case CT::JkFF: case CT::TFF: case CT::Counter4:
            return true;
        default: return false;
    }
}

static int inv(int v) { return v == L0 ? L1 : (v == L1 ? L0 : LX); }
static bool isKnown(int v) { return v == L0 || v == L1; }

void evalComb(Component &c, const int *in, int *out) {
    int nIn = pinCountIn(c.type, c.varIn);
    int nOut = pinCountOut(c.type);
    (void)nIn;
    switch (c.type) {
        case CT::Toggle:
        case CT::Button:
        case CT::Const:
            out[0] = c.val ? L1 : L0;
            break;
        case CT::Clock:
            out[0] = c.q ? L1 : L0;
            break;
        case CT::And: {
            int r = L1;
            for (int i = 0; i < nIn; ++i) {
                if (in[i] == L0) { r = L0; break; }
                if (!isKnown(in[i])) r = LX;
            }
            out[0] = r;
            break;
        }
        case CT::Nand: {
            int r = L1;
            for (int i = 0; i < nIn; ++i) {
                if (in[i] == L0) { r = L0; break; }
                if (!isKnown(in[i])) r = LX;
            }
            out[0] = inv(r);
            break;
        }
        case CT::Or: {
            int r = L0;
            for (int i = 0; i < nIn; ++i) {
                if (in[i] == L1) { r = L1; break; }
                if (!isKnown(in[i])) r = LX;
            }
            out[0] = r;
            break;
        }
        case CT::Nor: {
            int r = L0;
            for (int i = 0; i < nIn; ++i) {
                if (in[i] == L1) { r = L1; break; }
                if (!isKnown(in[i])) r = LX;
            }
            out[0] = inv(r);
            break;
        }
        case CT::Xor: {
            int r = L0;
            for (int i = 0; i < nIn; ++i) {
                if (!isKnown(in[i])) { r = LX; break; }
                r ^= in[i];
            }
            out[0] = r;
            break;
        }
        case CT::Xnor: {
            int r = L0;
            for (int i = 0; i < nIn; ++i) {
                if (!isKnown(in[i])) { r = LX; break; }
                r ^= in[i];
            }
            out[0] = inv(r);
            break;
        }
        case CT::Not:
        case CT::Buffer:
            out[0] = (c.type == CT::Not) ? inv(in[0]) : (in[0] == LZ ? LZ : in[0]);
            break;
        case CT::TriState:
            if (in[1] == L1) out[0] = in[0];
            else if (in[1] == L0) out[0] = LZ;
            else out[0] = LX;
            break;
        case CT::SrNor: {
            int s = in[0], r = in[1];
            if (s == L1 && r == L1) c.q = LX;
            else if (s == L1) c.q = L1;
            else if (r == L1) c.q = L0;
            else if (!isKnown(s) || !isKnown(r)) { if (c.q == LX) c.q = L0; }
            out[0] = c.q;
            out[1] = (c.q == LX) ? LX : inv(c.q);
            break;
        }
        case CT::SrNand: {
            int s = in[0], r = in[1];
            if (s == L0 && r == L0) c.q = LX;
            else if (s == L0) c.q = L1;
            else if (r == L0) c.q = L0;
            else if (!isKnown(s) || !isKnown(r)) { if (c.q == LX) c.q = L0; }
            out[0] = c.q;
            out[1] = (c.q == LX) ? LX : inv(c.q);
            break;
        }
        case CT::DLatch: {
            if (in[1] == L1) c.q = (in[0] == LZ ? LX : in[0]);
            out[0] = c.q;
            out[1] = (c.q == LX || c.q == LZ) ? LX : inv(c.q);
            break;
        }
        case CT::DFF:
            out[0] = c.q;
            out[1] = (c.q == LX || c.q == LZ) ? LX : inv(c.q);
            break;
        case CT::JkFF:
        case CT::TFF:
            out[0] = c.q;
            out[1] = (c.q == LX || c.q == LZ) ? LX : inv(c.q);
            break;
        case CT::Counter4:
            for (int i = 0; i < 4; ++i) out[i] = (c.q >> i) & 1;
            break;
        case CT::Mux2:
            if (in[2] == L0) out[0] = in[0];
            else if (in[2] == L1) out[0] = in[1];
            else out[0] = (in[0] == in[1]) ? in[0] : LX;
            break;
        case CT::Demux2:
            if (in[1] == L0) { out[0] = in[0]; out[1] = L0; }
            else if (in[1] == L1) { out[0] = L0; out[1] = in[0]; }
            else { out[0] = LX; out[1] = LX; }
            break;
        case CT::Dec2to4: {
            if (!isKnown(in[0]) || !isKnown(in[1])) {
                for (int i = 0; i < 4; ++i) out[i] = LX;
            } else {
                int idx = (in[1] << 1) | in[0];
                for (int i = 0; i < 4; ++i) out[i] = (i == idx) ? L1 : L0;
            }
            break;
        }
        case CT::HalfAdder: {
            int a = in[0], b = in[1];
            if (!isKnown(a) || !isKnown(b)) { out[0] = LX; out[1] = LX; }
            else { out[0] = a ^ b; out[1] = a & b; }
            break;
        }
        case CT::FullAdder: {
            int a = in[0], b = in[1], ci = in[2];
            if (!isKnown(a) || !isKnown(b) || !isKnown(ci)) { out[0] = LX; out[1] = LX; }
            else {
                int s = a + b + ci;
                out[0] = s & 1;
                out[1] = (s >> 1) & 1;
            }
            break;
        }
        case CT::Dec7: {
            static const unsigned char dig[10][7] = {
                {1, 1, 1, 1, 1, 1, 0}, {0, 1, 1, 0, 0, 0, 0}, {1, 1, 0, 1, 1, 0, 1}, {1, 1, 1, 1, 0, 0, 1},
                {0, 1, 1, 0, 0, 1, 1}, {1, 0, 1, 1, 0, 1, 1}, {1, 0, 1, 1, 1, 1, 1}, {1, 1, 1, 0, 0, 0, 0},
                {1, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 1, 0, 1, 1},
            };
            bool okv = true;
            int v = 0;
            for (int i = 0; i < 4; ++i) {
                if (in[i] == L1) v |= 1 << i;
                else if (in[i] != L0) okv = false;
            }
            for (int i = 0; i < 7; ++i) out[i] = (okv && v <= 9) ? (int)dig[v][i] : (int)LX;
            break;
        }
        case CT::Cmp1: {
            int a = in[0], b = in[1];
            if (!isKnown(a) || !isKnown(b)) { out[0] = LX; out[1] = LX; out[2] = LX; }
            else {
                out[0] = (a == b) ? L1 : L0;
                out[1] = (a > b) ? L1 : L0;
                out[2] = (a < b) ? L1 : L0;
            }
            break;
        }
        default:
            for (int i = 0; i < nOut; ++i) out[i] = LZ;
            break;
    }
}

void Sim::rebuild(Circuit &c) {
    nets.build(c);
    netVal.assign(nets.netCount, LZ);
    driven.assign(nets.netCount, 0);
    c.syncRuntime();
}

int Sim::netOfComponentPin(const Circuit &c, int compIdx, bool out, int pin) const {
    int f = nets.pinBase[compIdx];
    int nIn = pinCountIn(c.comps[compIdx].type, c.comps[compIdx].varIn);
    return nets.netOfPin[out ? f + nIn + pin : f + pin];
}

int Sim::pinValue(const Circuit &c, int compIdx, bool out, int pin) const {
    int n = netOfComponentPin(c, compIdx, out, pin);
    if (n < 0 || n >= (int)netVal.size()) return LZ;
    return netVal[n];
}

static bool settle(Sim &S, Circuit &c) {
    const int MAXIT = 48;
    int it = 0;
    for (; it < MAXIT; ++it) {
        // 1. nets from drivers
        std::fill(S.netVal.begin(), S.netVal.end(), LZ);
        std::vector<unsigned char> conflict(S.nets.netCount, 0);
        for (size_t ci = 0; ci < c.comps.size(); ++ci) {
            Component &comp = c.comps[ci];
            int base = S.nets.pinBase[ci];
            int nInPins = pinCountIn(comp.type, comp.varIn);
            for (size_t k = 0; k < comp.outV.size(); ++k) {
                int net = S.nets.netOfPin[base + nInPins + (int)k];
                int v = comp.outV[k];
                if (v == LZ) continue;
                int cur = S.netVal[net];
                if (cur == LZ) S.netVal[net] = v;
                else if (cur != v) conflict[net] = 1;
            }
        }
        for (int n = 0; n < S.nets.netCount; ++n)
            if (conflict[n]) S.netVal[n] = LX;

        // 2. components read nets, produce outputs
        bool changed = false;
        std::vector<int> inBuf(8), outBuf(8);
        for (size_t ci = 0; ci < c.comps.size(); ++ci) {
            Component &comp = c.comps[ci];
            int nIn = pinCountIn(comp.type, comp.varIn), nOut = pinCountOut(comp.type);
            if (nIn > (int)inBuf.size()) inBuf.resize(nIn);
            if (nOut > (int)outBuf.size()) outBuf.resize(nOut);
            int base2 = S.nets.pinBase[ci];
            for (int k = 0; k < nIn; ++k) {
                int n = S.nets.netOfPin[base2 + k];
                inBuf[k] = S.netVal[n];
                if (comp.inV[k] != inBuf[k]) { comp.inV[k] = inBuf[k]; }
            }
            if (nOut == 0) continue;
            for (int k = 0; k < nOut; ++k) outBuf[k] = comp.outV[k];
            evalComb(comp, inBuf.data(), outBuf.data());
            for (int k = 0; k < nOut; ++k)
                if (comp.outV[k] != outBuf[k]) { comp.outV[k] = outBuf[k]; changed = true; }
        }
        if (!changed) break;
    }
    bool ok = it < MAXIT;
    S.oscillating = !ok;
    return ok;
}

void Sim::step(Circuit &c) {
    steps++;
    // 1. clock generators advance one phase
    for (auto &comp : c.comps) {
        if (comp.type != CT::Clock) continue;
        int period = std::max(1, comp.period);
        comp.ph = (comp.ph + 1) % (period * 2);
        int nv = (comp.ph < period) ? 1 : 0;
        if (comp.q != nv) { comp.q = nv; comp.outV[0] = nv ? L1 : L0; }
    }
    settle(*this, c);

    // 2. edge triggered parts react to the settled clocks
    bool edge = false;
    for (auto &comp : c.comps) {
        int clkIdx = -1;
        switch (comp.type) {
            case CT::DFF: clkIdx = 1; break;
            case CT::JkFF: clkIdx = 2; break;
            case CT::TFF: clkIdx = 1; break;
            case CT::Counter4: clkIdx = 0; break;
            default: continue;
        }
        if ((int)comp.inV.size() <= clkIdx) continue;
        int clk = comp.inV[clkIdx];
        bool rising = (comp.prevClk == L0 && clk == L1);
        if (comp.prevClk < 0) rising = false;
        comp.prevClk = clk;
        if (comp.type == CT::Counter4 && comp.inV.size() > 1 && comp.inV[1] == L1) {
            if (comp.q != 0) { comp.q = 0; edge = true; }
            continue;
        }
        if (!rising) continue;
        switch (comp.type) {
            case CT::DFF: {
                int d = comp.inV[0];
                int nq = (d == L1) ? 1 : (d == L0) ? 0 : LX;
                if (comp.q != nq) { comp.q = nq; edge = true; }
                break;
            }
            case CT::JkFF: {
                int j = comp.inV[0], k = comp.inV[1];
                int nq = comp.q;
                if (j == L1 && k == L0) nq = 1;
                else if (j == L0 && k == L1) nq = 0;
                else if (j == L1 && k == L1) nq = (comp.q == L1) ? 0 : (comp.q == L0 ? 1 : LX);
                else if (!isKnown(j) || !isKnown(k)) nq = LX;
                if (comp.q != nq) { comp.q = nq; edge = true; }
                break;
            }
            case CT::TFF: {
                int t = comp.inV[0];
                if (t == L1) {
                    int nq = (comp.q == L1) ? 0 : (comp.q == L0 ? 1 : LX);
                    if (comp.q != nq) { comp.q = nq; edge = true; }
                } else if (!isKnown(t)) {
                    if (comp.q != LX) { comp.q = LX; edge = true; }
                }
                break;
            }
            case CT::Counter4: {
                int nq = (comp.q + 1) & 15;
                if (comp.q != nq) { comp.q = nq; edge = true; }
                break;
            }
            default: break;
        }
    }
    if (edge) settle(*this, c);
}

void Sim::resetStates(Circuit &c) {
    for (auto &comp : c.comps) {
        comp.q = 0;
        comp.prevClk = -1;
        comp.ph = 0;
        for (auto &o : comp.outV) o = LZ;
        for (auto &i : comp.inV) i = LZ;
    }
    std::fill(netVal.begin(), netVal.end(), LZ);
    steps = 0;
    oscillating = false;
}

// ------------------------------------------------------------------ tables
InfoTable tableFor(CT t, int varIn) {
    InfoTable tb;
    int nIn = pinCountIn(t, varIn);
    int nOut = pinCountOut(t);

    auto splitNames = [](const char *s) {
        std::vector<std::string> v;
        std::string cur;
        for (const char *p = s; *p; ++p) {
            if (*p == ',') { v.push_back(cur); cur.clear(); }
            else cur += *p;
        }
        if (!cur.empty()) v.push_back(cur);
        return v;
    };

    switch (t) {
        case CT::SrNor: {
            tb.headers = {"S", "R", "Q", "!Q"};
            tb.rows = {{"0", "0", "держится", "держится"}, {"1", "0", "1", "0"},
                       {"0", "1", "0", "1"}, {"1", "1", "X", "X"}};
            return tb;
        }
        case CT::SrNand: {
            tb.headers = {"S", "R", "Q", "!Q"};
            tb.rows = {{"0", "0", "X", "X"}, {"0", "1", "1", "0"},
                       {"1", "0", "0", "1"}, {"1", "1", "держится", "держится"}};
            return tb;
        }
        case CT::DLatch: {
            tb.headers = {"E", "D", "Q"};
            tb.rows = {{"1", "0", "0"}, {"1", "1", "1"}, {"0", "любой", "держится"}};
            return tb;
        }
        case CT::DFF: {
            tb.headers = {"C", "D", "Q после", "!Q"};
            tb.rows = {{"0→1", "0", "0", "1"}, {"0→1", "1", "1", "0"},
                       {"нет фронта", "любой", "держится", "держится"}};
            return tb;
        }
        case CT::JkFF: {
            tb.headers = {"C", "J", "K", "Q после"};
            tb.rows = {{"0→1", "0", "0", "держится"}, {"0→1", "1", "0", "1"},
                       {"0→1", "0", "1", "0"}, {"0→1", "1", "1", "переключается"}};
            return tb;
        }
        case CT::TFF: {
            tb.headers = {"C", "T", "Q после"};
            tb.rows = {{"0→1", "0", "держится"}, {"0→1", "1", "переключается"},
                       {"нет фронта", "любой", "держится"}};
            return tb;
        }
        case CT::Counter4: {
            tb.headers = {"C", "RST", "Q3..Q0"};
            tb.rows = {{"0→1", "0", "счёт +1 (mod 16)"}, {"любой", "1", "0000"},
                       {"нет фронта", "0", "держится"}};
            return tb;
        }
        case CT::Seg7:
        case CT::Hex:
        case CT::Dec7:
        case CT::Label:
            return tb;
        case CT::Led:
        case CT::Probe: {
            tb.headers = {"A", "вид"};
            if (t == CT::Led) tb.rows = {{"0", "не горит"}, {"1", "горит"}, {"X", "оранжевый"}};
            else if (t == CT::Probe) tb.rows = {{"0", "0"}, {"1", "1"}, {"X", "X — конфликт"}, {"Z", "Z — обрыв"}};
            else tb.rows = {};
            return tb;
        }
        default: break;
    }

    // combinational: enumerate every input combination
    std::vector<std::string> inN = splitNames(spec(t).inNames);
    std::vector<std::string> outN = splitNames(spec(t).outNames);
    inN.resize((size_t)std::min((int)inN.size(), nIn));
    outN.resize((size_t)std::min((int)outN.size(), nOut));
    tb.headers = inN;
    for (auto &s : outN) tb.headers.push_back(s);
    if (nIn > 4) return tb;   // too wide to enumerate

    Component c;
    c.type = t;
    c.varIn = std::max(2, varIn);
    int total = 1 << nIn;
    std::vector<int> in((size_t)nIn), out((size_t)std::max(1, nOut));
    for (int mask = 0; mask < total; ++mask) {
        for (int i = 0; i < nIn; ++i) in[i] = (mask >> i) & 1;
        c.q = 0;
        for (int i = 0; i < nOut; ++i) out[i] = LZ;
        evalComb(c, in.data(), out.data());
        std::vector<std::string> row;
        for (int i = 0; i < nIn; ++i) row.push_back(in[i] ? "1" : "0");
        for (int i = 0; i < nOut; ++i) row.push_back(valueName(out[i]));
        tb.rows.push_back(row);
    }
    return tb;
}

} // namespace ls
