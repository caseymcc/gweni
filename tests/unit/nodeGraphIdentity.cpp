/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The ControlTest NodeGraph Add-menu classifier uses live control IDs:
 *  unchanged nodes and survivors after removal are not new; a real Node
 *  destroyed and replaced at exactly the same address has a different ID
 *  and is found with a survivor first in the list, independently of allocator luck.
 *  The scenario and this headless fixture share capture and classification.
 */
#include "headlessFixture.h"
#include "../../examples/openglcore/nodeGraphIdentity.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <new>

namespace
{

class PlacementNode: public gweni::controls::Node
{
public:
    explicit PlacementNode(test::StubSkin &skin): Node("")
    {
        setSkin(&skin);
        recursiveInit("");
    }
};

}//namespace

TEST_CASE("NodeGraph scenario identifies a new node at a reused address")
{
    test::StubRenderer renderer;
    test::StubSkin skin(&renderer);
    PlacementNode survivor(skin);
    alignas(PlacementNode) unsigned char storage[sizeof(PlacementNode)];
    auto destroy=[](PlacementNode *node) { node->~PlacementNode(); };
    // The deleter ends the lifetime without freeing test-owned storage, also
    // if a REQUIRE aborts the case. Children are owned and deleted by Node.
    std::unique_ptr<PlacementNode, decltype(destroy)> node(new (storage) PlacementNode(skin), destroy);
    const auto originalAddress=reinterpret_cast<std::uintptr_t>(node.get());
    const size_t originalId=node->getControlId();
    const auto before=gweni::controltest::captureNodeIds({&survivor, node.get()});

    CHECK(gweni::controltest::findNewNode({&survivor, node.get()}, before) == nullptr);
    node.reset();
    CHECK(gweni::controls::Base::getControlById(originalId) == nullptr);
    CHECK(gweni::controltest::findNewNode({&survivor}, before) == nullptr);

    node.reset(new (storage) PlacementNode(skin));
    const auto replacementAddress=reinterpret_cast<std::uintptr_t>(node.get());
    const size_t replacementId=node->getControlId();

    INFO("original address=", originalAddress, ", replacement address=", replacementAddress,
        ", original ID=", originalId, ", replacement ID=", replacementId,
        ", survivor ID=", survivor.getControlId());
    REQUIRE(replacementAddress == originalAddress);
    REQUIRE(replacementId != originalId);
    auto *replacement=node.get();
    auto *found=gweni::controltest::findNewNode({&survivor, replacement}, before);

    CHECK(found == replacement);
    CHECK(gweni::controls::Base::getControlById(originalId) == nullptr);
    CHECK(gweni::controls::Base::getControlById(replacementId) == replacement);

    const auto after=gweni::controltest::captureNodeIds({&survivor, replacement});

    CHECK(gweni::controltest::findNewNode({&survivor, replacement}, after) == nullptr);
}
