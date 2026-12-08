/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_textbox_h_
#define _gweni_controls_textbox_h_

#include <gweni/platforms/baseRender.h>
#include <gweni/controls/base.h>
#include <gweni/controls/caretBlink.h>
#include <gweni/controls/label.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/text/undoStack.h>

#include <functional>
#include <memory>

namespace gweni
{
namespace anim
{
class Animation;
}

namespace controls
{

//! When a TextBox's validator runs (TextBox::setValidator): on every change of
//! its text, when it loses the keyboard focus, or both (Change|FocusLoss).
//! Return in a single-line box runs it whichever is set.
enum class ValidateOn: unsigned int
{
    Change=1,
    FocusLoss=2
};

inline ValidateOn operator|(ValidateOn a, ValidateOn b)
{
    return static_cast<ValidateOn>(static_cast<unsigned int>(a)|static_cast<unsigned int>(b));
}

inline bool operator&(ValidateOn a, ValidateOn b)
{
    return (static_cast<unsigned int>(a)&static_cast<unsigned int>(b)) != 0;
}

class GWENI_EXPORT TextBox:public Label
{
    GWENI_CONTROL(TextBox, Label);

public:
    //! A touch drag on a box with the keyboard focus selects its text, as
    //! the mouse's does; on any other it scrolls what the box is in
    //! (Base::keepsTouchDrag()).
    bool keepsTouchDrag() const override;
    ~TextBox() override;
    //! Points the message line's Text at the skin's font before its own goes.
    void preDelete(skin::Base *skin) override;

    void renderFocus(skin::Base * /*skin*/) override {}

    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;
    void arrange(skin::Base *skin, Dim dim) override;
    void postLayout(skin::Base *skin) override;

    //! Flips the caret's blink phase when it is due, if focused. Its
    //! animation is registered only while the box has the focus.
    void updateCaretBlink() override;
    double nextCaretBlinkTime() override { return m_caretBlink.nextEdge(this); }

    void onKeyboardFocus() override;
    void onLostKeyboardFocus() override;

    bool onChar(gweni::UnicodeChar c) override;

    //! The app's text: it is no edit, so it clears the undo history.
    void setText(const String &str, bool doEvents=true) override;

    //! A hint shown in the skin's PlaceholderText colour while the box is
    //! empty and does not have the keyboard focus (imgui's InputTextWithHint).
    //! It is not content: getText(), the caret, the length limit and the box's
    //! size see only the typed text, and a hint wider than the box is clipped
    //! by it. An empty string means no hint.
    virtual void setPlaceholder(const String &str);
    const String &getPlaceholder() const;
    //! Whether the hint is drawn now.
    bool isPlaceholderShown() const { return m_placeholder && m_placeholder->visible(); }
    //! The hint's Text, nullptr until a hint is set: placed like the typed
    //! text, inside the same padding with the same alignment and font.
    const internal::Text *getPlaceholderText() const { return m_placeholder; }

    //! \name The field validation state
    //! A message line under the field part (the frame, the text, the caret
    //! and any docked children such as a NumericUpDown's buttons): an error
    //! (setError) in the skin's ErrorText colour, the field drawn in its
    //! error look, or else the helper text (setHelperText) in HelperText.
    //! The line is a Text of its own, made on first use: not content (not
    //! getText(), not selectable, not scrolled with the text), never masked
    //! in a PasswordTextBox, one line in the field's font one size smaller,
    //! cut at the box's right edge. A press on it leaves the caret and the
    //! selection as they are.
    //!
    //! Its room (getMessageRoom()) is added to the box's requested height
    //! (requestedSizeExtra) and to its bottom padding, below the field
    //! padding the app sets (getPadding() and setPadding() are the field's),
    //! from the first setError, setHelperText, setValidator or
    //! setReserveMessageLine(true)
    //! on, so a field grows once, and from then on a message set, changed or
    //! cleared lays out the box alone.
    //! \{

    //! Puts the field in its error state, \p text on the message line, or,
    //! with an empty one, out of it (the helper text back, if any). Fires
    //! onErrorChanged once per change of the error text.
    virtual void setError(const String &text);
    void clearError() { setError(String()); }
    bool hasError() const;
    const String &getError() const;

    //! Shown on the message line while the field has no error; empty for none.
    virtual void setHelperText(const String &text);
    const String &getHelperText() const;

    //! The error text for a text, empty for a valid one.
    using Validator=std::function<String(const String &)>;

    //! Checks the text (getText(), a PasswordTextBox's password, after a
    //! TextBoxNumeric's filtering) and puts its result on the error through
    //! setError, \p when: in onTextChanged, before onTextChangedCaller fires,
    //! and/or as the focus is lost, before onLostFocusCaller fires; Return in
    //! a single-line box runs it in either case, before onReturnPressedCaller.
    //! Setting one runs nothing. A null one removes it, keeping the error.
    void setValidator(Validator validator, ValidateOn when=ValidateOn::FocusLoss);
    bool hasValidator() const;
    //! Runs the validator now (a form's Submit) and returns whether the field
    //! is valid: without a validator, whether it has no error.
    bool validate();

    //! Keeps the message line's room in the box's height whether or not it
    //! shows anything, so the first message lays out the box alone too. Off
    //! gives the room back only while nothing is shown and no validator is set.
    void setReserveMessageLine(bool reserve);
    bool reservesMessageLine() const;

    //! The message line's room in units (its line, and the gap above it), 0
    //! while none is reserved. Measured in the box's Y measure.
    int getMessageRoom() const;
    //! The height of the field part: the box less the message line's room.
    int getFieldHeight() const { return getHeight()-getMessageRoom(); }
    //! The message line's Text, nullptr until the line is first used.
    const internal::Text *getMessageText() const;
    //! The text on the message line now: the error, else the helper text.
    const String &getMessage() const;

    //! The field's own padding: the box's, less the message line's room.
    const Padding &getPadding() const override;
    void setPadding(const Padding &padding) override;

    //! Fired when the error text changes (setError), with this box.
    event::Caller onErrorChanged;
    //! \}

    using Label::setFont;
    void setFont(const gweni::Font &font) override;
    void setTextPadding(const Padding &padding) override;
    void setTextAlignment(Alignment alignment) override;
    void setWrap(bool b) override;

    //! Edits at the caret, each recorded on the undo stack (getUndoStack()),
    //! as typing when it comes from the keyboard, as a paste from Ctrl+V,
    //! and as an edit of its own (EditKind::Other) when the app calls it.
    virtual void insertText(const gweni::String &str);
    virtual void deleteText(int iStartPos, int iLength);

    //! Takes back the last undo step (Ctrl+Z), or does it again (Ctrl+Y,
    //! Ctrl+Shift+Z): the text, the caret and the selection as they were
    //! before, or after, it, with one onTextChanged. False, changing
    //! nothing, with no step to take or in a box that is not editable.
    virtual bool undo();
    virtual bool redo();
    //! Every edit of the box's text from its keyboard, its clipboard or
    //! insertText/deleteText, in steps (text::UndoStack's coalescing rules:
    //! typing joins a step until the caret moves, a newline is typed, the
    //! kind of edit changes or a second passes on the platform clock).
    //! Positions in its records are (0, byte offset into getText()).
    text::UndoStack &getUndoStack() { return m_undo; }
    const text::UndoStack &getUndoStack() const { return m_undo; }

    virtual void refreshCursorBounds();
    //! The selection and caret rectangles, from where m_text is now.
    void updateCursorRects();

    //! Where the caret goes, one unit wide and line-high, in this control's
    //! own coordinates (add getRenderBounds()'s position for its parent's).
    const gweni::Rect &getCaretBounds() const { return m_rectCaretBounds; }
    //! The selection behind the selected glyphs, same coordinates; empty
    //! without a selection, and always in a wrapped (multiline) box.
    const gweni::Rect &getSelectionBounds() const { return m_rectSelectionBounds; }
    //! The caret's blink phase: whether it is lit, when the box has the focus.
    bool isCaretVisible() const { return m_caretBlink.visible(); }
    //! Whether the box draws a caret while it has the focus (true): a
    //! KeyBindingEditor, which takes no typing, draws none and runs no blink.
    virtual bool showsCaret() const { return true; }
    //! The z of the glyphs' run: a rect drawn at it is behind every glyph.
    int getTextZIndex() const { return m_text->getZIndex(); }

    //! \name An input method's composition
    //! The text an input method is composing (a Japanese word before its
    //! kanji are chosen, a dead key's accent, a phone keyboard's word) shows
    //! inline in place of the selection, or at the caret, underlined, the
    //! caret \p caret bytes into it and the text after it moved along; it is
    //! not in getText() and fires no onTextChanged. commitComposition() puts
    //! \p text there as typing it would (one edit, one onTextChanged), and
    //! cancelComposition() (or Escape) gives back the text, caret and
    //! selection the composition began from. An update with no text cancels.
    //! Anything else that edits or moves the caret (a key, a click, a paste,
    //! insertText(), the focus leaving) commits what is composed first; the
    //! app's setText() drops it. A box that is not editable, and a
    //! PasswordTextBox, show no composition: a commit is typed.
    //! The canvas gives them from Canvas::inputComposition*.
    //! @{
    void setComposition(const String &text, int caret);
    void commitComposition(const String &text);
    void cancelComposition();
    bool isComposing() const { return m_composition != nullptr; }
    //! The composing text, empty with none.
    const String &getComposition() const;
    //! The underline under the composing text, in getCaretBounds()'s
    //! coordinates: one unit high at the bottom of its line; empty with no
    //! composition (or one wrapped onto two lines).
    const gweni::Rect &getCompositionBounds() const { return m_rectCompositionBounds; }
    bool onCompositionUpdate(const String &text, int caret) override;
    bool onCompositionCommit(const String &text) override;
    bool onCompositionCancel() override;
    //! @}

    //! The committed text: a composition's is shown, not in it.
    const String &getText() const override;
    //! A key pressed during a composition commits it first, but Escape,
    //! which cancels it, and a modifier, which does nothing to it (nor does a
    //! release, or a held key's repeat of a modifier).
    bool onKeyPress(int key, bool press=true) override;

    bool onKeyReturn(bool down) override;
    //! With setEscapeCancelsEdit(true) and an edit in progress, reverts the
    //! text to the one the edit began from and cancels it; passed on
    //! otherwise, so a dialog or a popup around the box still takes it.
    bool onKeyEscape(bool down) override;
    bool onKeyBackspace(bool down) override;
    bool onKeyDelete(bool down) override;
    bool onKeyRight(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyHome(bool down) override;
    bool onKeyend(bool down) override;

    bool AccelOnlyFocus() override { return true; }

    void onPaste(event::Info info) override;
    void onCopy(event::Info info) override;
    void onCut(event::Info info) override;
    void onSelectAll(event::Info info) override;
    void onUndo(event::Info info);
    void onRedo(event::Info info);

    void onMouseDoubleClickLeft(int x, int y) override;

    virtual void eraseSelection();
    virtual bool hasSelection();
    virtual String getSelection();

    virtual void setCursorPos(int i);
    virtual void setCursorend(int i);
    //! The caret and the other end of the selection, byte offsets into
    //! getText() (equal without a selection).
    int getCursorPos() const { return m_cursorPos; }
    int getCursorEnd() const { return m_cursorEnd; }

    void setMaxTextLength(int maxLength) { m_maxTextLength=maxLength; }
    int getMaxTextLength() const { return m_maxTextLength; }

    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

    //! Not editable, the box takes no composition and asks for no keyboard
    //! (platform::setTextInputRect); made so while composing, it commits
    //! what was composed first. It is the box's read-only state:
    //! asValueEditor()->setReadOnly(true) is setEditable(false), and either
    //! sets the other (the selection and Ctrl+C still work).
    virtual void setEditable(bool b);
    bool isEditable() const { return m_editable; }

    //! Whether Escape, during an edit, puts back the text the edit began from
    //! (and cancels it, asValueEditor()'s Cancel). Off by default: a plain
    //! box takes no Escape, so a dialog's Escape still closes the dialog.
    void setEscapeCancelsEdit(bool cancels) { m_escapeCancelsEdit=cancels; }
    bool getEscapeCancelsEdit() const { return m_escapeCancelsEdit; }

    //! Makes this box ask for its string's width instead of its request,
    //! however it is flagged (see sizedByRequest): for a box whose parent
    //! fits its text, as a property row fits its value, so the string is no
    //! longer scrolled in a box of a fixed width. Off by default.
    void setSizedByText(bool sizedByText);
    bool sizedByText() const { return m_sizedByText; }

    virtual void setSelectAllOnFocus(bool b)
    {
        m_selectAll=b;
        if(b)
            onSelectAll(this);
    }

    virtual void makeCaretVisible();

    virtual void onEnter();

protected:
    //! A box's content is the size it was asked for, on every size flag, as
    //! a ScrollControl's is: its string scrolls inside it, so typing never
    //! changes its preferred size, and a box with a non-Fixed flag fills what
    //! its parent gives it on that axis (a Top dock's width, say) without
    //! growing with its text. In X unless setSizedByText(); in Y only when
    //! its text wraps (a TextBoxMultiline), since one line's height does not
    //! change with the string, so an Elastic height is still the text line's
    //! (a property row's box). With no request it asks for its string.
    bool sizedByRequest(Dim dim) const override;
    //! The message line's room, in Y (see setReserveMessageLine).
    int requestedSizeExtra(Dim dim) const override;

    //! A string that fits is placed by the text alignment in this box's
    //! padded content box, like any Label's (Placement::Parent).
    void alignText(Alignment textAlignment);
    //! A string that does not fit is scrolled to where the caret needs it:
    //! this box places it (Placement::Owner) at (x, y), at the size \p text
    //! measured, as wide as the content box when it wraps.
    void placeScrolledText(int x, int y, const Size &text);

public:

    bool needsInputChars() override { return true; }

    virtual void moveCaretToend();
    virtual void moveCaretToStart();

    //! The user's edits (docs/architecture.md -> "The edit lifecycle"):
    //! typing, a delete, a paste, a cut, an undo or a redo begins an edit
    //! (an Update per change of the text), Return in a single-line box or a
    //! lost focus commits it, and Escape cancels it with
    //! setEscapeCancelsEdit(true). Its value as text is getText(), set back
    //! through setText().
    //!
    //! Mixed (asValueEditor()->setMixed()) the box shows no text and
    //! ValueEditor::MixedText as its hint, focused too; the text beneath is
    //! kept (setText() meanwhile replaces it, unshown; getText() is "") and
    //! shows again when the app clears mixed. The user's first change of the
    //! text (typing, a delete, a paste) clears it in that edit, keeping what
    //! was typed, so typed entry starts empty; Escape cancelling that edit
    //! (setEscapeCancelsEdit) makes it mixed again. A paste through
    //! asValueEditor() sets the text beneath and shows it.
    ValueEditor *asValueEditor() override { return &m_edits; }

    //! Whether the box is drawn in the drop target look (the skin's
    //! TextBoxDropTarget): a drag it would take is over it (a
    //! FilePathEditor's path package). False by default.
    virtual bool isDropHighlighted() const { return false; }

    event::Caller onTextChangedCaller;
    event::Caller onReturnPressedCaller;
    //! Fired when the box loses the keyboard focus, after its caret stopped:
    //! Return (which moves the focus on), Tab, a click elsewhere, hiding it.
    //! It comes before the lost focus's commit, so its handler's work on the
    //! value (a ColorEdit's clamp) is inside the edit.
    event::Caller onLostFocusCaller;

    static constexpr int NO_MAX_LENGTH=-1;

protected:

    void onTextChanged() override;

    //! Every focus change repaints the box through redraw(), once the focus
    //! has moved (Base::focus and unfocus, which the canvas drops a hidden or
    //! input-disabled control's focus through): the hint's visibility follows
    //! it there.
    void updateColors() override;
    //! Shows the hint if there is one, the box is visible and empty and does
    //! not have the focus (or placeholderWhileFocused()); hides it otherwise.
    //! Only ever toggles its visibility, so nothing is laid out again.
    void updatePlaceholder();
    //! The hint's Text given \p str (made by the first one not empty).
    void showPlaceholderText(const String &str);
    //! The mixed state set or cleared (the state handler).
    void mixedChanged();
    //! Whether the hint shows while the empty box has the focus too (a
    //! CommandPalette's field, which always has it while open); false.
    virtual bool placeholderWhileFocused() const { return false; }
    //! Whether an input method's composition shows in the box (true): a
    //! PasswordTextBox's is only typed when committed.
    virtual bool allowsComposition() const { return m_editable; }
    //! Whether the platform's text input is asked for as a password's
    //! (platform::TextInputKind::Password): a PasswordTextBox's; false.
    virtual bool takesPassword() const { return false; }

    virtual bool isTextAllowed(const gweni::String &/*str*/, int /*pos*/)
    {
        return true;
    }

    //! The text this box holds for \p str, applied by insertText (before the
    //! selection is erased, isTextAllowed and the length cap) and setText.
    //! One line: the trailing line breaks dropped, every other one ("\r\n",
    //! a lone "\r", "\n") and every "\t" one space. Returns false, leaving
    //! \p converted alone, when \p str needs no conversion (so the common
    //! case copies nothing); true with the result in \p converted otherwise.
    //! A result needs no conversion again.
    virtual bool normalizeText(const String &str, String &converted) const;

    //! Positions are byte offsets into getText(); m_text may show other text
    //! for it (a PasswordTextBox's mask). displayPos maps a getText() offset
    //! to m_text's, realPos maps one of m_text's back, and every caret,
    //! selection, click and scroll query of m_text goes through them. The
    //! identity here.
    virtual int displayPos(int realPos) const { return realPos; }
    virtual int realPos(int displayPos) const { return displayPos; }

    //! Mixed's own text change (mixedChanged()): \p text becomes getText()
    //! with no event, the history kept. A PasswordTextBox shows its mask.
    virtual void setMixedShownText(const String &text) { ParentClass::setText(text, false); }

    //! Holds the mouse for the press under way (MouseFocus) to its release,
    //! keeping the selection: its moves and its release move no caret. For a
    //! press that selected the text (a select-all box's first one, a
    //! double-click, a SearchComboBoxField's opening one).
    void holdPressKeepingSelection();

    bool m_editable;
    bool m_selectAll;
    //! The press under way holds the mouse through holdPressKeepingSelection().
    bool m_pressKeepsSelection=false;

    int m_cursorPos;
    int m_cursorEnd;
    int m_cursorLine;

    int m_maxTextLength;

    gweni::Rect m_rectSelectionBounds;
    gweni::Rect m_rectCaretBounds;
    gweni::Rect m_rectCompositionBounds;

    //! A composition under way: the text and caret it began from, the
    //! range of that text it replaces (the selection) and what it shows.
    struct Composition
    {
        String committed;
        int from=0;
        int to=0;
        int cursorPos=0;
        int cursorEnd=0;
        String text;
    };
    std::unique_ptr<Composition> m_composition;
    //! Puts back the text, caret and selection the composition began from,
    //! and ends it; unless the platform's input method ended it
    //! (onComposition*), the platform's composition is ended too
    //! (platform::endTextComposition).
    void endComposition();
    //! Commits what is being composed, if anything (an edit's guard).
    void commitPendingComposition();
    //! What onLostKeyboardFocus() does first: commits what is being composed
    //! and ends the platform's composition if focus() did not already. A
    //! subclass that reads its text as the focus leaves (SectionedEdit) calls
    //! it before it reads, so the composed word is in the text it reads.
    void commitCompositionOnFocusLoss();
    //! Tells the platform where the caret is, for its text input
    //! (platform::setTextInputRect), while the box has the focus.
    void reportTextInput();

    //! Lights the caret and holds it lit for a while (an edit, a move).
    void keepCaretLit();

    bool m_sizedByText=false;
    //! The caret's blink, its animation registered from the focus arriving
    //! until it leaves (or the blink finds the box unfocused).
    internal::CaretBlink m_caretBlink;

    //! The hint, a second Text beside m_text, made by the first setPlaceholder.
    internal::Text *m_placeholder=nullptr;

    //! The message line's state, made by its first use, so a box with no
    //! validation state holds only this pointer.
    struct MessageLine;
    std::unique_ptr<MessageLine> m_message;
    //! The message line, made (and its room reserved) at once.
    MessageLine &messageLine();
    //! Reserves the line's room, or gives it back; lays the box out again.
    void setMessageReserved(bool reserved);
    //! Sets the line's Text to getMessage() in its colour, and the box's look.
    void refreshMessage();
    //! Measures the room in the line's font, adding it to the bottom padding.
    void updateMessageRoom();
    //! Whether a point in canvas coordinates is on the message line.
    bool onMessageLine(int x, int y);

    //! The selection as the undo stack records it: anchor m_cursorEnd, caret
    //! m_cursorPos.
    text::Selection currentSelection() const;
    //! Sets the text of an edit, an undo or a redo through setText without
    //! clearing the undo history. False, with the history cleared, when the
    //! text was set again inside it (an onTextChanged handler): the edit is
    //! then not recorded.
    bool setEditedText(const String &str);
    //! insertText's work: the erase of a selection and the insert, which
    //! insertText reports as one Update.
    void insertTextReplacing(const String &str);
    //! Called by setText() for a text that changes: an edit's own set keeps
    //! the history, any other clears it.
    void textSetting();
    //! Clears the history for a step that does not fit the text; false.
    bool historyLost();
    //! Records an applied edit at \p start that took out \p removed and put
    //! in \p inserted, with the selection \p before it and the current one
    //! after it, as m_editKind.
    void recordEdit(int start, const String &removed, const String &inserted, const text::Selection &before);
    //! Sets the text an undo or redo step leaves, then its selection.
    void applyUndoStep(const String &str, text::Selection selection);

    //! What the edits made now are, for the undo stack's coalescing: set by
    //! the key, char and clipboard handlers around their edits.
    struct EditKindScope
    {
        EditKindScope(TextBox &box, text::EditKind kind): m_box(box), m_previous(box.m_editKind) { box.m_editKind=kind; }
        ~EditKindScope() { m_box.m_editKind=m_previous; }

        TextBox &m_box;
        text::EditKind m_previous;
    };

    text::UndoStack m_undo;
    text::EditKind m_editKind=text::EditKind::Other;
    //! Set while an edit sets the text, so setText() keeps the history;
    //! taken by that setText before its onTextChanged.
    bool m_applyingEdit=false;
    //! The text changes setText() made, for setEditedText to see one nested
    //! in its own.
    unsigned int m_textSets=0;
    //! onTextChanged()'s calls: what tells an edit changed the text, with no
    //! copy of it.
    unsigned int m_textChanges=0;

protected:
    //! The text the edit in progress began from, for Escape to put back.
    String m_editStartText;
    bool m_escapeCancelsEdit=false;
    //! Set while Return's release moves the focus on: the lost focus leaves
    //! the commit to onEnter(), after a subclass's own Return work.
    bool m_returning=false;
    //! Inside an insert (insertText): its erase and its insert are one change
    //! of the text, one Update, reported as it ends.
    int m_editBatch=0;

    //! Mixed: the text and the hint beneath the dash.
    String m_mixedText;
    String m_mixedPlaceholder;
    //! Set while the user's typing clears mixed (the typed text stays), and
    //! while an Escape makes it mixed again (the text beneath stays).
    bool m_typingUnmixes=false;
    bool m_remixing=false;
    //! Whether the edit in progress cleared mixed.
    bool m_editBeganMixed=false;

    //! The value's parser (setValueText(), a paste).
    bool parseValueText(const String &text);

    ValueEditor m_edits{this, [this]() { return getText(); }, [this](const String &text) {
        return parseValueText(text);
    }};
};


class GWENI_EXPORT TextBoxNumeric: public TextBox
{
public:

    GWENI_CONTROL(TextBoxNumeric, TextBox);

public:
    virtual float GetFloatFromText();

private:

    bool isTextAllowed(const gweni::String &str, int pos) override;

};


class GWENI_EXPORT TextBoxMultiline: public TextBox
{
public:

    GWENI_CONTROL(TextBoxMultiline, TextBox);

public:
    bool onKeyReturn(bool down) override;
    void makeCaretVisible() override;

    bool onKeyHome(bool down) override;
    bool onKeyend(bool down) override;
    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;

    virtual int getCurrentLine();

protected:

    //! Lines: "\r\n" and a lone "\r" become "\n"; "\n" and "\t" are kept.
    bool normalizeText(const String &str, String &converted) const override;

    //! How many codepoints pos is from the start of its line.
    int columnOf(int pos);
    //! The position that many codepoints into the line, or its last caret.
    int columnOnLine(int line, int column);

};


class GWENI_EXPORT PasswordTextBox: public TextBox
{
public:

    GWENI_CONTROL(PasswordTextBox, TextBox);

public:
    void setText(const String &str, bool doEvents=true) override;

    //! The character shown for each codepoint of the password, "*" by
    //! default: exactly one valid UTF-8 codepoint (a U+2022 bullet, say), which the mask
    //! is rebuilt with at once. Anything else (empty, two codepoints, invalid
    //! UTF-8) is refused, keeping the current one; returns whether it took it.
    virtual bool setPasswordChar(const String &c);
    //! The same for an ASCII character; any other byte is refused.
    bool setPasswordChar(const char c);
    const String &getPasswordChar() const { return m_passwordChar; }

    const String &getText() const override { return m_realText; }
    //! The password's length in bytes, as getText()'s, not the mask's.
    int textLength() override { return static_cast<int>(m_realText.length()); }

    //! The password never reaches the clipboard: Ctrl+C does nothing, and so
    //! does Ctrl+X, which neither copies nor deletes the selection (a delete
    //! alone would look like a cut that worked). Both keys are still taken
    //! by the box. Paste and select-all are TextBox's.
    void onCopy(event::Info) override {}
    void onCut(event::Info) override {}

protected:

    //! A password shows no composition: the committed text is typed (the
    //! canvas types one still composing as the focus leaves,
    //! Canvas::commitHeldComposition), and the platform is asked for a
    //! password's input, which composes nothing.
    bool allowsComposition() const override { return false; }
    bool takesPassword() const override { return true; }

    //! A mask character for each codepoint of the password: its offsets are
    //! the number of codepoints before a getText() offset times the mask
    //! character's bytes. A byte utf8Next steps over alone (an invalid one)
    //! is one codepoint here too.
    int displayPos(int realPos) const override;
    int realPos(int displayPos) const override;
    void setMixedShownText(const String &text) override;

    //! Shows the mask for m_realText, one m_passwordChar per codepoint.
    void updateMask();

    String m_passwordChar;
    String m_realText;
};

}
}
#endif//_gweni_controls_textbox_h_
