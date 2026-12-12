/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/gweni.h>
#include <gweni/controls/filePathEditor.h>
#include <gweni/inputHandler.h>

#if !defined(__EMSCRIPTEN__)
#include <gweni/utils/filesystem.h>
#endif

#include <utility>

namespace gweni
{
namespace controls
{

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(FilePathBrowseButton)
{
    // a press focuses the field, not the button, and Tab passes it
    setKeyboardInputEnabled(false);
    setTabable(false);
    // the width asked for (no text to fit); the dock's height, the field's
    // inside its padding
    setSizeFlags({SizeFlag::Fixed, SizeFlag::Elastic});
}

}//namespace internal

GWENI_CONTROL_CONSTRUCTOR(FilePathEditor)
{
    m_button=newChild<internal::FilePathBrowseButton>();
    m_button->setDock(DockPosition::Right);
    m_button->setWidth(ButtonWidth);
    m_button->onPressCaller.add(this, &FilePathEditor::onButtonPressed);
    // shown once there is a handler to ask
    m_button->setHidden(true);
}

void FilePathEditor::setMode(Mode mode)
{
    m_mode=mode;
}

void FilePathEditor::setBrowseHandler(BrowseHandler handler)
{
    m_browseHandler=std::move(handler);
    // a reply asked for under the old handler is no longer wanted
    m_browseSerial=0;

    const bool hide=!m_browseHandler;

    if(m_button->hidden() == hide)
        return;
    m_button->setHidden(hide);
    // the text's room follows the button
    refreshChildClipRects();
    makeCaretVisible();
}

void FilePathEditor::browse()
{
    if(!m_browseHandler || isDisabled() || !m_editable)
        return;

    // a serial of 0 is no request
    if(++m_lastBrowseSerial == 0)
        ++m_lastBrowseSerial;

    const unsigned serial=m_lastBrowseSerial;
    const size_t id=getControlId();

    m_browseSerial=serial;

    // copied: the handler may replace itself, or delete the field, in the
    // call, and a reply given in it rewrites the text: it gets values, never
    // references into the field
    const BrowseHandler handler=m_browseHandler;
    const String current=getText();
    const std::vector<Filter> filters=m_filters;

    handler(current, m_mode, filters, [id, serial](const String &path) {
        // by id: a reply for a field deleted meanwhile finds none
        FilePathEditor *field=dynamic_cast<FilePathEditor *>(Base::getControlById(id));

        if(field)
            field->takeReply(serial, path);
    });
}

bool FilePathEditor::takeReply(unsigned serial, const String &path)
{
    if(serial == 0 || serial != m_browseSerial)
        return false;
    // the request is answered, whatever the answer
    m_browseSerial=0;

    return takePath(path);
}

bool FilePathEditor::takePath(const String &path)
{
    if(path.empty() || isDisabled() || !m_editable)
        return false;
    commitPendingComposition();

    // as the box would take it typed (a single-line box's newlines)
    String converted;
    const String &text=normalizeText(path, converted)?converted:path;

    if(text.empty() || (!m_edits.isMixed() && text == getText()))
        return false;

    // the whole text replaced as a paste: one change of the text, one undo
    // step, a Begin and an Update (or the Update of an edit being typed), a
    // mixed field given its value
    const text::Selection before=currentSelection();
    const String removed=getText();
    EditKindScope kind(*this, text::EditKind::Paste);
    const bool own=setEditedText(text);

    m_cursorPos=textLength();
    m_cursorEnd=m_cursorPos;
    m_cursorLine=0;
    refreshCursorBounds();
    if(own)
        recordEdit(0, removed, text, before);
    m_undo.seal();

    if(hasValidator())
        validate();
    m_edits.commit();
    return true;
}

void FilePathEditor::setPathPackage(Base *source, const String &path)
{
    if(!source)
        return;

    source->dragAndDrop_setPackage(true, PathPackageName);
    if(draganddrop::Package *package=source->dragAndDrop_getPackage(0, 0))
        package->text=path;
}

bool FilePathEditor::dragAndDrop_canAcceptPackage(draganddrop::Package *package)
{
    return package && (package->name == PathPackageName) && !package->text.empty()
        && !isDisabled() && m_editable;
}

void FilePathEditor::dragAndDrop_hoverEnter(draganddrop::Package *, int, int)
{
    setDropHover(true);
}

void FilePathEditor::dragAndDrop_hoverLeave(draganddrop::Package *)
{
    setDropHover(false);
}

bool FilePathEditor::dragAndDrop_handleDrop(draganddrop::Package *package, int, int)
{
    // the drag core calls hoverLeave first; a direct call ends the look too
    setDropHover(false);
    if(!dragAndDrop_canAcceptPackage(package))
        return false;
    // taken whether or not the path changes the text (the drop landed here)
    takePath(package->text);
    return true;
}

// The look alone: the field's surface slot (redraw() marks Background).
void FilePathEditor::setDropHover(bool hover)
{
    if(m_dropHover == hover)
        return;
    m_dropHover=hover;
    redraw();
}

void FilePathEditor::onButtonPressed(event::Info)
{
    browse();
}

bool FilePathEditor::onKeyDown(bool down)
{
    // Alt may already be up when Down is released.
    const bool held=m_browseDownHeld;
    if(!down)
        m_browseDownHeld=false;
    if(!hasBrowseHandler() || (!held && !input::isKeyDown(keys::Alt)))
        return ParentClass::onKeyDown(down);

    if(down && !held)
    {
        m_browseDownHeld=true;
        // The handler may move focus, replace itself or delete this field.
        browse();
    }
    return true;
}

bool FilePathEditor::onKeyF4(bool down)
{
    const bool held=m_browseF4Held;
    if(!down)
        m_browseF4Held=false;
    if(!hasBrowseHandler())
        return ParentClass::onKeyF4(down);

    if(down && !held)
    {
        m_browseF4Held=true;
        browse();
    }
    return true;
}

void FilePathEditor::onLostKeyboardFocus()
{
    // The input dispatcher can discard releases after the press loses focus.
    m_browseDownHeld=false;
    m_browseF4Held=false;
    ParentClass::onLostKeyboardFocus();
}

bool FilePathEditor::existsCheckAvailable()
{
#if defined(__EMSCRIPTEN__)
    return false;
#else
    return true;
#endif
}

String FilePathEditor::checkExists(const String &path, Mode mode)
{
#if defined(__EMSCRIPTEN__)
    (void)path;
    (void)mode;
    return String();
#else
    if(path.empty())
        return String();

    // no exceptions: a path the system cannot stat (too long, no permission)
    // is one that does not exist
#if GWENI_USE_FILESYSTEM == GWENI_BOOST
    boost::system::error_code error;
#else
    std::error_code error;
#endif
    const fs::path fsPath(path);
    const bool exists=fs::exists(fsPath, error);
    const bool folder=exists && fs::is_directory(fsPath, error);

    switch(mode)
    {
    case Mode::OpenFile:
        if(!exists)
            return "No such file";
        if(folder)
            return "Is a folder";
        return String();
    case Mode::Folder:
        if(!exists)
            return "No such folder";
        if(!folder)
            return "Not a folder";
        return String();
    case Mode::SaveFile:
    {
        if(folder)
            return "Is a folder";

        const fs::path parent=fsPath.parent_path();

        if(!parent.empty() && !fs::is_directory(parent, error))
            return "No such folder";
        return String();
    }
    }
    return String();
#endif
}

void FilePathEditor::setExistsValidation(bool on, ValidateOn when)
{
    if(!on)
    {
        setValidator(nullptr, when);
        return;
    }

    // the mode read when it runs, so a later setMode() is followed
    setValidator([this](const String &text) { return checkExists(text, m_mode); }, when);
}

int FilePathEditor::textClipRightInset() const
{
    if(!m_button || m_button->hidden())
        return 0;
    return getPadding().right+ButtonWidth;
}

void FilePathEditor::setDisabled(bool disabled)
{
    ParentClass::setDisabled(disabled);
    updateButton();
}

void FilePathEditor::setEditable(bool editable)
{
    ParentClass::setEditable(editable);
    updateButton();
}

void FilePathEditor::updateButton()
{
    // the constructor's TextBox may call these before the button is made
    if(!m_button)
        return;

    const bool off=isDisabled() || !m_editable;

    if(off)
    {
        m_browseSerial=0;
        setDropHover(false);
    }
    if(m_button->isDisabled() != off)
        m_button->setDisabled(off);
}

}//namespace controls
}//namespace gweni
