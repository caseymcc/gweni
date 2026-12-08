/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  An app's own surfaces and text colours (skin::textured::addSurface,
 *  addTextColor, themeEntries.h) are theme entries as gweni's own are (#942):
 *  - a skin config's "theme" sets them through init(), which first sets an
 *    app text colour back to its default as it does gweni's own;
 *  - loadThemeFile() of a standalone theme sets them;
 *  - themeJson() writes them, and captureTheme()/applyTheme() give them back;
 *  - a strict theme that does not set them leaves them magenta and names them
 *    in its two summary lines;
 *  - the ThemeEditor lists the surface as a node and the text colour as a row
 *    of its text colours node;
 *  - the reference addSurface()/addTextColor() returns is the entry the theme
 *    writes, and stays where it is as more are added;
 *  - a name already taken (an app's, a gweni surface's or a gweni text
 *    colour's) is recorded in themeEntryNameClashes() and gives the existing
 *    surface or app colour back; an add after a skin's init() is recorded in
 *    lateThemeEntries().
 *
 *  The entries are process-global and never removed, so every case adds names
 *  of its own and checks the lists hold (or do not hold) them, never their
 *  sizes. The skins are real TexturedSkins over the StubRenderer, reading a
 *  DefaultSkin.json from a temp dir as tests/unit/skinConfig.cpp's do; a case
 *  that changes the global surfaces restores them through test::SurfaceSnapshot.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/platforms/commonPlatform.h>
#include <gweni/skins/textured/texturedSkin.h>
#include <gweni/skins/textured/themeEntries.h>
#include <gweni/tools/themeEditor.h>
#include <gweni/utils/filesystem.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>

using namespace gweni;

namespace tokyonight=gweni::skin::textured::tokyonight;
using gweni::skin::textured::TexturedSkin;
using gweni::skin::textured::addSurface;
using gweni::skin::textured::addTextColor;

namespace
{

//! A fresh directory under the temp dir, removed again on destruction.
struct TempDir
{
    TempDir():
        path(fs::temp_directory_path()/("gweni_themeEntries_"+std::to_string(getpid())))
    {
        fs::remove_all(path);
        fs::create_directories(path);
    }

    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }

    std::string write(const std::string &name, const std::string &text) const
    {
        std::ofstream file(path/name, std::ios::binary);
        file<<text;
        return (path/name).string();
    }

    fs::path path;
};

//! Captures what is written to std::cerr while it is alive.
struct CerrCapture
{
    CerrCapture(): old(std::cerr.rdbuf(buffer.rdbuf())) {}
    ~CerrCapture() { std::cerr.rdbuf(old); }

    std::ostringstream buffer;
    std::streambuf *old;
};

bool holds(const std::vector<std::string> &list, const std::string &name)
{
    return std::find(list.begin(), list.end(), name) != list.end();
}

const tokyonight::Surface Plain{Color(10, 20, 30), Color(10, 20, 30), Color(40, 50, 60), 3.0f, 1.0f};

}//namespace

TEST_CASE("Theme entries: a skin config's theme sets an app surface and text colour through init()")
{
    TempDir dir;
    platform::CurrentPath paths(dir.path.string());
    test::StubRenderer renderer(paths);
    test::SurfaceSnapshot surfaces;

    tokyonight::Surface &surface=addSurface("ThemeEntryInitSurface", Plain);
    const Color &text=addTextColor("ThemeEntryInitText", Color(1, 2, 3));
    const Color &unset=addTextColor("ThemeEntryInitUnset", Color(4, 5, 6));

    TexturedSkin skin(&renderer);

    // what a skin's init() sets back to its default before its theme
    *skin.textColorRegistry().at("ThemeEntryInitUnset")=Color(99, 99, 99);

    dir.write("DefaultSkin.json",
        "{\"theme\": {\"surfaces\": {\"ThemeEntryInitSurface\": {\"top\": [200, 100, 50], \"bottom\": [201, 101, 51],"
        " \"border\": [7, 8, 9, 10], \"radius\": 5, \"borderWidth\": 2}},"
        " \"textColors\": {\"ThemeEntryInitText\": [11, 12, 13, 14]}}}\n");
    {
        CerrCapture capture;
        skin.init("DefaultSkin.json");
    }

    CHECK((surface.top == Color(200, 100, 50)));
    CHECK((surface.bottom == Color(201, 101, 51)));
    CHECK((surface.border == Color(7, 8, 9, 10)));
    CHECK(surface.radius == doctest::Approx(5.0f));
    CHECK(surface.borderWidth == doctest::Approx(2.0f));
    CHECK((text == Color(11, 12, 13, 14)));
    CHECK((unset == Color(4, 5, 6)));
    // the registries hold the entries the references are
    CHECK((tokyonight::surfaceRegistry().at("ThemeEntryInitSurface") == &surface));
    CHECK((skin.textColorRegistry().at("ThemeEntryInitText") == &text));
}

TEST_CASE("Theme entries: loadThemeFile sets them, themeJson writes them and applyTheme gives them back")
{
    TempDir dir;
    platform::CurrentPath paths(dir.path.string());
    test::StubRenderer renderer(paths);
    test::SurfaceSnapshot surfaces;

    tokyonight::Surface &surface=addSurface("ThemeEntryFileSurface", Plain);
    const Color &text=addTextColor("ThemeEntryFileText", Color(1, 2, 3));
    TexturedSkin skin(&renderer);

    const TexturedSkin::ThemeValues before=skin.captureTheme();

    REQUIRE(before.surfaces.count("ThemeEntryFileSurface") == 1);
    REQUIRE(before.textColors.count("ThemeEntryFileText") == 1);

    const std::string path=dir.write("theme.json",
        "{\"surfaces\": {\"ThemeEntryFileSurface\": {\"top\": [90, 91, 92]}},"
        " \"textColors\": {\"ThemeEntryFileText\": [93, 94, 95]}}\n");

    REQUIRE(skin.loadThemeFile(path));
    CHECK((surface.top == Color(90, 91, 92)));
    CHECK((surface.bottom == Plain.bottom));
    CHECK((text == Color(93, 94, 95)));

    const std::string json=skin.themeJson();

    CHECK(json.find("\"ThemeEntryFileSurface\"") != std::string::npos);
    CHECK(json.find("\"ThemeEntryFileText\": [93,94,95]") != std::string::npos);

    skin.applyTheme(before);
    CHECK((surface.top == Plain.top));
    CHECK((text == Color(1, 2, 3)));
}

TEST_CASE("Theme entries: a strict theme leaves unset app entries magenta and names them")
{
    TempDir dir;
    platform::CurrentPath paths(dir.path.string());
    test::StubRenderer renderer(paths);
    test::SurfaceSnapshot surfaces;

    tokyonight::Surface &surface=addSurface("ThemeEntryStrictSurface", Plain);
    const Color &text=addTextColor("ThemeEntryStrictText", Color(1, 2, 3));
    TexturedSkin skin(&renderer);

    dir.write("DefaultSkin.json", "{\"theme\": {\"strict\": true}}\n");

    std::string message;
    {
        CerrCapture capture;
        skin.init("DefaultSkin.json");
        message=capture.buffer.str();
    }

    INFO("stderr: ", message);
    CHECK((surface.top == colors::Missing));
    CHECK((surface.border == colors::MissingDark));
    CHECK((text == colors::Missing));

    const std::string surfaceCount=std::to_string(tokyonight::surfaceRegistry().size());
    const std::string textCount=std::to_string(skin.textColorRegistry().size());

    CHECK(message.find("theme strict: "+surfaceCount+" of "+surfaceCount+" surfaces not set: ") != std::string::npos);
    CHECK(message.find("theme strict: "+textCount+" of "+textCount+" text colors not set: ") != std::string::npos);
    CHECK(message.find("ThemeEntryStrictSurface") != std::string::npos);
    CHECK(message.find("ThemeEntryStrictText") != std::string::npos);
}

TEST_CASE("Theme entries: the ThemeEditor lists an app surface and text colour")
{
    test::SurfaceSnapshot surfaces;
    addSurface("ThemeEntryEditorSurface", Plain);
    addTextColor("ThemeEntryEditorText", Color(1, 2, 3));

    test::StubRenderer renderer;
    TexturedSkin skin(&renderer);
    skin.setThemeColors();
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(1024, 768);

    tools::ThemeEditor *editor=tools::ThemeEditor::open(canvas);

    canvas->updateCanvas();
    canvas->renderCanvas();

    tools::ThemeEditorNode *node=editor->surfaceNode("ThemeEntryEditorSurface");

    REQUIRE(node != nullptr);
    CHECK(node->getTitle() == "ThemeEntryEditorSurface");

    tools::ThemeEditorNode *text=editor->textColorsNode();

    text->open();
    canvas->updateCanvas();
    canvas->renderCanvas();

    bool listed=false;

    for(controls::PropertyRow *row : text->rows())
        listed=listed || (row->getLabel()->getText() == "ThemeEntryEditorText");
    CHECK(listed);

    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
    delete canvas;
}

TEST_CASE("Theme entries: a taken name is recorded and gives the existing entry back")
{
    test::SurfaceSnapshot surfaces;

    tokyonight::Surface &first=addSurface("ThemeEntryTakenSurface", Plain);
    const Color &firstText=addTextColor("ThemeEntryTakenText", Color(1, 2, 3));

    REQUIRE_FALSE(holds(skin::textured::themeEntryNameClashes(), "ThemeEntryTakenSurface"));
    REQUIRE_FALSE(holds(skin::textured::themeEntryNameClashes(), "ThemeEntryTakenText"));

    CerrCapture capture;
    tokyonight::Surface &again=addSurface("ThemeEntryTakenSurface", tokyonight::Surface{});
    const Color &againText=addTextColor("ThemeEntryTakenText", Color(7, 7, 7));

    CHECK((&again == &first));
    CHECK((&againText == &firstText));
    CHECK((firstText == Color(1, 2, 3)));
    CHECK(holds(skin::textured::themeEntryNameClashes(), "ThemeEntryTakenSurface"));
    CHECK(holds(skin::textured::themeEntryNameClashes(), "ThemeEntryTakenText"));

    // gweni's own names are taken too
    CHECK((&addSurface("ButtonNormal", Plain) == &tokyonight::ButtonNormal));
    CHECK(holds(skin::textured::themeEntryNameClashes(), "ButtonNormal"));
    addTextColor("LabelDefault", Color(1, 2, 3));
    CHECK(holds(skin::textured::themeEntryNameClashes(), "LabelDefault"));

    // an entry keeps its place as more are added
    for(int i=0; i < 64; ++i)
        addSurface("ThemeEntryFiller"+std::to_string(i), Plain);
    CHECK((tokyonight::surfaceRegistry().at("ThemeEntryTakenSurface") == &first));
}

TEST_CASE("Theme entries: an add after a skin's init() is recorded")
{
    TempDir dir;
    platform::CurrentPath paths(dir.path.string());
    test::StubRenderer renderer(paths);
    test::SurfaceSnapshot surfaces;
    TexturedSkin skin(&renderer);

    dir.write("DefaultSkin.json", "{}\n");
    {
        CerrCapture capture;
        skin.init("DefaultSkin.json");
    }

    CerrCapture capture;
    tokyonight::Surface &surface=addSurface("ThemeEntryLateSurface", Plain);
    const Color &text=addTextColor("ThemeEntryLateText", Color(1, 2, 3));

    CHECK(holds(skin::textured::lateThemeEntries(), "ThemeEntryLateSurface"));
    CHECK(holds(skin::textured::lateThemeEntries(), "ThemeEntryLateText"));
    // the defaults until a theme is loaded
    CHECK((surface.top == Plain.top));
    CHECK((text == Color(1, 2, 3)));
}
