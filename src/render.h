// Minimal drawing interface implemented by the Windows (GDI+) backend.
#pragma once
#include "core.h"
#include <string>

namespace ls {

struct Color {
    unsigned char r = 0, g = 0, b = 0, a = 255;
};
inline Color rgb(int r, int g, int b, int a = 255) {
    return {(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a};
}
inline Color withAlpha(Color c, int a) {
    c.a = (unsigned char)std::max(0, std::min(255, a));
    return c;
}

enum class Align { Left, Center, Right };

struct Draw {
    virtual ~Draw() = default;
    virtual void fillRect(Recti r, Color c, float radius = 0) = 0;
    virtual void strokeRect(Recti r, Color c, float width = 1, float radius = 0) = 0;
    virtual void line(Vec2i a, Vec2i b, Color c, float width = 1) = 0;
    virtual void polyline(const std::vector<Vec2i> &pts, Color c, float width) = 0;
    virtual void circle(Vec2i c, float r, Color fill, Color stroke, float strokeW = 1) = 0;
    virtual void text(const std::string &utf8, Vec2i pos, Color c, float size, Align align = Align::Left,
                      bool bold = false, bool mono = false) = 0;
    virtual Vec2i textSize(const std::string &utf8, float size, bool bold = false, bool mono = false) = 0;
    virtual void pushClip(Recti r) = 0;
    virtual void popClip() = 0;
};

} // namespace ls
