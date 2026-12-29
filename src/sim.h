// Simulation engine: 4-state logic (0, 1, X, Z), iterative settle.
#pragma once
#include "core.h"

namespace ls {

enum V { L0 = 0, L1 = 1, LX = 2, LZ = 3 };

const char *valueName(int v);   // "0", "1", "X", "Z"

struct Sim {
    NetMap nets;
    std::vector<int> netVal;
    std::vector<unsigned char> driven;
    bool oscillating = false;
    long steps = 0;

    void rebuild(Circuit &c);
    void step(Circuit &c);
    void resetStates(Circuit &c);

    int netOfComponentPin(const Circuit &c, int compIdx, bool out, int pin) const;
    int pinValue(const Circuit &c, int compIdx, bool out, int pin) const;
};

bool isSequential(CT t);

// Combinational evaluation of one component into out[].
void evalComb(Component &c, const int *in, int *out);

// Information table for the info panel.
struct InfoTable {
    std::vector<std::string> headers;
    std::vector<std::vector<std::string>> rows;
};
InfoTable tableFor(CT t, int varIn);

} // namespace ls
