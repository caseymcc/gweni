/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/skins/textured/themeEntries.h>

#include <algorithm>
#include <deque>
#include <iostream>

namespace gweni
{
namespace skin
{
namespace textured
{

namespace
{

// Construct-on-first-use, so an add from another static initializer finds them;
// deques, so an entry never moves as more are added.
std::deque<tokyonight::Surface> &surfaceStore()
{
    static std::deque<tokyonight::Surface> store;
    return store;
}

std::deque<internal::AppTextColor> &textColorStore()
{
    static std::deque<internal::AppTextColor> store;
    return store;
}

std::vector<std::string> &clashes()
{
    static std::vector<std::string> names;
    return names;
}

std::vector<std::string> &lateNames()
{
    static std::vector<std::string> names;
    return names;
}

bool g_initialized=false;

bool note(std::vector<std::string> &list, const std::string &name)
{
    if(std::find(list.begin(), list.end(), name) != list.end())
        return false;
    list.push_back(name);
    return true;
}

void reportTaken(const char *kind, const std::string &name)
{
    if(note(clashes(), name))
        std::cerr<<"gweni: the theme "<<kind<<" name "<<name<<" is taken; the existing one is used\n";
}

void reportLate(const char *kind, const std::string &name)
{
    if(note(lateNames(), name))
        std::cerr<<"gweni: theme "<<kind<<" "<<name
            <<" added after a skin's init(); it has its default until a theme is loaded\n";
}

}//namespace

tokyonight::Surface &addSurface(const std::string &name, const tokyonight::Surface &defaults)
{
    std::unordered_map<std::string, tokyonight::Surface *> &registry=tokyonight::surfaceRegistry();
    auto found=registry.find(name);

    if(found != registry.end())
    {
        reportTaken("surface", name);
        return *found->second;
    }
    if(g_initialized)
        reportLate("surface", name);

    surfaceStore().push_back(defaults);
    tokyonight::Surface &surface=surfaceStore().back();

    registry.emplace(name, &surface);
    return surface;
}

const gweni::Color &addTextColor(const std::string &name, const gweni::Color &defaultColor)
{
    for(internal::AppTextColor &entry:textColorStore())
    {
        if(entry.name == name)
        {
            reportTaken("text colour", name);
            return entry.value;
        }
    }
    if(internal::isBuiltInTextColorName(name))
    {
        // gweni's own colours are each skin's, so there is no one entry to
        // give back: the caller gets one of its own, out of the registry
        reportTaken("text colour", name);
        static std::deque<gweni::Color> unregistered;
        unregistered.push_back(defaultColor);
        return unregistered.back();
    }
    if(g_initialized)
        reportLate("text colour", name);

    textColorStore().push_back(internal::AppTextColor{name, defaultColor, defaultColor});
    return textColorStore().back().value;
}

std::vector<std::string> themeEntryNameClashes()
{
    return clashes();
}

std::vector<std::string> lateThemeEntries()
{
    return lateNames();
}

namespace internal
{

std::vector<AppTextColor *> appTextColors()
{
    std::vector<AppTextColor *> entries;

    for(AppTextColor &entry:textColorStore())
        entries.push_back(&entry);
    return entries;
}

void markSkinInitialized()
{
    g_initialized=true;
}

void resetAppTextColors()
{
    for(AppTextColor &entry:textColorStore())
        entry.value=entry.defaultValue;
}

}//namespace internal

}//namespace textured
}//namespace skin
}//namespace gweni
