// Project files (.lcs), the personal library and built-in templates.
#pragma once
#include "core.h"
#include <string>
#include <vector>
#include <utility>

namespace ls {

struct LibItem {
    std::string name;
    Circuit circ;
};

std::string circuitToText(const Circuit &c);
bool circuitFromText(const std::string &text, Circuit &c, std::string *err);

bool saveCircuitFile(const Circuit &c, const std::string &path, std::string *err);
bool loadCircuitFile(Circuit &c, const std::string &path, std::string *err);

std::string libraryToText(const std::vector<LibItem> &items);
bool libraryFromText(const std::string &text, std::vector<LibItem> &items, std::string *err);

std::vector<std::pair<std::string, Circuit>> builtinTemplates();

} // namespace ls
