#include "json.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>

namespace ls {

const JValue *JValue::get(const std::string &key) const {
    if (type != Obj) return nullptr;
    for (auto &kv : obj)
        if (kv.first == key) return &kv.second;
    return nullptr;
}
double JValue::getNum(const std::string &key, double def) const {
    const JValue *v = get(key);
    return (v && v->type == Num) ? v->num : def;
}
std::string JValue::getStr(const std::string &key, const std::string &def) const {
    const JValue *v = get(key);
    if (!v) return def;
    if (v->type == Str) return v->str;
    return def;
}

// ------------------------------------------------------------------ writer
static void escape(const std::string &s, std::string &o) {
    for (unsigned char ch : s) {
        switch (ch) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (ch < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", ch);
                    o += buf;
                } else o += (char)ch;
        }
    }
}
static void writeValue(const JValue &v, std::string &o, bool pretty, int ind) {
    auto nl = [&](int n) {
        if (!pretty) return;
        o += "\n";
        o.append(n * 2, ' ');
    };
    switch (v.type) {
        case JValue::Null: o += "null"; break;
        case JValue::Bool: o += v.b ? "true" : "false"; break;
        case JValue::Num: {
            if (v.num == std::floor(v.num) && std::fabs(v.num) < 1e15) {
                char buf[32];
                std::snprintf(buf, sizeof buf, "%ld", (long)v.num);
                o += buf;
            } else {
                char buf[40];
                std::snprintf(buf, sizeof buf, "%.6g", v.num);
                o += buf;
            }
            break;
        }
        case JValue::Str: o += '"'; escape(v.str, o); o += '"'; break;
        case JValue::Arr: {
            o += '[';
            for (size_t i = 0; i < v.arr.size(); ++i) {
                if (i) o += ',';
                if (pretty && v.arr[i].type != JValue::Arr && v.arr[i].type != JValue::Obj) o += ' ';
                if (v.arr[i].type == JValue::Obj) nl(ind + 1);
                writeValue(v.arr[i], o, pretty, ind + 1);
            }
            if (pretty && !v.arr.empty() && v.arr.back().type == JValue::Obj) nl(ind);
            o += ']';
            break;
        }
        case JValue::Obj: {
            o += '{';
            for (size_t i = 0; i < v.obj.size(); ++i) {
                if (i) o += ',';
                nl(ind + 1);
                o += '"';
                escape(v.obj[i].first, o);
                o += "\": ";
                writeValue(v.obj[i].second, o, pretty, ind + 1);
            }
            if (!v.obj.empty()) nl(ind);
            o += '}';
            break;
        }
    }
}
std::string jsonWrite(const JValue &v, bool pretty) {
    std::string o;
    o.reserve(4096);
    writeValue(v, o, pretty, 0);
    return o;
}

// ------------------------------------------------------------------ parser
namespace {
struct Parser {
    const char *p, *end;
    std::string err;

    void ws() {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p;
    }
    bool fail(const char *msg) {
        if (err.empty()) err = std::string(msg) + " (позиция " + std::to_string((long)(p - (end - 0))) + ")";
        return false;
    }
    static void utf8(std::string &o, unsigned cp) {
        if (cp < 0x80) o += (char)cp;
        else if (cp < 0x800) {
            o += (char)(0xC0 | (cp >> 6));
            o += (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            o += (char)(0xE0 | (cp >> 12));
            o += (char)(0x80 | ((cp >> 6) & 0x3F));
            o += (char)(0x80 | (cp & 0x3F));
        } else {
            o += (char)(0xF0 | (cp >> 18));
            o += (char)(0x80 | ((cp >> 12) & 0x3F));
            o += (char)(0x80 | ((cp >> 6) & 0x3F));
            o += (char)(0x80 | (cp & 0x3F));
        }
    }
    bool parseString(std::string &o) {
        if (p >= end || *p != '"') return fail("ожидалась строка");
        ++p;
        o.clear();
        while (p < end && *p != '"') {
            if (*p == '\\') {
                ++p;
                if (p >= end) return fail("оборванная строка");
                char c = *p++;
                switch (c) {
                    case 'n': o += '\n'; break;
                    case 't': o += '\t'; break;
                    case 'r': o += '\r'; break;
                    case '"': o += '"'; break;
                    case '\\': o += '\\'; break;
                    case '/': o += '/'; break;
                    case 'b': o += '\b'; break;
                    case 'f': o += '\f'; break;
                    case 'u': {
                        unsigned cp = 0;
                        for (int i = 0; i < 4 && p < end; ++i, ++p) {
                            char h = *p;
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                        }
                        if (cp >= 0xD800 && cp <= 0xDBFF && p + 6 < end && p[0] == '\\' && p[1] == 'u') {
                            unsigned lo = 0;
                            p += 2;
                            for (int i = 0; i < 4 && p < end; ++i, ++p) {
                                char h = *p;
                                lo <<= 4;
                                if (h >= '0' && h <= '9') lo |= (unsigned)(h - '0');
                                else if (h >= 'a' && h <= 'f') lo |= (unsigned)(h - 'a' + 10);
                                else if (h >= 'A' && h <= 'F') lo |= (unsigned)(h - 'A' + 10);
                            }
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        utf8(o, cp);
                        break;
                    }
                    default: o += c;
                }
            } else o += *p++;
        }
        if (p >= end) return fail("незакрытая строка");
        ++p;
        return true;
    }
    bool parseValue(JValue &out, int depth) {
        if (depth > 64) return fail("слишком глубокая вложенность");
        ws();
        if (p >= end) return fail("неожиданный конец файла");
        char c = *p;
        if (c == '{') {
            ++p;
            out.type = JValue::Obj;
            ws();
            if (p < end && *p == '}') { ++p; return true; }
            for (;;) {
                ws();
                std::string key;
                if (!parseString(key)) return false;
                ws();
                if (p >= end || *p != ':') return fail("ожидалось ':'");
                ++p;
                JValue v;
                if (!parseValue(v, depth + 1)) return false;
                out.obj.push_back({key, std::move(v)});
                ws();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == '}') { ++p; return true; }
                return fail("ожидалось ',' или '}'");
            }
        }
        if (c == '[') {
            ++p;
            out.type = JValue::Arr;
            ws();
            if (p < end && *p == ']') { ++p; return true; }
            for (;;) {
                JValue v;
                if (!parseValue(v, depth + 1)) return false;
                out.arr.push_back(std::move(v));
                ws();
                if (p < end && *p == ',') { ++p; continue; }
                if (p < end && *p == ']') { ++p; return true; }
                return fail("ожидалось ',' или ']'");
            }
        }
        if (c == '"') {
            out.type = JValue::Str;
            return parseString(out.str);
        }
        if (c == 't' || c == 'f') {
            if (end - p >= 4 && std::strncmp(p, "true", 4) == 0) { out.type = JValue::Bool; out.b = true; p += 4; return true; }
            if (end - p >= 5 && std::strncmp(p, "false", 5) == 0) { out.type = JValue::Bool; out.b = false; p += 5; return true; }
            return fail("битый литерал");
        }
        if (c == 'n') {
            if (end - p >= 4 && std::strncmp(p, "null", 4) == 0) { out.type = JValue::Null; p += 4; return true; }
            return fail("битый литерал");
        }
        char *stop = nullptr;
        double d = std::strtod(p, &stop);
        if (stop == p) return fail("ожидалось значение");
        out.type = JValue::Num;
        out.num = d;
        p = stop;
        return true;
    }
};
} // namespace

bool jsonParse(const std::string &text, JValue &out, std::string *err) {
    Parser ps;
    ps.p = text.c_str();
    ps.end = ps.p + text.size();
    out = JValue();
    if (!ps.parseValue(out, 0)) {
        if (err) *err = ps.err;
        return false;
    }
    return true;
}

} // namespace ls
