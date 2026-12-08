/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/keyBinding.h>

#include <cctype>
#include <vector>

namespace gweni
{

namespace
{

struct ModName
{
    int bit;
    const char *name;
};

// toText()'s order.
const ModName ModNames[]=
{
    {rawkeys::ModControl, "Ctrl"},
    {rawkeys::ModShift, "Shift"},
    {rawkeys::ModAlt, "Alt"},
    {rawkeys::ModSuper, "Super"}
};

const char *const MouseNames[]={"", "Left mouse", "Right mouse", "Middle mouse"};

std::string lower(const std::string &text)
{
    std::string out=text;

    for(char &c:out)
        c=(char)std::tolower((unsigned char)c);
    return out;
}

// " ctrl " -> "ctrl"
std::string trimmed(const std::string &text)
{
    size_t begin=0;
    size_t end=text.size();

    while((begin < end) && std::isspace((unsigned char)text[begin]))
        ++begin;
    while((end > begin) && std::isspace((unsigned char)text[end-1]))
        --end;
    return text.substr(begin, end-begin);
}

int modifierFromName(const std::string &part)
{
    if((part == "ctrl") || (part == "control"))
        return rawkeys::ModControl;
    if(part == "shift")
        return rawkeys::ModShift;
    if(part == "alt")
        return rawkeys::ModAlt;
    if((part == "super") || (part == "cmd") || (part == "command") || (part == "meta") || (part == "win"))
        return rawkeys::ModSuper;
    return 0;
}

// "left-bracket" -> "Left-Bracket"
std::string displayKeyName(int key)
{
    std::string name=rawkeys::name(key);
    bool wordStart=true;

    for(char &c:name)
    {
        if(wordStart)
            c=(char)std::toupper((unsigned char)c);
        wordStart=(c == '-');
    }
    return name;
}

int keyFromName(const std::string &part)
{
    if(part == "enter")
        return rawkeys::Enter;
    if(part == "esc")
        return rawkeys::Escape;
    for(int key=rawkeys::Unknown+1; key < rawkeys::Count; ++key)
    {
        if(part == rawkeys::name(key))
            return key;
    }
    return rawkeys::Unknown;
}

}//namespace

KeyBinding KeyBinding::ofKey(int key, int mods)
{
    KeyBinding binding;

    if((key <= rawkeys::Unknown) || (key >= rawkeys::Count) || isModifierKey(key))
        return binding;
    binding.key=key;
    binding.mods=mods&ModMask;
    return binding;
}

KeyBinding KeyBinding::ofMouse(Mouse button, int mods)
{
    KeyBinding binding;

    if(button == Mouse::None)
        return binding;
    binding.mouse=button;
    binding.mods=mods&ModMask;
    return binding;
}

bool KeyBinding::isModifierKey(int key)
{
    return modifierBit(key) != 0;
}

int KeyBinding::modifierBit(int key)
{
    switch(key)
    {
    case rawkeys::LeftShift:
    case rawkeys::RightShift:
        return rawkeys::ModShift;
    case rawkeys::LeftControl:
    case rawkeys::RightControl:
        return rawkeys::ModControl;
    case rawkeys::LeftAlt:
    case rawkeys::RightAlt:
        return rawkeys::ModAlt;
    case rawkeys::LeftSuper:
    case rawkeys::RightSuper:
        return rawkeys::ModSuper;
    default:
        return 0;
    }
}

std::string KeyBinding::toText() const
{
    if(isNone())
        return "None";

    std::string text;

    for(const ModName &mod:ModNames)
    {
        if(mods&mod.bit)
        {
            text+=mod.name;
            text+='+';
        }
    }
    if(isMouse())
        text+=MouseNames[(int)mouse];
    else
        text+=displayKeyName(key);
    return text;
}

std::optional<KeyBinding> KeyBinding::fromText(const std::string &text)
{
    std::string whole=lower(trimmed(text));

    if(whole.empty())
        return std::nullopt;
    if(whole == "none")
        return KeyBinding();

    // Split on '+'; a key named "+" is "kp-add", so a '+' is always a joint.
    std::vector<std::string> parts;
    size_t start=0;

    for(;;)
    {
        size_t plus=whole.find('+', start);
        std::string part=trimmed(whole.substr(start, (plus == std::string::npos)?std::string::npos:plus-start));

        if(part.empty())
            return std::nullopt;
        parts.push_back(part);
        if(plus == std::string::npos)
            break;
        start=plus+1;
    }

    int mods=0;

    for(size_t i=0; i+1 < parts.size(); ++i)
    {
        int bit=modifierFromName(parts[i]);

        if(bit == 0)
            return std::nullopt;
        mods|=bit;
    }

    const std::string &last=parts.back();

    for(int button=(int)Mouse::Left; button <= (int)Mouse::Middle; ++button)
    {
        if(last == lower(MouseNames[button]))
            return ofMouse((Mouse)button, mods);
    }

    int key=keyFromName(last);

    if((key == rawkeys::Unknown) || isModifierKey(key))
        return std::nullopt;
    return ofKey(key, mods);
}

}//namespace gweni
