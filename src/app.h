// Editor application: state, input handling and drawing. Portable, no Win32 here.
#pragma once
#include "core.h"
#include "sim.h"
#include "render.h"
#include "project.h"
#include <set>
#include <string>
#include <vector>

namespace ls {

struct Platform {
    virtual ~Platform() = default;
    virtual bool openFile(std::string &path) = 0;
    virtual bool saveFile(std::string &path, const std::string &suggested) = 0;
    virtual void message(const std::string &title, const std::string &text) = 0;
    virtual std::string appDataDir() = 0;
    virtual void setCursor(int /*kind*/) {}   // 0 arrow, 1 hand, 2 cross, 3 move, 4 text
};

enum class Key { None, Esc, Enter, Backspace, Delete, Left, Right, Up, Down };

struct Mods {
    bool ctrl = false, shift = false, alt = false;
};

struct Theme {
    Color bg, panel, panelAlt, border, text, textDim, accent, accentSoft;
    Color canvas, grid, gridStrong;
    Color compBody, compBodySel, compBorder, compBorderSel;
    Color wire0, wire1, wireX, wireZ, ledOn;
    Color btn, btnHover, btnDown, btnText, shadow;
};

const Theme &themeDark();
const Theme &themeLight();

struct Cam {
    float zoom = 1.0f;
    float px = 0, py = 0;   // screen position of world origin
    Vec2i toScreen(Vec2i w) const;
    Vec2i toWorld(Vec2i s) const;
};

struct Prompt {
    bool open = false;
    std::string title;
    std::string value;
    int action = 0;
};

enum MenuAction {
    MA_None = 0,
    MA_Duplicate = 1, MA_Copy, MA_Cut, MA_Paste, MA_Delete, MA_Info,
    MA_AddInput, MA_RemoveInput, MA_ToggleValue, MA_EditText, MA_ClockPeriod, MA_RenameSheet,
    MA_Template = 100
};

enum class Modal { None, Text, Library, Help };

struct UndoEntry {
    Circuit circ;
    std::vector<int> sel;
};

struct App {
    Platform *platform = nullptr;

    Circuit circ;
    Sim sim;
    bool simRunning = true;
    double simAcc = 0.0;
    int stepRate = 20;
    bool dirty = false;
    std::string path;
    std::string toast;
    double toastTimer = 0;

    Cam cam;
    int W = 1280, H = 800;
    Recti rToolbar, rPalette, rCanvas, rBottom, rStatus, rInfo;
    bool infoOpen = false;
    int themeIdx = 0;
    int infoCompId = 0;

    std::set<int> sel;
    int hoverComp = -1;
    int hoverPinComp = -1;

    // --- interaction
    int dragMode = 0;   // 0 none, 1 move, 2 wire, 3 box, 4 pan, 5 wire endpoint
    Vec2i dragStartWorld, dragCurWorld, dragStartScreen, dragCurScreen, panStartScreen;
    std::vector<std::pair<int, Vec2i>> dragComps;
    std::vector<std::pair<int, std::vector<Vec2i>>> dragWires;
    PinAddr wireFrom;
    int dragWireId = -1;
    int dragWireEnd = 0;
    bool movedSinceDown = false;
    bool justPlaced = false;
    int mouseX = 0, mouseY = 0;
    int mouseBtn = 0;

    CT placeType = CT::And;
    bool placing = false;

    Circuit clipboard;

    std::vector<UndoEntry> undoStack;
    int undoPos = -1;

    Modal modal = Modal::None;
    Prompt prompt;
    std::vector<LibItem> library;
    int libScroll = 0;
    int libHover = -1;
    int helpScroll = 0;

    bool menuOpen = false;
    Recti menuRect;
    std::vector<std::pair<std::string, int>> menuItems;
    std::vector<char> menuEnabled;
    int menuHover = -1;
    Vec2i menuAt;

    int paletteScroll = 0;
    int infoScroll = 0;
    int hoveredPalette = -1;
    int pressedToolbar = -1;
    int hoveredToolbar = -1;

    std::vector<std::pair<std::string, Circuit>> templates;

    // --- lifecycle
    void init(Platform *p);
    void resize(int w, int h);
    void frame(double dt);
    void draw(Draw &d);

    // --- input
    void mouseDown(int x, int y, int button, Mods m);
    void mouseMove(int x, int y, Mods m);
    void mouseUp(int x, int y, int button, Mods m);
    void wheel(int x, int y, int delta, Mods m);
    void keyDown(Key k, Mods m);
    void shortcut(int ch, Mods m);
    void keyChar(unsigned cp);
    bool textInputActive() const { return modal == Modal::Text; }

    // --- actions
    void newSheet();
    void openSheet();
    void saveSheet(bool forceDialog);
    void doUndo();
    void doRedo();
    void pushUndo();
    void duplicateSel();
    void copySel();
    void cutSel();
    void pasteClip();
    void deleteSel();
    void selectAll();
    void setToast(const std::string &s);
    void fitView();
    void insertCircuit(const Circuit &c);
    void insertTemplate(int index);
    void saveSelectionToLibrary();
    void insertFromLibrary(int index);
    void loadLibrary();
    void storeLibrary();
    void reseed();
    void zoomBy(float factor, Vec2i about);
    void applyMenu(int action);
    void canvasClick(Mods m);
    void openContextMenu(int x, int y);
    void toggleSim() { simRunning = !simRunning; }
    void singleStep();
    void resetSim();

    Component *selSingle();
    int selCount() const { return (int)sel.size(); }

    // --- drawing helpers
    const Theme &th() const;
    void layout();
    void drawCanvas(Draw &d);
    void drawPalette(Draw &d);
    void drawToolbar(Draw &d);
    void drawBottom(Draw &d);
    void drawStatus(Draw &d);
    void drawInfo(Draw &d);
    void drawMenu(Draw &d);
    void drawModal(Draw &d);
    void drawComp(Draw &d, const Component &c, bool selected, bool hover);
    void drawWire(Draw &d, const Wire &w, bool selected, bool hover);
    int pinNetValue(int compIdx, bool out, int pin) const;
    int wireValue(const Wire &w) const;
    struct TBtn { Recti r; int id; std::string label; bool enabled; };
    std::vector<TBtn> toolbarButtons() const;
    int paletteContentHeight() const;
    Recti bottomButtonRect() const;
    Recti libCloseRect() const;
    Recti textBoxRect() const;
    Recti textOkRect() const;
    Recti textCancelRect() const;
    Recti libBoxRect() const;
    Recti libSaveRect() const;
    Recti libListRect() const;
    Recti helpBoxRect() const;
    void drawButton(Draw &d, Recti r, const std::string &label, bool primary, bool enabled) const;
    std::vector<std::pair<Recti, int>> paletteRects() const;
};

struct PaletteGroup {
    Cat cat;
    std::vector<CT> items;
};
const std::vector<PaletteGroup> &paletteGroups();

extern const char *kCanvasHint;

} // namespace ls
