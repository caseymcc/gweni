/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  ThumbnailGrid's images on a real Canvas with the StubSkin (whose renderer
 *  counts the textures it holds): the resolver is asked once for each item a
 *  cell comes into view to show, and not again for one a scroll brings back
 *  within getImageCacheRows() rows; a settled frame asks nothing. A cell's
 *  placeholder shows (and its ImagePanel is empty) until its handle has
 *  bytes, filled between frames, and then hides with the image loaded. The
 *  handles cached are the rows in view and the cache rows each side, and the
 *  loaded textures are at most the cells in view, through a long scroll and
 *  at 1 000 and 100 000 items alike; a far scroll frees the textures and
 *  handles of the items left behind, and deleting the grid frees every
 *  texture and watch. A cell given another item's handle that already has
 *  bytes (a scroll over a resolver that fills at once, and back over the
 *  cached handles) shows that item's image, not the one it showed before.
 */
#include "headlessFixture.h"

#include <gweni/controls/imagePanel.h>
#include <gweni/controls/thumbnailGrid.h>
#include <gweni/imageHandle.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <vector>

using namespace gweni;

namespace
{

constexpr int CellW=100;
constexpr int CellH=80;
constexpr int Gap=8;

void putBigEndian(std::vector<uint8_t> &bytes, uint32_t value)
{
    for(int shift=24; shift >= 0; shift-=8)
        bytes.push_back(uint8_t(value >> shift));
}

//! A PNG's signature and an IHDR whose CRC is not checked by the handle
//! (all it reads; the stub decodes nothing). The size tells images apart.
std::vector<uint8_t> pngHeader(uint32_t width, uint32_t height)
{
    std::vector<uint8_t> bytes={0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};

    putBigEndian(bytes, 13);
    bytes.insert(bytes.end(), {'I', 'H', 'D', 'R'});
    putBigEndian(bytes, width);
    putBigEndian(bytes, height);
    bytes.insert(bytes.end(), {8, 6, 0, 0, 0});
    putBigEndian(bytes, 0);
    return bytes;
}

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::ThumbnailGrid *grid=nullptr;

    //! Every handle the resolver made, by item, and how often each was asked.
    std::map<size_t, std::weak_ptr<ImageHandle>> handles;
    std::map<size_t, int> asks;
    //! Fill each handle with bytes as it is made.
    bool fillAtOnce=false;

    explicit Scene(size_t count, bool fill=false)
        : fillAtOnce(fill)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(1000, 800);

        grid=canvas->newChild<controls::ThumbnailGrid>();
        grid->setPos(0, 0);
        grid->setSize(460, 300);
        grid->setCellSize(CellW, CellH);
        grid->setGap(Gap);
        grid->setImageResolver([this](size_t index)
            {
                ++asks[index];

                std::shared_ptr<ImageHandle> handle=ImageHandle::create();

                if(fillAtOnce)
                    handle->setBytes(pngHeader(10+index%1000, 10));
                handles[index]=handle;
                return handle;
            });
        grid->setItemCount(count);
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    std::vector<controls::ThumbnailCell *> shownCells() const
    {
        std::vector<controls::ThumbnailCell *> shown;

        for(controls::Base *cell : grid->getCells())
        {
            if(!cell->hidden())
                shown.push_back(static_cast<controls::ThumbnailCell *>(cell));
        }
        return shown;
    }

    int totalAsks() const
    {
        int total=0;

        for(const auto &ask : asks)
            total+=ask.second;
        return total;
    }

    //! The most handles the cache may hold: the rows the pool can show and
    //! the cache rows each side.
    size_t cacheBound() const
    {
        const size_t columns=grid->getColumnCount();
        const size_t poolRows=grid->getCells().size()/columns;

        return (poolRows+2*static_cast<size_t>(grid->getImageCacheRows()))*columns;
    }
};

} // namespace

TEST_CASE("ThumbnailGrid images: the resolver is asked as cells come into view, and once")
{
    Scene s(1000);
    const size_t columns=s.grid->getColumnCount();
    const size_t shown=s.shownCells().size();

    REQUIRE(shown > 0);
    // each shown cell's item asked once, and nothing else
    CHECK(s.totalAsks() == static_cast<int>(shown));
    for(controls::ThumbnailCell *cell : s.shownCells())
    {
        const size_t item=s.grid->itemForCell(cell);

        CHECK(s.asks[item] == 1);
        CHECK((cell->getImageHandle() == s.handles[item].lock()));
    }

    // a settled frame asks nothing
    s.frame();
    CHECK(s.totalAsks() == static_cast<int>(shown));

    // a one-row scroll asks for that row's items alone
    s.grid->scrollByRows(3);
    s.frame();
    const int afterJump=s.totalAsks();
    s.grid->scrollByRows(1);
    s.frame();
    CHECK(s.totalAsks() == afterJump+static_cast<int>(columns));

    // back within the cache rows: nothing asked again
    s.grid->scrollByRows(-2);
    s.frame();
    CHECK(s.totalAsks() == afterJump+static_cast<int>(columns));
    for(const auto &ask : s.asks)
        CHECK(ask.second == 1);
}

TEST_CASE("ThumbnailGrid images: a placeholder shows until the bytes arrive")
{
    Scene s(1000);
    const size_t textures=s.renderer.loadedTextureCount();
    controls::ThumbnailCell *cell=static_cast<controls::ThumbnailCell *>(s.grid->cellForItem(2));

    REQUIRE(cell != nullptr);
    CHECK(cell->getPlaceholder()->isShown());
    CHECK(cell->getImagePanel()->isEmpty());
    CHECK(textures == 0);
    // the placeholder takes the image's place
    CHECK((cell->getPlaceholder()->getBounds() == cell->getImagePanel()->getBounds()));
    CHECK(cell->getPlaceholder()->getWidth() > 0);
    CHECK(cell->getPlaceholder()->getHeight() > 0);

    // a size alone is still the placeholder
    s.handles[2].lock()->setSize(64, 48);
    s.frame();
    CHECK(cell->getPlaceholder()->isShown());
    CHECK(cell->getImagePanel()->isEmpty());

    // the bytes, between frames
    s.handles[2].lock()->setBytes(pngHeader(64, 48));
    s.frame();
    CHECK(!cell->getPlaceholder()->isShown());
    CHECK(!cell->getImagePanel()->isEmpty());
    CHECK(s.renderer.loadedTextureCount() == textures+1);

    // the others still wait
    controls::ThumbnailCell *other=static_cast<controls::ThumbnailCell *>(s.grid->cellForItem(3));

    REQUIRE(other != nullptr);
    CHECK(other->getPlaceholder()->isShown());

    // a failed handle is the placeholder again, its texture freed
    s.handles[2].lock()->setFailed();
    s.frame();
    CHECK(cell->getPlaceholder()->isShown());
    CHECK(cell->getImagePanel()->isEmpty());
    CHECK(s.renderer.loadedTextureCount() == textures);
}

TEST_CASE("ThumbnailGrid images: a cell given another item's filled handle shows that item's image")
{
    Scene s(1000, true);
    // the bytes of every loaded texture, and those of the items the shown
    // cells show: only shown cells hold one, and each item's bytes differ
    auto loaded=[&s]()
        {
            std::vector<std::vector<uint8_t>> bytes;

            for(const auto &texture : s.renderer.textureBytes)
                bytes.push_back(texture.second);
            std::sort(bytes.begin(), bytes.end());
            return bytes;
        };
    auto expected=[&s]()
        {
            std::vector<std::vector<uint8_t>> bytes;

            for(controls::ThumbnailCell *cell : s.shownCells())
                bytes.push_back(pngHeader(10+s.grid->itemForCell(cell)%1000, 10));
            std::sort(bytes.begin(), bytes.end());
            return bytes;
        };

    REQUIRE(!s.shownCells().empty());
    CHECK(loaded() == expected());
    // the row that left goes to the bottom with new, filled handles
    s.grid->scrollByRows(1);
    s.frame();
    CHECK(loaded() == expected());
    // back up: the cells take the cached handles of the items they left
    s.grid->scrollByRows(-1);
    s.frame();
    CHECK(loaded() == expected());
}

TEST_CASE("ThumbnailGrid images: the textures and handles stay bounded at any item count")
{
    for(size_t count : {size_t(1000), size_t(100000)})
    {
        INFO("count ", count);

        Scene s(count, true);
        const size_t pool=s.grid->getCells().size();
        size_t mostTextures=0;
        size_t mostCached=0;

        CHECK(s.renderer.loadedTextureCount() == s.shownCells().size());
        // forty rows down a row at a time, then a jump to the middle
        for(int step=0; step < 40; ++step)
        {
            s.grid->scrollByRows(1);
            s.frame();
            // every shown cell holds its image, nothing else holds one
            CHECK(s.renderer.loadedTextureCount() == s.shownCells().size());
            mostTextures=std::max(mostTextures, s.renderer.loadedTextureCount());
            mostCached=std::max(mostCached, s.grid->getImageCacheSize());
        }
        CHECK(mostTextures <= pool);
        CHECK(mostCached <= s.cacheBound());

        // the items left far behind: no texture, no handle anywhere
        for(size_t item=0; item < 4*s.grid->getColumnCount(); ++item)
        {
            INFO("item ", item);
            CHECK(s.handles[item].expired());
        }

        s.grid->scrollToItem(count/2);
        s.frame();
        CHECK(s.renderer.loadedTextureCount() == s.shownCells().size());
        CHECK(s.grid->getImageCacheSize() <= s.cacheBound());

        // deleting the grid frees every texture and handle
        delete s.grid;
        s.grid=nullptr;
        s.frame();
        CHECK(s.renderer.loadedTextureCount() == 0);
        for(const auto &handle : s.handles)
            CHECK(handle.second.expired());
    }
}

TEST_CASE("ThumbnailGrid images: refreshItem asks again, a hidden spare holds no image")
{
    Scene s(1000, true);

    s.grid->refreshItem(1);
    s.frame();
    CHECK(s.asks[1] == 2);
    CHECK(s.asks[0] == 1);

    // fewer items than cells: the spares hold no handle
    s.grid->setItemCount(3);
    s.frame();
    for(controls::Base *cell : s.grid->getCells())
    {
        if(cell->hidden())
            CHECK(!static_cast<controls::ThumbnailCell *>(cell)->getImageHandle());
    }
    CHECK(s.renderer.loadedTextureCount() == 3);
    CHECK(s.grid->getImageCacheSize() == 3);
}
