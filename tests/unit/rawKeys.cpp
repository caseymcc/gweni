/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The raw keys' identity (gweni/platforms/inputEvent.h, rawkeys::), the set
 *  a control that asks for raw keys sees (docs/architecture.md -> "The raw
 *  key path"):
 *  - every raw key but Unknown has a name of its own, and rawkeys::name()
 *    gives "unknown" for Unknown and anything out of range;
 *  - input::GLFW3::rawKeyCode() takes each GLFW key code to the raw key it
 *    names (F1..F12, Insert, the keypad, letters, digits, punctuation, the
 *    left and right modifiers apart), every raw key but Unknown from exactly
 *    one GLFW code, and anything else (GLFW_KEY_UNKNOWN, F13..F25, codes
 *    GLFW does not use) to Unknown;
 *  - the names a script gives keys (app/keys.cpp, ControlTest's --key and
 *    app::Headless::key()) take every raw key's name to the GLFW code that is
 *    that raw key, and parse a chord on one (ctrl+c, alt+x, shift+f1);
 *  - what was there keeps its value and behaviour: keys:: has its codes,
 *    translateKeyCode() maps the GLFW keys it mapped as before and nothing
 *    else, and the named keys before this change keep their codes.
 *  app/keys.cpp is compiled into gweni_unit_tests (tests/CMakeLists.txt): it
 *  takes GLFW's headers only.
 */
#include <gweni/app/keys.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/inputEvent.h>

#include <doctest/doctest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace gweni;

namespace
{

// Every GLFW key code with the raw key it is.
const std::vector<std::pair<int, int>> &glfwRawKeys()
{
    static const std::vector<std::pair<int, int>> table=[]
    {
        std::vector<std::pair<int, int>> keys=
        {
            {GLFW_KEY_SPACE, rawkeys::Space}, {GLFW_KEY_APOSTROPHE, rawkeys::Apostrophe},
            {GLFW_KEY_COMMA, rawkeys::Comma}, {GLFW_KEY_MINUS, rawkeys::Minus},
            {GLFW_KEY_PERIOD, rawkeys::Period}, {GLFW_KEY_SLASH, rawkeys::Slash},
            {GLFW_KEY_SEMICOLON, rawkeys::Semicolon}, {GLFW_KEY_EQUAL, rawkeys::Equal},
            {GLFW_KEY_LEFT_BRACKET, rawkeys::LeftBracket}, {GLFW_KEY_BACKSLASH, rawkeys::Backslash},
            {GLFW_KEY_RIGHT_BRACKET, rawkeys::RightBracket}, {GLFW_KEY_GRAVE_ACCENT, rawkeys::GraveAccent},
            {GLFW_KEY_WORLD_1, rawkeys::World1}, {GLFW_KEY_WORLD_2, rawkeys::World2},
            {GLFW_KEY_ESCAPE, rawkeys::Escape}, {GLFW_KEY_ENTER, rawkeys::Enter},
            {GLFW_KEY_TAB, rawkeys::Tab}, {GLFW_KEY_BACKSPACE, rawkeys::Backspace},
            {GLFW_KEY_INSERT, rawkeys::Insert}, {GLFW_KEY_DELETE, rawkeys::Delete},
            {GLFW_KEY_RIGHT, rawkeys::Right}, {GLFW_KEY_LEFT, rawkeys::Left},
            {GLFW_KEY_DOWN, rawkeys::Down}, {GLFW_KEY_UP, rawkeys::Up},
            {GLFW_KEY_PAGE_UP, rawkeys::PageUp}, {GLFW_KEY_PAGE_DOWN, rawkeys::PageDown},
            {GLFW_KEY_HOME, rawkeys::Home}, {GLFW_KEY_END, rawkeys::End},
            {GLFW_KEY_CAPS_LOCK, rawkeys::CapsLock}, {GLFW_KEY_SCROLL_LOCK, rawkeys::ScrollLock},
            {GLFW_KEY_NUM_LOCK, rawkeys::NumLock}, {GLFW_KEY_PRINT_SCREEN, rawkeys::PrintScreen},
            {GLFW_KEY_PAUSE, rawkeys::Pause},
            {GLFW_KEY_KP_DECIMAL, rawkeys::KpDecimal}, {GLFW_KEY_KP_DIVIDE, rawkeys::KpDivide},
            {GLFW_KEY_KP_MULTIPLY, rawkeys::KpMultiply}, {GLFW_KEY_KP_SUBTRACT, rawkeys::KpSubtract},
            {GLFW_KEY_KP_ADD, rawkeys::KpAdd}, {GLFW_KEY_KP_ENTER, rawkeys::KpEnter},
            {GLFW_KEY_KP_EQUAL, rawkeys::KpEqual},
            {GLFW_KEY_LEFT_SHIFT, rawkeys::LeftShift}, {GLFW_KEY_LEFT_CONTROL, rawkeys::LeftControl},
            {GLFW_KEY_LEFT_ALT, rawkeys::LeftAlt}, {GLFW_KEY_LEFT_SUPER, rawkeys::LeftSuper},
            {GLFW_KEY_RIGHT_SHIFT, rawkeys::RightShift}, {GLFW_KEY_RIGHT_CONTROL, rawkeys::RightControl},
            {GLFW_KEY_RIGHT_ALT, rawkeys::RightAlt}, {GLFW_KEY_RIGHT_SUPER, rawkeys::RightSuper},
            {GLFW_KEY_MENU, rawkeys::Menu},
        };

        for(int i=0; i < 10; ++i)
        {
            keys.push_back({GLFW_KEY_0+i, rawkeys::Digit0+i});
            keys.push_back({GLFW_KEY_KP_0+i, rawkeys::Kp0+i});
        }
        for(int i=0; i < 26; ++i)
            keys.push_back({GLFW_KEY_A+i, rawkeys::A+i});
        for(int i=0; i < 12; ++i)
            keys.push_back({GLFW_KEY_F1+i, rawkeys::F1+i});
        return keys;
    }();
    return table;
}

}//namespace

TEST_CASE("Raw keys: every raw key has a name of its own")
{
    std::set<std::string> names;

    for(int key=rawkeys::Unknown+1; key < rawkeys::Count; ++key)
    {
        const std::string name=rawkeys::name(key);

        CAPTURE(key);
        CHECK(!name.empty());
        CHECK(name != "unknown");
        CHECK(names.insert(name).second);
    }

    CHECK(std::string(rawkeys::name(rawkeys::Unknown)) == "unknown");
    CHECK(std::string(rawkeys::name(-1)) == "unknown");
    CHECK(std::string(rawkeys::name(rawkeys::Count)) == "unknown");
    CHECK(std::string(rawkeys::name(rawkeys::F1)) == "f1");
    CHECK(std::string(rawkeys::name(rawkeys::F12)) == "f12");
    CHECK(std::string(rawkeys::name(rawkeys::Insert)) == "insert");
    CHECK(std::string(rawkeys::name(rawkeys::Kp7)) == "kp-7");
    CHECK(std::string(rawkeys::name(rawkeys::C)) == "c");
    CHECK(std::string(rawkeys::name(rawkeys::Digit3)) == "3");
}

TEST_CASE("Raw keys: the GLFW translator names every key, each raw key from one GLFW code")
{
    for(const auto &entry : glfwRawKeys())
    {
        CAPTURE(entry.first);
        CHECK(input::GLFW3::rawKeyCode(entry.first) == entry.second);
    }

    // every GLFW code: each raw key but Unknown comes from exactly one
    std::vector<int> sources(rawkeys::Count, 0);

    for(int code=-1; code <= GLFW_KEY_LAST+1; ++code)
    {
        const int raw=input::GLFW3::rawKeyCode(code);

        CAPTURE(code);
        REQUIRE(raw >= rawkeys::Unknown);
        REQUIRE(raw < rawkeys::Count);
        ++sources[raw];
    }
    for(int key=rawkeys::Unknown+1; key < rawkeys::Count; ++key)
    {
        CAPTURE(rawkeys::name(key));
        CHECK(sources[key] == 1);
    }

    CHECK(input::GLFW3::rawKeyCode(GLFW_KEY_UNKNOWN) == rawkeys::Unknown);
    CHECK(input::GLFW3::rawKeyCode(GLFW_KEY_F13) == rawkeys::Unknown);
    CHECK(input::GLFW3::rawKeyCode(GLFW_KEY_F25) == rawkeys::Unknown);
    CHECK(input::GLFW3::rawKeyCode(GLFW_KEY_LAST+1) == rawkeys::Unknown);
}

TEST_CASE("Raw keys: a script names every raw key as rawkeys::name() does")
{
    for(int key=rawkeys::Unknown+1; key < rawkeys::Count; ++key)
    {
        int code=GLFW_KEY_UNKNOWN;

        CAPTURE(rawkeys::name(key));
        REQUIRE(app::keyCode(rawkeys::name(key), code));
        CHECK(input::GLFW3::rawKeyCode(code) == key);
    }

    int none=GLFW_KEY_UNKNOWN;

    CHECK(!app::keyCode("unknown", none));

    // a chord on one of them: the modifiers down in order, the key down and
    // up with their bits, the modifiers up in reverse
    app::Chord chord;
    std::string bad;

    REQUIRE(app::parseChord("ctrl+shift+f1", chord, bad) == app::ChordError::None);
    REQUIRE(chord.strokes.size() == 6);
    CHECK(chord.strokes[2].key == GLFW_KEY_F1);
    CHECK(chord.strokes[2].action == GLFW_PRESS);
    CHECK(chord.strokes[2].mods == (GLFW_MOD_CONTROL | GLFW_MOD_SHIFT));
    CHECK(chord.strokes[3].action == GLFW_RELEASE);

    REQUIRE(app::parseChord("alt+x", chord, bad) == app::ChordError::None);
    REQUIRE(chord.strokes.size() == 4);
    CHECK(chord.strokes[1].key == GLFW_KEY_X);
    CHECK(chord.strokes[1].mods == GLFW_MOD_ALT);

    REQUIRE(app::parseChord("ctrl+c", chord, bad) == app::ChordError::None);
    CHECK(chord.strokes[1].key == GLFW_KEY_C);

    REQUIRE(app::parseChord("insert", chord, bad) == app::ChordError::None);
    REQUIRE(chord.strokes.size() == 2);
    CHECK(chord.strokes[0].key == GLFW_KEY_INSERT);

    REQUIRE(app::parseChord("ctrl+kp-add", chord, bad) == app::ChordError::None);
    CHECK(chord.strokes[1].key == GLFW_KEY_KP_ADD);
}

TEST_CASE("Raw keys: keys::, its translation and the script's old names are as they were")
{
    // the translated set keeps every value
    CHECK(keys::Invalid == 0);
    CHECK(keys::Return == 1);
    CHECK(keys::Backspace == 2);
    CHECK(keys::Delete == 3);
    CHECK(keys::Left == 4);
    CHECK(keys::Right == 5);
    CHECK(keys::Shift == 6);
    CHECK(keys::Tab == 7);
    CHECK(keys::Space == 8);
    CHECK(keys::Home == 9);
    CHECK(keys::End == 10);
    CHECK(keys::Control == 11);
    CHECK(keys::Up == 12);
    CHECK(keys::Down == 13);
    CHECK(keys::Escape == 14);
    CHECK(keys::Alt == 15);
    CHECK(keys::Command == 16);
    CHECK(keys::PageUp == 17);
    CHECK(keys::PageDown == 18);
    CHECK(keys::F4 == 19);
    CHECK(keys::F2 == 20);
    CHECK(keys::KeysCount == 21);

    // and its translation maps exactly the GLFW keys it mapped
    const std::vector<std::pair<int, int>> translated=
    {
        {GLFW_KEY_BACKSPACE, keys::Backspace}, {GLFW_KEY_ENTER, keys::Return},
        {GLFW_KEY_KP_ENTER, keys::Return}, {GLFW_KEY_ESCAPE, keys::Escape},
        {GLFW_KEY_TAB, keys::Tab}, {GLFW_KEY_SPACE, keys::Space},
        {GLFW_KEY_UP, keys::Up}, {GLFW_KEY_DOWN, keys::Down},
        {GLFW_KEY_LEFT, keys::Left}, {GLFW_KEY_RIGHT, keys::Right},
        {GLFW_KEY_HOME, keys::Home}, {GLFW_KEY_END, keys::End},
        {GLFW_KEY_DELETE, keys::Delete}, {GLFW_KEY_PAGE_UP, keys::PageUp},
        {GLFW_KEY_PAGE_DOWN, keys::PageDown}, {GLFW_KEY_F4, keys::F4},
        {GLFW_KEY_F2, keys::F2},
        {GLFW_KEY_LEFT_CONTROL, keys::Control}, {GLFW_KEY_RIGHT_CONTROL, keys::Control},
        {GLFW_KEY_LEFT_ALT, keys::Alt}, {GLFW_KEY_RIGHT_ALT, keys::Alt},
        {GLFW_KEY_LEFT_SHIFT, keys::Shift}, {GLFW_KEY_RIGHT_SHIFT, keys::Shift},
        {GLFW_KEY_LEFT_SUPER, keys::Command}, {GLFW_KEY_RIGHT_SUPER, keys::Command},
    };
    input::GLFW3 glfw;

    for(int code=-1; code <= GLFW_KEY_LAST+1; ++code)
    {
        int expected=keys::Invalid;

        for(const auto &entry : translated)
            if(entry.first == code)
                expected=entry.second;

        CAPTURE(code);
        CHECK(glfw.translateKeyCode(code) == expected);
    }

    // the named keys a script had keep their codes
    const std::vector<std::pair<const char *, int>> named=
    {
        {"return", GLFW_KEY_ENTER}, {"backspace", GLFW_KEY_BACKSPACE},
        {"delete", GLFW_KEY_DELETE}, {"left", GLFW_KEY_LEFT},
        {"right", GLFW_KEY_RIGHT}, {"shift", GLFW_KEY_LEFT_SHIFT},
        {"tab", GLFW_KEY_TAB}, {"space", GLFW_KEY_SPACE},
        {"home", GLFW_KEY_HOME}, {"end", GLFW_KEY_END},
        {"control", GLFW_KEY_LEFT_CONTROL}, {"up", GLFW_KEY_UP},
        {"down", GLFW_KEY_DOWN}, {"escape", GLFW_KEY_ESCAPE},
        {"alt", GLFW_KEY_LEFT_ALT}, {"command", GLFW_KEY_LEFT_SUPER},
        {"kp-enter", GLFW_KEY_KP_ENTER}, {"f9", GLFW_KEY_F9},
        {"f10", GLFW_KEY_F10}, {"f11", GLFW_KEY_F11},
        {"f12", GLFW_KEY_F12}, {"pageup", GLFW_KEY_PAGE_UP},
        {"pagedown", GLFW_KEY_PAGE_DOWN}, {"f4", GLFW_KEY_F4},
    };

    for(const auto &entry : named)
    {
        int code=GLFW_KEY_UNKNOWN;

        CAPTURE(entry.first);
        REQUIRE(app::keyCode(entry.first, code));
        CHECK(code == entry.second);
    }

    // and the table still starts with them, in their order
    REQUIRE(app::namedKeys().size() >= named.size());
    for(size_t i=0; i < named.size(); ++i)
        CHECK(std::string(app::namedKeys()[i].name) == named[i].first);
}
