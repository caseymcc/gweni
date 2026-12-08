/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/filePath.h"

#include "gweni/controls/button.h"
#include "gweni/controls/canvas.h"
#include "gweni/controls/filePathEditor.h"
#include "gweni/controls/label.h"
#include "gweni/controls/layout/layout.h"
#include "gweni/controls/propertyGrid.h"
#include "gweni/controls/properties.h"

namespace gweni
{

namespace
{

using controls::FilePathEditor;

// A section's caption, docked Top in the column.
void caption(controls::Base *column, const char *text)
{
    controls::Label *label=column->newChild<controls::Label>();

    label->setText(text);
    label->setDock(DockPosition::Top);
    label->setMargin(Margin(0, 8, 0, 4));
}

// A path field docked Top in the column, its width fixed.
FilePathEditor *field(controls::Base *column, FilePathEditor::Mode mode)
{
    controls::Base *row=column->newChild<controls::Base>();

    row->setDock(DockPosition::Top);
    row->setSizeFlags({SizeFlag::Bloat, SizeFlag::Shrink});

    FilePathEditor *edit=row->newChild<FilePathEditor>();

    edit->setPos(0, 0);
    edit->setWidth(360);
    edit->setMode(mode);
    return edit;
}

bool endsWith(const String &text, const char *suffix)
{
    const String end(suffix);

    return text.size() >= end.size() && text.compare(text.size()-end.size(), end.size(), end) == 0;
}

}//namespace

const std::vector<String> &FilePathDemo::texturePaths()
{
    static const std::vector<String> paths{"assets/textures/brick.png", "assets/textures/stone.png",
        "assets/textures/grass.png"};

    return paths;
}

const std::vector<String> &FilePathDemo::exportPaths()
{
    static const std::vector<String> paths{"out/scene.gltf", "out/scene.glb"};

    return paths;
}

const std::vector<String> &FilePathDemo::folderPaths()
{
    static const std::vector<String> paths{"assets/levels", "assets/props"};

    return paths;
}

GWENI_CONTROL_CONSTRUCTOR(FilePathDemo)
{
    setDock(DockPosition::Center);

    controls::Base *column=newChild<controls::Base>();

    column->setDock(DockPosition::Left);
    column->setWidth(380);
    column->setMargin(Margin(10, 4, 10, 4));

    // the dialog answers at once
    caption(column, "Texture (the dialog answers at once)");
    m_texture=field(column, FilePathEditor::Mode::OpenFile);
    m_texture->setFilters({{"Images", {"*.png", "*.jpg"}}, {"All files", {"*"}}});
    m_texture->setPlaceholder("Choose a texture");
    m_texture->setBrowseHandler([this](const String &, FilePathEditor::Mode, const std::vector<FilePathEditor::Filter> &,
        FilePathEditor::BrowseReply reply) {
        reply(texturePaths()[m_textureRequests++%texturePaths().size()]);
    });

    // the dialog answers later, on the demo's timer
    caption(column, "Export to (the dialog answers after half a second)");
    m_export=field(column, FilePathEditor::Mode::SaveFile);
    m_export->setFilters({{"glTF", {"*.gltf", "*.glb"}}});
    m_export->setBrowseHandler([this](const String &, FilePathEditor::Mode, const std::vector<FilePathEditor::Filter> &,
        FilePathEditor::BrowseReply reply) {
        controls::Canvas *canvas=getCanvas();
        const String path=exportPaths()[m_exportRequests++%exportPaths().size()];

        if(!canvas)
            return;
        // the demo's timer, not the field's: a field deleted before it fires
        // gets a reply that finds nothing
        canvas->after(ReplyDelay, [this, reply, path]() {
            ++m_exportReplies;
            reply(path);
        }, this);
    });

    caption(column, "Level folder");
    m_folder=field(column, FilePathEditor::Mode::Folder);
    m_folder->setBrowseHandler([this](const String &, FilePathEditor::Mode, const std::vector<FilePathEditor::Filter> &,
        FilePathEditor::BrowseReply reply) {
        reply(folderPaths()[m_folderRequests++%folderPaths().size()]);
    });

    // typed, or dropped: the validator runs as the text changes
    caption(column, "Config (typed or dropped; must be a .json file)");
    m_config=field(column, FilePathEditor::Mode::OpenFile);
    m_config->setHelperText("A .json file");
    m_config->setValidator([](const String &text) {
        return (text.empty() || endsWith(text, ".json"))?String():String("Not a .json file");
    }, controls::ValidateOn::Change);

    caption(column, "Drag a path onto a field");
    {
        controls::Base *row=column->newChild<controls::Base>();
        controls::HorizontalLayout *layout=new controls::HorizontalLayout();

        layout->setSpacing(8);
        row->setLayout(layout);
        row->setDock(DockPosition::Top);

        for(const char *path : {"config/editor.json", "assets/textures/marble.png"})
        {
            controls::Button *source=row->newChild<controls::Button>();

            source->setText(path);
            source->setSize(176, 22);
            FilePathEditor::setPathPackage(source, path);
            m_sources.push_back(source);
        }

        controls::Base *rest=row->newChild<controls::Base>();

        rest->setSizeFlags({SizeFlag::Bloat, SizeFlag::Fixed});
        rest->setHeight(1);
    }

    // the property grid's "path" type
    m_grid=newChild<controls::PropertyGrid>();
    m_grid->setDock(DockPosition::Center);
    m_grid->setMargin(Margin(0, 4, 10, 4));
    m_grid->setSplitWidth(110);
    m_grid->addRow(nullptr, "Name", "string")->getEditor()->asValueEditor()->setValueText("Lamp");

    controls::PropertyRow *mesh=m_grid->addRow(nullptr, "Mesh", "path");

    m_gridField=gweni_cast<FilePathEditor>(mesh->getEditor());
    if(m_gridField)
    {
        m_gridField->setText("assets/meshes/lamp.obj");
        m_gridField->setFilters({{"Meshes", {"*.obj", "*.gltf"}}});
        m_gridField->setBrowseHandler([](const String &, FilePathEditor::Mode,
            const std::vector<FilePathEditor::Filter> &, FilePathEditor::BrowseReply reply) {
            reply("assets/meshes/lamp_hi.obj");
        });
    }
}

}//namespace gweni
