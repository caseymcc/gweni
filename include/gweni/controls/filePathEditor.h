/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_filepatheditor_h_
#define _gweni_controls_filepatheditor_h_

#include <gweni/controls/button.h>
#include <gweni/controls/textBox.h>

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{

namespace internal
{

//! A FilePathEditor's browse button, docked at the field's right inside it:
//! a press asks the field's browse handler for a path. It takes no keyboard
//! input, so a press on it focuses the field, not the button (as a DateEdit's
//! calendar button does), and it is no Tab stop. Drawn as an ellipsis, with
//! the field button surfaces of a DateEdit's calendar button.
class GWENI_EXPORT FilePathBrowseButton: public Button
{
public:

    GWENI_CONTROL(FilePathBrowseButton, Button);
};

}//namespace internal

//! A file or folder path typed or browsed for (an inspector's or a settings
//! page's path field): a TextBox with a browse button docked inside it at its
//! right (internal::FilePathBrowseButton), its text clipped and scrolled
//! left of the button.
//!
//! **Browsing.** gweni shows no file dialog of its own (the platform's
//! fileOpen, fileSave and folderOpen are stubs), so the browse action is the
//! app's: setBrowseHandler() gives it, and without one the button is hidden.
//! A click on the button, Alt+Down or F4 while focused (or browse()) calls
//! the handler with the field's text, its mode, its filters and a
//! BrowseReply. The app shows its own
//! dialog and calls the reply, at once or later, with the path chosen, or an
//! empty one for none. The reply holds the field's control id and the
//! request's serial, not a pointer: a reply for a field deleted meanwhile, a
//! second reply, and one for a request a later browse() or a new handler
//! superseded do nothing. Disabling the field or making it read-only drops
//! the request pending, so its reply does nothing either.
//! Held browse keys ask only once per press, even after an immediate reply;
//! release or losing focus rearms them. Asking does not commit typed text.
//! Without a handler the keys pass through as for a plain TextBox; with one
//! a disabled or read-only field consumes them without asking.
//!
//! A path replied is the user's pick: it replaces the text as a paste does
//! (an undo step, a mixed field given its value), the validator runs on it,
//! and the edit is committed, so asValueEditor()'s onEdit reports Begin,
//! Update and Commit (an edit already in progress being typed gets the
//! Update and the Commit). onTextChanged fires as for any change of the text;
//! the path already shown changes nothing and fires nothing.
//!
//! **Validation.** TextBox's own (setValidator(), the message line), plus an
//! exists-validator: setExistsValidation(true) installs checkExists() for the
//! field's mode as its validator. In the web tree there is no file system to
//! ask (existsCheckAvailable() is false) and checkExists() takes every path.
//!
//! **Drag and drop.** The field takes an in-app drag of a path package: a
//! draganddrop::Package named PathPackageName whose text is the path
//! (setPathPackage() makes a control the source of one). While one is over
//! it the field is drawn in the drop target look (isDropHighlighted(), the
//! skin's TextBoxDropTarget), and a drop is the user's pick as a browse
//! reply is (the text replaced, validated, committed). A disabled or
//! read-only field takes none, and neither does it a package of another name
//! or with no text. OS file drops are not in-app drags: gweni has no input
//! for them.
//!
//! **Committing.** As a TextBox's: Return or a lost focus commits the edit
//! (onEdit's Commit); valueText() is the path, for copy and paste.
class GWENI_EXPORT FilePathEditor: public TextBox
{
public:

    GWENI_CONTROL(FilePathEditor, TextBox);

public:

    //! The browse button's width, docked Right inside the field.
    static constexpr int ButtonWidth=18;

    //! What the path names, told to the browse handler and the
    //! exists-validator: a file to open (it must exist), a file to save (its
    //! folder must exist) or a folder (it must exist).
    enum class Mode
    {
        OpenFile,
        SaveFile,
        Folder
    };

    //! A file-type filter for the app's dialog: a name ("Images") and its
    //! patterns ("*.png", "*.jpg"). gweni does not match them: they are the
    //! dialog's.
    struct Filter
    {
        String name;
        std::vector<String> patterns;

        bool operator==(const Filter &other) const
        {
            return name == other.name && patterns == other.patterns;
        }
    };

    //! Gives the path chosen to the field that asked (see the class comment);
    //! an empty path is none (the dialog cancelled).
    using BrowseReply=std::function<void(const String &path)>;
    //! The app's browse action: \p current the field's text, \p mode and
    //! \p filters the field's, \p reply the way back.
    using BrowseHandler=std::function<void(const String &current, Mode mode,
        const std::vector<Filter> &filters, BrowseReply reply)>;

    void setMode(Mode mode);
    Mode getMode() const { return m_mode; }

    void setFilters(std::vector<Filter> filters) { m_filters=std::move(filters); }
    const std::vector<Filter> &getFilters() const { return m_filters; }

    //! The browse action; null hides the button. A reply asked for under the
    //! old handler is no longer wanted.
    void setBrowseHandler(BrowseHandler handler);
    bool hasBrowseHandler() const { return static_cast<bool>(m_browseHandler); }

    //! Asks the handler for a path (what a click on the button does):
    //! nothing without a handler, or while the field is disabled or
    //! read-only. A request still pending is superseded.
    void browse();
    //! Whether a reply is awaited.
    bool isBrowsing() const { return m_browseSerial != 0; }

    //! The path \p path as a reply to the request now pending: what a
    //! BrowseReply calls on the field it finds. False, changing nothing,
    //! when \p serial is not the pending request's, the path is empty, the
    //! field takes no edit or the path is the one shown.
    bool takeReply(unsigned serial, const String &path);
    //! The pending request's serial, 0 for none.
    unsigned browseSerial() const { return m_browseSerial; }

    //! Whether the file system can be asked (false in the web tree).
    static bool existsCheckAvailable();
    //! The exists-validator's check: an error text for \p path in \p mode,
    //! empty when it passes. An empty path passes (whether one is required
    //! is the app's). OpenFile: the path must name something that exists and
    //! is no folder; Folder: a folder that exists; SaveFile: no folder, and
    //! its parent folder (if it names one) must exist. Without a file system
    //! every path passes.
    static String checkExists(const String &path, Mode mode);
    //! Installs, with \p on, checkExists() for the field's mode (read when it
    //! runs) as the field's validator, run \p when; off removes it (the
    //! error kept, as setValidator(nullptr) does). An app that wants its own
    //! check too gives setValidator() a validator of its own calling
    //! checkExists().
    void setExistsValidation(bool on, ValidateOn when=ValidateOn::FocusLoss);

    //! The name of a drag package that carries a path in its text.
    static constexpr const char *PathPackageName="gweni.path";
    //! Makes \p source draggable with a path package of \p path (its
    //! dragAndDrop_setPackage, then the package's text).
    static void setPathPackage(Base *source, const String &path);

    //! Whether a path package is over the field now.
    bool isDropHighlighted() const override { return m_dropHover; }

    bool dragAndDrop_canAcceptPackage(draganddrop::Package *package) override;
    void dragAndDrop_hoverEnter(draganddrop::Package *package, int x, int y) override;
    void dragAndDrop_hoverLeave(draganddrop::Package *package) override;
    bool dragAndDrop_handleDrop(draganddrop::Package *package, int x, int y) override;

    internal::FilePathBrowseButton *getButton() const { return m_button; }

    //! The button follows: disabled with the field and while it is
    //! read-only.
    void setDisabled(bool disabled) override;
    void setEditable(bool editable) override;

    //! The button's room, while it shows: the text, its selection and caret
    //! are clipped and scrolled left of it.
    int textClipRightInset() const override;

    bool onKeyDown(bool down) override;
    bool onKeyF4(bool down) override;
    void onLostKeyboardFocus() override;

protected:

    void updateButton();
    //! A browse reply's or a drop's path, taken as the user's pick (see the
    //! class comment): false, changing nothing, when the field takes no edit
    //! or the path is empty or the one shown.
    bool takePath(const String &path);
    void setDropHover(bool hover);
    void onButtonPressed(event::Info info);

    Mode m_mode=Mode::OpenFile;
    std::vector<Filter> m_filters;
    BrowseHandler m_browseHandler;
    //! The request a reply must name to be taken; 0 for none pending.
    unsigned m_browseSerial=0;
    unsigned m_lastBrowseSerial=0;
    //! Rearmed by release or focus loss, independently of pending replies.
    bool m_browseDownHeld=false;
    bool m_browseF4Held=false;

    internal::FilePathBrowseButton *m_button=nullptr;
    //! A path package is over the field.
    bool m_dropHover=false;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_filepatheditor_h_
