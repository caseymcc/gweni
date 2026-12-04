/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/skins/textured/controlRenderer.h>

#include <algorithm>
#include <iostream>

namespace gweni
{
namespace skin
{
namespace textured
{

namespace
{

//! One renderer of the registry: the type name it draws and what makes it.
struct ControlEntry
{
    std::string name;
    ControlFactoryFunc func;
    //! Whether create() has handed a renderer of this entry to a control.
    bool handedOut=false;
};

// Construct-on-first-use: the registry and the reports are alive before any
// static self-registration initializer (in another TU) touches them.
std::vector<ControlEntry> &entries()
{
    static std::vector<ControlEntry> table;
    return table;
}

std::vector<std::string> &duplicates()
{
    static std::vector<std::string> names;
    return names;
}

std::vector<std::string> &unknownReplacements()
{
    static std::vector<std::string> names;
    return names;
}

std::vector<std::string> &lateReplacements()
{
    static std::vector<std::string> names;
    return names;
}

ControlEntry *find(const std::string &name)
{
    std::vector<ControlEntry> &table=entries();
    auto iter=std::find_if(table.begin(), table.end(),
        [&name](const ControlEntry &entry){ return entry.name == name; });

    return (iter == table.end())?nullptr:&*iter;
}

//! Adds \p name to \p list unless it is there; whether it was added.
bool note(std::vector<std::string> &list, const std::string &name)
{
    if(std::find(list.begin(), list.end(), name) != list.end())
        return false;
    list.push_back(name);
    return true;
}

}//namespace

std::unique_ptr<Control> ControlFactory::create(TexturedSkin *skin, const std::string &typeName)
{
    ControlEntry *entry=find(typeName);

    if(!entry)
        return std::unique_ptr<Control>();

    std::unique_ptr<Control> control=entry->func(skin);

    if(!control || (control->getTypeName() != typeName))
        return std::unique_ptr<Control>();

    entry->handedOut=true;
    return control;
}

bool ControlFactory::add(const std::string &name, ControlFactoryFunc func)
{
    ControlEntry *entry=find(name);

    if(!entry)
    {
        entries().push_back(ControlEntry{name, func});
        return true;
    }
    if(entry->func == func)
        return true;

    if(note(duplicates(), name))
        std::cerr<<"gweni: two renderers named "<<name<<"\n";
    return false;
}

void ControlFactory::replace(const std::string &name, ControlFactoryFunc func)
{
    ControlEntry *entry=find(name);

    if(!entry)
    {
        if(note(unknownReplacements(), name))
            std::cerr<<"gweni: replaceRenderer: no renderer named "<<name<<" to replace\n";
        entries().push_back(ControlEntry{name, func});
        return;
    }
    if(entry->func == func)
        return;

    if(entry->handedOut && note(lateReplacements(), name))
        std::cerr<<"gweni: replaceRenderer: the renderer named "<<name
            <<" was replaced after it was handed to a control; the controls made before keep the old one\n";

    entry->func=func;
    entry->handedOut=false;
}

std::vector<std::string> duplicateRenderers()
{
    return duplicates();
}

std::vector<std::string> unknownRendererReplacements()
{
    return unknownReplacements();
}

std::vector<std::string> lateRendererReplacements()
{
    return lateReplacements();
}

}//namespace textured
}//namespace skin
}//namespace gweni
