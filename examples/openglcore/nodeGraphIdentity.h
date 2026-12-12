/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_example_nodeGraphIdentity_h_
#define _gweni_example_nodeGraphIdentity_h_

#include <gweni/controls/nodeGraph.h>

#include <algorithm>
#include <vector>

namespace gweni::controltest
{

// Historical snapshots can outlive a node; retain only its never-reused ID.
inline std::vector<size_t> captureNodeIds(const std::vector<controls::Node *> &nodes)
{
    std::vector<size_t> ids;

    ids.reserve(nodes.size());
    for(controls::Node *node : nodes)
        ids.push_back(node->getControlId());
    return ids;
}

inline controls::Node *findNewNode(const std::vector<controls::Node *> &nodes,
    const std::vector<size_t> &before)
{
    for(controls::Node *node : nodes)
        if(std::find(before.begin(), before.end(), node->getControlId()) == before.end())
            return node;
    return nullptr;
}

}//namespace gweni::controltest

#endif//_gweni_example_nodeGraphIdentity_h_
