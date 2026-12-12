/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_filepath_example_h_
#define _gweni_filepath_example_h_

#include <gweni/controls/base.h>

#include <vector>

namespace gweni
{
namespace controls
{
class Button;
class FilePathEditor;
class PropertyGrid;
}

//! FilePathEditors: a texture whose browse handler answers at once from a
//! list, an export path whose handler answers ReplyDelay seconds later on a
//! canvas timer (the demo's, so a reply for a field deleted meanwhile finds
//! none), a folder, a config path whose validator wants a .json file, two
//! buttons that are drag sources of path packages, and a PropertyGrid with a
//! "path" row. Focused fields browse with Alt+Down or F4, once per press
//! (held repeats ignored); without a handler these keys pass through.
class FilePathDemo: public controls::Base
{
public:
    GWENI_CONTROL(FilePathDemo, controls::Base);

public:
    //! How long the export field's dialog takes to answer.
    static constexpr double ReplyDelay=0.5;

    //! What each handler answers, in turn.
    static const std::vector<String> &texturePaths();
    static const std::vector<String> &exportPaths();
    static const std::vector<String> &folderPaths();

    //! The parts a test drives.
    controls::FilePathEditor *textureField() const { return m_texture; }
    controls::FilePathEditor *exportField() const { return m_export; }
    controls::FilePathEditor *folderField() const { return m_folder; }
    controls::FilePathEditor *configField() const { return m_config; }
    const std::vector<controls::Button *> &dragSources() const { return m_sources; }
    controls::PropertyGrid *grid() const { return m_grid; }
    //! The grid's path row's editor.
    controls::FilePathEditor *gridField() const { return m_gridField; }

    //! The browse requests each handler was given, and the export replies
    //! answered by its timer.
    size_t textureRequests() const { return m_textureRequests; }
    size_t exportRequests() const { return m_exportRequests; }
    size_t exportReplies() const { return m_exportReplies; }

private:
    controls::FilePathEditor *m_texture=nullptr;
    controls::FilePathEditor *m_export=nullptr;
    controls::FilePathEditor *m_folder=nullptr;
    controls::FilePathEditor *m_config=nullptr;
    std::vector<controls::Button *> m_sources;
    controls::PropertyGrid *m_grid=nullptr;
    controls::FilePathEditor *m_gridField=nullptr;
    size_t m_textureRequests=0;
    size_t m_exportRequests=0;
    size_t m_exportReplies=0;
    size_t m_folderRequests=0;
};

}//namespace gweni

#endif//_gweni_filepath_example_h_
