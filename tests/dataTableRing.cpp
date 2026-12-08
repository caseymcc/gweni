/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The textured DataTableRow's cell focus ring, drawn on the backend under
 *  test at scales 1 and 1.5 in a row-mode table with every border on: each of
 *  its four sides shows in ButtonFocus's border colour along the focused
 *  cell, the bottom one too, which the row's border rule (drawn at the same
 *  depth from a lower slot) used to hide. Each side is looked for within two
 *  device px inside the cell's edge, at the middle of its length.
 */
#include <doctest/doctest.h>

#include "gpuRenderer.h"

#include <gweni/controls/canvas.h>
#include <gweni/controls/dataTable.h>
#include <gweni/controls/textBox.h>
#include <gweni/skins/textured/texturedSkin.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{

using gweni::Color;
namespace tn=gweni::skin::textured::tokyonight;

bool near(const uint8_t *p, const Color &c)
{
    return std::abs(p[0]-c.r) <= 1 && std::abs(p[1]-c.g) <= 1 && std::abs(p[2]-c.b) <= 1;
}

}//namespace

TEST_CASE("Textured DataTable: the cell focus ring shows on all four sides of its cell")
{
    for(float scale : {1.0f, 1.5f})
    {
        CAPTURE(scale);
        const gweni::Point viewSize=gweni::test::viewSize();
        gweni::skin::textured::TexturedSkin *skin=new gweni::skin::textured::TexturedSkin(&gweni::test::gpuRenderer());
        REQUIRE(skin->init("DefaultSkin.json"));
        skin->setDefaultFont("OpenSans.ttf", 11);

        gweni::controls::Canvas *canvas=new gweni::controls::Canvas(skin);
        canvas->setScale(scale);
        canvas->setSize(static_cast<int>(std::lround(viewSize.x/scale)),
            static_cast<int>(std::lround(viewSize.y/scale)));

        gweni::controls::DataTable *table=canvas->newChild<gweni::controls::DataTable>();
        table->setBounds(10, 10, 360, 200);
        table->setColumnCount(3);
        for(int c=0; c < 3; ++c)
            table->setColumnWidth(c, 100);
        table->setBorders(gweni::controls::DataTableBorders::All);
        for(int i=0; i < 6; ++i)
        {
            gweni::controls::DataTableRow *row=table->addRow();

            for(int c=0; c < 3; ++c)
                row->setCellText(c, "cell "+std::to_string(i*3+c));
        }
        table->setColumnEditor(1, [](gweni::controls::Base *parent) -> gweni::controls::Base *
            {
                return parent->newChild<gweni::controls::TextBox>();
            });
        table->setSelectedRow(table->getRow(2));
        table->setFocusedColumn(1);

        std::vector<uint8_t> pixels;

        for(int i=0; i < 3; ++i)
        {
            gweni::test::clearView(Color(0, 0, 0, 255));
            canvas->updateCanvas();
            canvas->renderCanvas();
        }
        gweni::test::readView(pixels);

        gweni::controls::Label *cell=table->getRow(2)->getCell(1);
        REQUIRE(table->getRow(2)->getFocusedCell() == 1);
        const gweni::Point at=cell->localPosToCanvas();
        const int x0=gweni::renderer::Base::snap(float(at.x), scale);
        const int y0=gweni::renderer::Base::snap(float(at.y), scale);
        const int x1=gweni::renderer::Base::snap(float(at.x+cell->getWidth()), scale);
        const int y1=gweni::renderer::Base::snap(float(at.y+cell->getHeight()), scale);
        const Color ring=tn::ButtonFocus.border;
        auto pixel=[&](int x, int y) { return &pixels[(static_cast<size_t>(y)*viewSize.x+x)*4]; };
        // the ring's colour within two device px inside an edge, at the middle
        // of the side's length
        auto rowHas=[&](int yFrom, int step) {
            for(int k=0; k < 3; ++k)
                if(near(pixel((x0+x1)/2, yFrom+step*k), ring))
                    return true;
            return false;
        };
        auto columnHas=[&](int xFrom, int step) {
            for(int k=0; k < 3; ++k)
                if(near(pixel(xFrom+step*k, (y0+y1)/2), ring))
                    return true;
            return false;
        };

        CHECK(rowHas(y0, 1));
        CHECK(rowHas(y1-1, -1));
        CHECK(columnHas(x0, 1));
        CHECK(columnHas(x1-1, -1));

        delete canvas;
        delete skin;
        gweni::renderer::SlotRenderer &renderer=gweni::test::gpuRenderer();
        renderer.setScale(1.0f);
        renderer.begin();
        renderer.end();
    }
}
