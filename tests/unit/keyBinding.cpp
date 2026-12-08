/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::KeyBinding (gweni/keyBinding.h), the value a KeyBindingEditor holds:
 *  - toText() names the modifiers in the order Ctrl, Shift, Alt, Super
 *    whatever order they were given in, then the key by its capitalised
 *    rawkeys::name() or the button ("Ctrl+Shift+P", "F5", "Middle mouse"),
 *    and None as "None";
 *  - fromText() reads toText() back for every raw key but the modifier keys,
 *    alone and with every set of modifiers, and every mouse button;
 *  - fromText() takes any case, spaces round the parts and the aliases
 *    (Control, Cmd, Command, Meta, Win, Enter, Esc, a key's raw name), and
 *    refuses empty text, an unknown key, a modifier as the key, a non-modifier
 *    before the last part and an empty part;
 *  - ofKey() refuses a modifier key, Unknown and a key out of range (None),
 *    and both makers keep only the four modifier bits.
 */
#include <gweni/keyBinding.h>

#include <doctest/doctest.h>

using namespace gweni;

TEST_CASE("KeyBinding: toText names the modifiers in one order, then the key or button")
{
    CHECK(KeyBinding().toText() == "None");
    CHECK(KeyBinding::ofKey(rawkeys::P, rawkeys::ModShift|rawkeys::ModControl).toText() == "Ctrl+Shift+P");
    CHECK(KeyBinding::ofKey(rawkeys::F5).toText() == "F5");
    CHECK(KeyBinding::ofKey(rawkeys::LeftBracket, rawkeys::ModAlt).toText() == "Alt+Left-Bracket");
    CHECK(KeyBinding::ofKey(rawkeys::KpEnter).toText() == "Kp-Enter");
    CHECK(KeyBinding::ofKey(rawkeys::Digit1, rawkeys::ModSuper|rawkeys::ModAlt).toText() == "Alt+Super+1");
    CHECK(KeyBinding::ofMouse(KeyBinding::Mouse::Middle).toText() == "Middle mouse");
    CHECK(KeyBinding::ofMouse(KeyBinding::Mouse::Left, rawkeys::ModControl).toText() == "Ctrl+Left mouse");
    CHECK(KeyBinding::ofMouse(KeyBinding::Mouse::Right).toText() == "Right mouse");
}

TEST_CASE("KeyBinding: fromText reads toText back for every key, modifier set and button")
{
    for(int mods=0; mods <= KeyBinding::ModMask; ++mods)
    {
        for(int key=rawkeys::Unknown+1; key < rawkeys::Count; ++key)
        {
            if(KeyBinding::isModifierKey(key))
                continue;

            KeyBinding binding=KeyBinding::ofKey(key, mods);

            REQUIRE(binding.isKey());
            std::optional<KeyBinding> back=KeyBinding::fromText(binding.toText());

            INFO(binding.toText());
            REQUIRE(back.has_value());
            CHECK(*back == binding);
        }
        for(int button=(int)KeyBinding::Mouse::Left; button <= (int)KeyBinding::Mouse::Middle; ++button)
        {
            KeyBinding binding=KeyBinding::ofMouse((KeyBinding::Mouse)button, mods);
            std::optional<KeyBinding> back=KeyBinding::fromText(binding.toText());

            INFO(binding.toText());
            REQUIRE(back.has_value());
            CHECK(*back == binding);
        }
    }

    std::optional<KeyBinding> none=KeyBinding::fromText("None");

    REQUIRE(none.has_value());
    CHECK(none->isNone());
}

TEST_CASE("KeyBinding: fromText takes any case, spaces and the aliases")
{
    KeyBinding ctrlShiftP=KeyBinding::ofKey(rawkeys::P, rawkeys::ModControl|rawkeys::ModShift);

    CHECK(KeyBinding::fromText("ctrl+shift+p") == ctrlShiftP);
    CHECK(KeyBinding::fromText("Shift+Control+P") == ctrlShiftP);
    CHECK(KeyBinding::fromText("  CTRL + shift +P ") == ctrlShiftP);
    CHECK(KeyBinding::fromText("cmd+s") == KeyBinding::ofKey(rawkeys::S, rawkeys::ModSuper));
    CHECK(KeyBinding::fromText("Command+S") == KeyBinding::ofKey(rawkeys::S, rawkeys::ModSuper));
    CHECK(KeyBinding::fromText("meta+s") == KeyBinding::ofKey(rawkeys::S, rawkeys::ModSuper));
    CHECK(KeyBinding::fromText("Win+S") == KeyBinding::ofKey(rawkeys::S, rawkeys::ModSuper));
    CHECK(KeyBinding::fromText("Enter") == KeyBinding::ofKey(rawkeys::Enter));
    CHECK(KeyBinding::fromText("return") == KeyBinding::ofKey(rawkeys::Enter));
    CHECK(KeyBinding::fromText("Esc") == KeyBinding::ofKey(rawkeys::Escape));
    CHECK(KeyBinding::fromText("alt+left-bracket") == KeyBinding::ofKey(rawkeys::LeftBracket, rawkeys::ModAlt));
    CHECK(KeyBinding::fromText("MIDDLE MOUSE") == KeyBinding::ofMouse(KeyBinding::Mouse::Middle));
    CHECK(KeyBinding::fromText("none") == KeyBinding());
}

TEST_CASE("KeyBinding: fromText refuses what is no binding")
{
    CHECK_FALSE(KeyBinding::fromText("").has_value());
    CHECK_FALSE(KeyBinding::fromText("   ").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl+").has_value());
    CHECK_FALSE(KeyBinding::fromText("+P").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl++P").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl+Shift").has_value());
    CHECK_FALSE(KeyBinding::fromText("Right-Control").has_value());
    CHECK_FALSE(KeyBinding::fromText("P+Ctrl").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl+F13").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl+unknown").has_value());
    CHECK_FALSE(KeyBinding::fromText("Ctrl+None").has_value());
    CHECK_FALSE(KeyBinding::fromText("Fourth mouse").has_value());
}

TEST_CASE("KeyBinding: the makers refuse modifier keys and keep the four modifier bits")
{
    CHECK(KeyBinding::ofKey(rawkeys::LeftShift).isNone());
    CHECK(KeyBinding::ofKey(rawkeys::RightSuper, rawkeys::ModControl).isNone());
    CHECK(KeyBinding::ofKey(rawkeys::Unknown).isNone());
    CHECK(KeyBinding::ofKey(rawkeys::Count).isNone());
    CHECK(KeyBinding::ofKey(-1).isNone());
    CHECK(KeyBinding::ofKey(rawkeys::RightSuper, rawkeys::ModControl) == KeyBinding());
    CHECK(KeyBinding::ofMouse(KeyBinding::Mouse::None, rawkeys::ModAlt) == KeyBinding());
    CHECK(KeyBinding::ofKey(rawkeys::A, 0xff).mods == KeyBinding::ModMask);
    CHECK(KeyBinding::ofMouse(KeyBinding::Mouse::Right, 0xf0|rawkeys::ModAlt).mods == rawkeys::ModAlt);

    CHECK(KeyBinding::modifierBit(rawkeys::RightAlt) == rawkeys::ModAlt);
    CHECK(KeyBinding::modifierBit(rawkeys::LeftControl) == rawkeys::ModControl);
    CHECK(KeyBinding::modifierBit(rawkeys::A) == 0);
}
