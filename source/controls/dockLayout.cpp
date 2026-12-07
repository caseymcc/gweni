/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/controls/dockLayout.h>

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace gweni
{
namespace controls
{

void DockLayout::clear()
{
    m_nodes.clear();
    m_panelGroup.clear();
    m_hidden.clear();
    m_floating.clear();
    m_root=NoNode;
}

bool DockLayout::empty() const
{
    return (m_root == NoNode) && m_floating.empty();
}

const DockLayout::Node *DockLayout::node(NodeId id) const
{
    const auto found=m_nodes.find(id);
    return (found != m_nodes.end())?&found->second:nullptr;
}

DockLayout::Node *DockLayout::mut(NodeId id)
{
    const auto found=m_nodes.find(id);
    return (found != m_nodes.end())?&found->second:nullptr;
}

const DockLayout::Floating *DockLayout::findFloating(FloatId id) const
{
    for(const Floating &floating:m_floating)
    {
        if(floating.id == id)
            return &floating;
    }
    return nullptr;
}

DockLayout::NodeId DockLayout::treeRoot(NodeId id) const
{
    const Node *at=node(id);

    if(!at)
        return NoNode;
    while(at->parent != NoNode)
    {
        id=at->parent;
        at=node(id);
    }
    return id;
}

DockLayout::FloatId DockLayout::floatingOf(NodeId id) const
{
    const NodeId top=treeRoot(id);

    if(top == NoNode)
        return NoFloat;
    for(const Floating &floating:m_floating)
    {
        if(floating.root == top)
            return floating.id;
    }
    return NoFloat;
}

bool DockLayout::contains(const std::string &panel) const
{
    return m_panelGroup.count(panel) != 0;
}

DockLayout::NodeId DockLayout::groupOf(const std::string &panel) const
{
    const auto found=m_panelGroup.find(panel);
    return (found != m_panelGroup.end())?found->second:NoNode;
}

void DockLayout::collectPanels(NodeId id, std::vector<std::string> &out) const
{
    const Node *at=node(id);

    if(!at)
        return;
    if(at->kind == Kind::Group)
    {
        out.insert(out.end(), at->panels.begin(), at->panels.end());
        return;
    }
    collectPanels(at->children[0], out);
    collectPanels(at->children[1], out);
}

std::vector<std::string> DockLayout::panels() const
{
    std::vector<std::string> out;

    collectPanels(m_root, out);
    for(const Floating &floating:m_floating)
        collectPanels(floating.root, out);
    return out;
}

DockLayout::NodeId DockLayout::newNode(Kind kind)
{
    const NodeId id=m_nextNode++;

    m_nodes[id].kind=kind;
    return id;
}

void DockLayout::replaceInParent(NodeId old, NodeId replacement)
{
    const NodeId parent=node(old)->parent;

    if(parent == NoNode)
    {
        if(m_root == old)
            m_root=replacement;
        else
        {
            for(Floating &floating:m_floating)
            {
                if(floating.root == old)
                    floating.root=replacement;
            }
        }
    }
    else
    {
        Node *split=mut(parent);
        split->children[(split->children[0] == old)?0:1]=replacement;
    }
    if(replacement != NoNode)
        mut(replacement)->parent=parent;
}

void DockLayout::removeEmptyFloating()
{
    m_floating.erase(std::remove_if(m_floating.begin(), m_floating.end(),
        [](const Floating &floating) { return floating.root == NoNode; }), m_floating.end());
}

void DockLayout::detachNode(NodeId id)
{
    const NodeId parent=node(id)->parent;

    if(parent == NoNode)
    {
        replaceInParent(id, NoNode);
        removeEmptyFloating();
        return;
    }

    const Node *split=node(parent);
    const NodeId sibling=split->children[(split->children[0] == id)?1:0];

    replaceInParent(parent, sibling);
    m_nodes.erase(parent);
    mut(id)->parent=NoNode;
}

void DockLayout::detachPanel(const std::string &panel)
{
    const auto found=m_panelGroup.find(panel);

    if(found == m_panelGroup.end())
        return;

    const NodeId groupId=found->second;
    Node *group=mut(groupId);
    const auto at=std::find(group->panels.begin(), group->panels.end(), panel);
    const size_t index=(size_t)(at-group->panels.begin());

    group->panels.erase(at);
    m_panelGroup.erase(found);
    if(group->panels.empty())
    {
        detachNode(groupId);
        m_nodes.erase(groupId);
        return;
    }
    if(group->active == panel)
        group->active=group->panels[std::min(index, group->panels.size()-1)];
}

void DockLayout::insertBeside(NodeId id, NodeId target, DockArea area, float share)
{
    const NodeId splitId=newNode(Kind::Split);
    const bool first=(area == DockArea::Left) || (area == DockArea::Top);

    share=std::clamp(std::isnan(share)?0.5f:share, 0.0f, 1.0f);
    replaceInParent(target, splitId);

    Node *split=mut(splitId);
    split->orientation=((area == DockArea::Left) || (area == DockArea::Right))?
        Orientation::Horizontal:Orientation::Vertical;
    split->children[0]=first?id:target;
    split->children[1]=first?target:id;
    split->fraction=first?share:1.0f-share;
    mut(id)->parent=splitId;
    mut(target)->parent=splitId;
}

bool DockLayout::dock(const std::string &panel, NodeId target, DockArea area, float share, size_t index)
{
    if(panel.empty())
        return false;

    const NodeId old=groupOf(panel);

    if((target == Root) && (m_root == NoNode))
    {
        const NodeId groupId=newNode(Kind::Group);

        detachPanel(panel);
        m_root=groupId;
        mut(groupId)->panels.push_back(panel);
        mut(groupId)->active=panel;
        m_panelGroup[panel]=groupId;
        m_hidden.erase(panel);
        return true;
    }
    if(target == Root)
        target=m_root;

    const Node *at=node(target);

    if(!at)
        return false;
    if(area == DockArea::Center)
    {
        if((at->kind != Kind::Group) || (old == target))
            return false;
        detachPanel(panel);

        Node *group=mut(target);
        index=std::min(index, group->panels.size());
        group->panels.insert(group->panels.begin()+(ptrdiff_t)index, panel);
        group->active=panel;
        m_panelGroup[panel]=target;
        m_hidden.erase(panel);
        return true;
    }
    if((old == target) && (node(old)->panels.size() == 1))
        return false;

    // The new group goes in first and the panel leaves its old place after,
    // so a target that the removal collapses (the split holding the panel's
    // group) has already been put beside the new group.
    const NodeId groupId=newNode(Kind::Group);

    insertBeside(groupId, target, area, share);
    detachPanel(panel);

    Node *group=mut(groupId);
    group->panels.push_back(panel);
    group->active=panel;
    m_panelGroup[panel]=groupId;
    m_hidden.erase(panel);
    return true;
}

bool DockLayout::dockGroup(NodeId groupId, NodeId target, DockArea area, float share)
{
    const Node *group=node(groupId);

    if(!group || (group->kind != Kind::Group))
        return false;
    if(target == Root)
    {
        if(m_root == NoNode)
        {
            detachNode(groupId);
            m_root=groupId;
            return true;
        }
        target=m_root;
    }
    if((target == groupId) || !node(target))
        return false;
    if(area == DockArea::Center)
    {
        Node *into=mut(target);

        if(into->kind != Kind::Group)
            return false;

        const std::vector<std::string> moved=group->panels;
        const std::string active=group->active;

        detachNode(groupId);
        m_nodes.erase(groupId);
        into=mut(target);
        for(const std::string &panel:moved)
        {
            into->panels.push_back(panel);
            m_panelGroup[panel]=target;
        }
        into->active=active;
        return true;
    }
    // The group's own split goes when the group leaves it: beside it means
    // beside what is left of it, the sibling.
    if(target == group->parent)
    {
        const Node *split=node(target);
        target=split->children[(split->children[0] == groupId)?1:0];
    }
    detachNode(groupId);
    insertBeside(groupId, target, area, share);
    return true;
}

DockLayout::FloatId DockLayout::floatPanel(const std::string &panel, const Rect &rect)
{
    if(panel.empty())
        return NoFloat;

    const NodeId old=groupOf(panel);

    if((old != NoNode) && (node(old)->panels.size() == 1) && (node(old)->parent == NoNode) &&
        (floatingOf(old) != NoFloat))
        return NoFloat;

    const NodeId groupId=newNode(Kind::Group);

    detachPanel(panel);

    Node *group=mut(groupId);
    group->panels.push_back(panel);
    group->active=panel;
    m_panelGroup[panel]=groupId;
    m_hidden.erase(panel);

    Floating floating;
    floating.id=m_nextFloat++;
    floating.rect=rect;
    floating.root=groupId;
    m_floating.push_back(floating);
    return floating.id;
}

DockLayout::FloatId DockLayout::floatGroup(NodeId groupId, const Rect &rect)
{
    const Node *group=node(groupId);

    if(!group || (group->kind != Kind::Group))
        return NoFloat;
    if((group->parent == NoNode) && (floatingOf(groupId) != NoFloat))
        return NoFloat;
    detachNode(groupId);

    Floating floating;
    floating.id=m_nextFloat++;
    floating.rect=rect;
    floating.root=groupId;
    m_floating.push_back(floating);
    return floating.id;
}

bool DockLayout::setFloatingRect(FloatId id, const Rect &rect)
{
    for(Floating &floating:m_floating)
    {
        if(floating.id != id)
            continue;
        if(floating.rect == rect)
            return false;
        floating.rect=rect;
        return true;
    }
    return false;
}

bool DockLayout::remove(const std::string &panel)
{
    if(!contains(panel))
        return false;
    detachPanel(panel);
    m_hidden.erase(panel);
    return true;
}

bool DockLayout::setHidden(const std::string &panel, bool hidden)
{
    if(!contains(panel) || (isHidden(panel) == hidden))
        return false;
    if(hidden)
        m_hidden.insert(panel);
    else
        m_hidden.erase(panel);
    return true;
}

bool DockLayout::isHidden(const std::string &panel) const
{
    return m_hidden.count(panel) != 0;
}

bool DockLayout::isShown(NodeId id) const
{
    const Node *at=node(id);

    if(!at)
        return false;
    if(at->kind == Kind::Split)
        return isShown(at->children[0]) || isShown(at->children[1]);
    for(const std::string &panel:at->panels)
    {
        if(!isHidden(panel))
            return true;
    }
    return false;
}

bool DockLayout::setActive(const std::string &panel)
{
    const NodeId groupId=groupOf(panel);

    if(groupId == NoNode)
        return false;

    Node *group=mut(groupId);
    if(group->active == panel)
        return false;
    group->active=panel;
    return true;
}

std::string DockLayout::shownPanel(NodeId groupId) const
{
    const Node *group=node(groupId);

    if(!group || (group->kind != Kind::Group))
        return std::string();

    const auto at=std::find(group->panels.begin(), group->panels.end(), group->active);
    const size_t active=(at != group->panels.end())?(size_t)(at-group->panels.begin()):0;

    for(size_t i=active; i < group->panels.size(); ++i)
    {
        if(!isHidden(group->panels[i]))
            return group->panels[i];
    }
    for(size_t i=active; i-- > 0;)
    {
        if(!isHidden(group->panels[i]))
            return group->panels[i];
    }
    return std::string();
}

bool DockLayout::setCollapsed(NodeId groupId, bool collapsed)
{
    Node *group=mut(groupId);

    if(!group || (group->kind != Kind::Group) || (group->collapsed == collapsed))
        return false;
    group->collapsed=collapsed;
    return true;
}

bool DockLayout::setSplitFraction(NodeId splitId, float fraction)
{
    Node *split=mut(splitId);

    if(!split || (split->kind != Kind::Split) || std::isnan(fraction))
        return false;
    fraction=std::clamp(fraction, 0.0f, 1.0f);
    if((split->fraction == fraction) && (split->fixedPane == -1))
        return false;
    split->fraction=fraction;
    split->fixedPane=-1;
    return true;
}

bool DockLayout::setFixedSize(NodeId splitId, int pane, int units)
{
    Node *split=mut(splitId);

    if(!split || (split->kind != Kind::Split) || (pane < -1) || (pane > 1))
        return false;
    units=std::max(units, 0);
    if((split->fixedPane == pane) && ((pane == -1) || (split->fixedSize == units)))
        return false;
    split->fixedPane=pane;
    if(pane != -1)
        split->fixedSize=units;
    return true;
}

void DockLayout::prune(const std::function<bool(const std::string &)> &keep)
{
    for(const std::string &panel:panels())
    {
        if(!keep(panel))
            remove(panel);
    }
}

namespace
{

typedef rapidjson::Writer<rapidjson::StringBuffer> JsonWriter;

void writeString(JsonWriter &writer, const std::string &text)
{
    writer.String(text.c_str(), (rapidjson::SizeType)text.size());
}

}//namespace

std::string DockLayout::toJson() const
{
    rapidjson::StringBuffer buffer;
    JsonWriter writer(buffer);

    std::function<void(NodeId)> writeNode=[&](NodeId id)
    {
        const Node *at=node(id);

        if(!at)
        {
            writer.Null();
            return;
        }
        writer.StartObject();
        if(at->kind == Kind::Split)
        {
            writer.Key("split");
            writer.String((at->orientation == Orientation::Horizontal)?"horizontal":"vertical");
            writer.Key("fraction");
            writer.Double(at->fraction);
            if(at->fixedPane != -1)
            {
                writer.Key("fixedPane");
                writer.Int(at->fixedPane);
                writer.Key("fixedSize");
                writer.Int(at->fixedSize);
            }
            writer.Key("children");
            writer.StartArray();
            writeNode(at->children[0]);
            writeNode(at->children[1]);
            writer.EndArray();
        }
        else
        {
            writer.Key("tabs");
            writer.StartArray();
            for(const std::string &panel:at->panels)
                writeString(writer, panel);
            writer.EndArray();
            writer.Key("active");
            writeString(writer, at->active);

            bool anyHidden=false;
            for(const std::string &panel:at->panels)
                anyHidden=anyHidden || isHidden(panel);
            if(anyHidden)
            {
                writer.Key("hidden");
                writer.StartArray();
                for(const std::string &panel:at->panels)
                {
                    if(isHidden(panel))
                        writeString(writer, panel);
                }
                writer.EndArray();
            }
            if(at->collapsed)
            {
                writer.Key("collapsed");
                writer.Bool(true);
            }
        }
        writer.EndObject();
    };

    writer.StartObject();
    writer.Key("version");
    writer.Int(1);
    writer.Key("root");
    writeNode(m_root);
    writer.Key("floating");
    writer.StartArray();
    for(const Floating &floating:m_floating)
    {
        writer.StartObject();
        writer.Key("rect");
        writer.StartArray();
        writer.Int(floating.rect.x);
        writer.Int(floating.rect.y);
        writer.Int(floating.rect.w);
        writer.Int(floating.rect.h);
        writer.EndArray();
        writer.Key("root");
        writeNode(floating.root);
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    return std::string(buffer.GetString(), buffer.GetSize());
}

namespace
{

//! Deeper than any workspace: a deeper text is refused, not recursed into.
constexpr int MaxJsonDepth=64;

}//namespace

bool DockLayout::fromJson(const std::string &text)
{
    rapidjson::Document doc;

    doc.Parse<rapidjson::kParseIterativeFlag>(text.c_str(), text.size());
    if(doc.HasParseError() || !doc.IsObject())
        return false;

    const auto version=doc.FindMember("version");
    if((version == doc.MemberEnd()) || !version->value.IsInt() || (version->value.GetInt() != 1))
        return false;

    DockLayout read;
    read.m_nextNode=m_nextNode;
    read.m_nextFloat=m_nextFloat;

    // Reads one node into `read`: its id, NoNode for one left empty, false
    // for text that is no node.
    std::function<bool(const rapidjson::Value &, int, NodeId &)> readNode=
        [&](const rapidjson::Value &value, int depth, NodeId &out) -> bool
    {
        out=NoNode;
        if(value.IsNull())
            return true;
        if(!value.IsObject() || (depth > MaxJsonDepth))
            return false;

        const auto split=value.FindMember("split");
        if(split != value.MemberEnd())
        {
            if(!split->value.IsString())
                return false;

            const std::string kind=split->value.GetString();
            if((kind != "horizontal") && (kind != "vertical"))
                return false;

            const auto children=value.FindMember("children");
            if((children == value.MemberEnd()) || !children->value.IsArray() || (children->value.Size() != 2))
                return false;

            float fraction=0.5f;
            const auto fractionValue=value.FindMember("fraction");
            if(fractionValue != value.MemberEnd())
            {
                if(!fractionValue->value.IsNumber())
                    return false;
                fraction=std::clamp((float)fractionValue->value.GetDouble(), 0.0f, 1.0f);
            }

            int fixedPane=-1;
            int fixedSize=0;
            const auto paneValue=value.FindMember("fixedPane");
            if(paneValue != value.MemberEnd())
            {
                if(!paneValue->value.IsInt() || (paneValue->value.GetInt() < -1) || (paneValue->value.GetInt() > 1))
                    return false;
                fixedPane=paneValue->value.GetInt();
            }
            const auto sizeValue=value.FindMember("fixedSize");
            if(sizeValue != value.MemberEnd())
            {
                if(!sizeValue->value.IsInt())
                    return false;
                fixedSize=std::max(sizeValue->value.GetInt(), 0);
            }

            NodeId child[2];
            if(!readNode(children->value[0], depth+1, child[0]) || !readNode(children->value[1], depth+1, child[1]))
                return false;
            if((child[0] == NoNode) || (child[1] == NoNode))
            {
                out=(child[0] != NoNode)?child[0]:child[1];
                return true;
            }

            out=read.newNode(Kind::Split);
            Node *node=read.mut(out);
            node->orientation=(kind == "horizontal")?Orientation::Horizontal:Orientation::Vertical;
            node->fraction=fraction;
            node->fixedPane=fixedPane;
            node->fixedSize=fixedSize;
            node->children[0]=child[0];
            node->children[1]=child[1];
            read.mut(child[0])->parent=out;
            read.mut(child[1])->parent=out;
            return true;
        }

        const auto tabs=value.FindMember("tabs");
        if((tabs == value.MemberEnd()) || !tabs->value.IsArray())
            return false;

        std::vector<std::string> panels;
        for(const rapidjson::Value &tab:tabs->value.GetArray())
        {
            if(!tab.IsString())
                return false;

            std::string panel(tab.GetString(), tab.GetStringLength());
            if(panel.empty() || read.contains(panel) ||
                (std::find(panels.begin(), panels.end(), panel) != panels.end()))
                continue;
            panels.push_back(std::move(panel));
        }

        std::string active;
        const auto activeValue=value.FindMember("active");
        if(activeValue != value.MemberEnd())
        {
            if(!activeValue->value.IsString())
                return false;
            active.assign(activeValue->value.GetString(), activeValue->value.GetStringLength());
        }

        std::vector<std::string> hidden;
        const auto hiddenValue=value.FindMember("hidden");
        if(hiddenValue != value.MemberEnd())
        {
            if(!hiddenValue->value.IsArray())
                return false;
            for(const rapidjson::Value &entry:hiddenValue->value.GetArray())
            {
                if(!entry.IsString())
                    return false;
                hidden.emplace_back(entry.GetString(), entry.GetStringLength());
            }
        }

        bool collapsed=false;
        const auto collapsedValue=value.FindMember("collapsed");
        if(collapsedValue != value.MemberEnd())
        {
            if(!collapsedValue->value.IsBool())
                return false;
            collapsed=collapsedValue->value.GetBool();
        }

        if(panels.empty())
            return true;
        out=read.newNode(Kind::Group);

        Node *node=read.mut(out);
        node->panels=panels;
        node->active=(std::find(panels.begin(), panels.end(), active) != panels.end())?active:panels.front();
        node->collapsed=collapsed;
        for(const std::string &panel:panels)
        {
            read.m_panelGroup[panel]=out;
            if(std::find(hidden.begin(), hidden.end(), panel) != hidden.end())
                read.m_hidden.insert(panel);
        }
        return true;
    };

    const auto root=doc.FindMember("root");
    if((root == doc.MemberEnd()) || !readNode(root->value, 0, read.m_root))
        return false;

    const auto floating=doc.FindMember("floating");
    if(floating != doc.MemberEnd())
    {
        if(!floating->value.IsArray())
            return false;
        for(const rapidjson::Value &entry:floating->value.GetArray())
        {
            if(!entry.IsObject())
                return false;

            const auto rect=entry.FindMember("rect");
            const auto treeValue=entry.FindMember("root");
            if((rect == entry.MemberEnd()) || !rect->value.IsArray() || (rect->value.Size() != 4) ||
                (treeValue == entry.MemberEnd()))
                return false;

            int parts[4];
            for(rapidjson::SizeType i=0; i < 4; ++i)
            {
                if(!rect->value[i].IsInt())
                    return false;
                parts[i]=rect->value[i].GetInt();
            }

            NodeId tree=NoNode;
            if(!readNode(treeValue->value, 0, tree))
                return false;
            if(tree == NoNode)
                continue;

            Floating window;
            window.id=read.m_nextFloat++;
            window.rect=Rect(parts[0], parts[1], parts[2], parts[3]);
            window.root=tree;
            read.m_floating.push_back(window);
        }
    }

    *this=std::move(read);
    return true;
}

}//namespace controls
}//namespace gweni
