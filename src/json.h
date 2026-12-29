// Tiny JSON reader/writer (enough for project files).
#pragma once
#include <string>
#include <vector>
#include <map>

namespace ls {

struct JValue;
using JArray = std::vector<JValue>;
using JObject = std::vector<std::pair<std::string, JValue>>;

struct JValue {
    enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
    bool b = false;
    double num = 0;
    std::string str;
    JArray arr;
    JObject obj;

    const JValue *get(const std::string &key) const;
    double getNum(const std::string &key, double def) const;
    std::string getStr(const std::string &key, const std::string &def) const;

    static JValue makeObj() { JValue v; v.type = Obj; return v; }
    static JValue makeArr() { JValue v; v.type = Arr; return v; }
    static JValue makeStr(const std::string &s) { JValue v; v.type = Str; v.str = s; return v; }
    static JValue makeNum(double n) { JValue v; v.type = Num; v.num = n; return v; }
    void set(const std::string &k, JValue v) { obj.push_back({k, std::move(v)}); }
    void push(JValue v) { arr.push_back(std::move(v)); }
};

bool jsonParse(const std::string &text, JValue &out, std::string *err);
std::string jsonWrite(const JValue &v, bool pretty = true);

} // namespace ls
