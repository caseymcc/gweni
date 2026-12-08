/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_searchcombobox_h_
#define _gweni_controls_searchcombobox_h_

#include <gweni/controls/button.h>
#include <gweni/controls/chip.h>
#include <gweni/controls/comboBox.h>
#include <gweni/controls/filteredList.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/virtualList.h>

#include <vector>

namespace gweni
{
namespace controls
{

class SearchComboBox;

namespace internal
{

class SearchComboBoxOptions;

//! A SearchComboBox's open list: a Menu on the canvas, opened next to its box
//! (Menu::openNextTo, Below), so the canvas follows the box with it in the
//! frame the box moves, closes it on a press outside it and its box, and
//! leaves a Popup the box is in open under it. It is as wide as its box, set
//! in its own arrange from the box's canvas rect, and holds one
//! SearchComboBoxOptions docked Top, so the Menu's own scrolling is unused.
//! Drawn by Menu's renderer, the skin's lookup walking up the parent types.
class GWENI_EXPORT SearchComboBoxList: public Menu
{
public:

    GWENI_CONTROL(SearchComboBoxList, Menu);

public:
    //! Tells its box: a canvas tearing down can delete the list first.
    ~SearchComboBoxList() override;

    void setComboBox(SearchComboBox *box) { m_box=box; }
    void setOptions(SearchComboBoxOptions *options) { m_options=options; }

    //! In Y, the shown rows' height, min(the options' item count,
    //! MaxShownRows) rows, and its padding: the options list below them is
    //! cut off.
    void calculateSize(skin::Base *skin, Dim dim) override;

    //! A press on it (a row, the bar) leaves the keyboard focus with the box
    //! or its field, so a click picks with the field still focused.
    bool pressKeepsKeyboardFocus() override { return true; }

    //! Nothing: its one child is its box's SearchComboBoxOptions, which the
    //! box points to; the box's options are cleared through the box.
    void clear() override {}

    //! Next to its box, as wide as the box's canvas rect, in each axis's
    //! arrange: the box was arranged before it in the pass (the list comes
    //! after the box's top-level ancestor among the canvas's children), its
    //! width final by the Y arrange at the latest (a ScrollControl arranges
    //! its children in X in its Y arrange), which is where the list's own
    //! ScrollControl lays its content out in X.
    void arrange(skin::Base *skin, Dim dim) override;

private:
    //! The width of the box as drawn, or -1 when the list is not open next
    //! to it on the canvas.
    int boxWidth();

    SearchComboBox *m_box=nullptr;
    SearchComboBoxOptions *m_options=nullptr;
};

//! The list of a SearchComboBox: a VirtualList of SearchComboBoxRows over the
//! box's shown options, SearchComboBox::MaxShownRows rows high whatever their
//! count (scrolling past them), so its pool is the same for any query: the
//! Menu holding it is as high as the shown rows and cuts it there. The Menu
//! paints the backdrop, so it draws nothing itself.
class GWENI_EXPORT SearchComboBoxOptions: public VirtualList
{
public:

    GWENI_CONTROL(SearchComboBoxOptions, VirtualList);

public:
    //! In Y, MaxShownRows rows.
    void calculateSize(skin::Base *skin, Dim dim) override;
};

//! A row of a SearchComboBox's list, pooled by its SearchComboBoxOptions and
//! bound to a shown option. Drawn as a MenuItem is: nothing while idle, the
//! MenuHover surface while it shows the box's highlighted option (which a
//! mouse move over it makes it). It takes no keyboard focus, so a press on it
//! leaves the focus where it was; a click picks its option (the list's
//! onItemPressed). Disabled, it is the "No matches" row: Button's disabled
//! text colour, no highlight, a press that does nothing; or, a header too, a
//! category's header row, the same in the skin's SearchComboHeaderText.
class GWENI_EXPORT SearchComboBoxRow: public VirtualListRow
{
public:

    GWENI_CONTROL(SearchComboBoxRow, VirtualListRow);

public:
    void setComboBox(SearchComboBox *box) { m_box=box; }

    //! Whether it shows the box's highlighted option; a change redraws it.
    void setHighlighted(bool highlighted);
    bool isHighlighted() const { return m_highlighted; }
    //! Whether it shows a check, for an option a multi-select box has
    //! picked; a change redraws it.
    void setChecked(bool checked);
    bool isChecked() const { return m_checked; }
    //! Whether it shows a category's header (disabled too); a change
    //! redraws it.
    void setHeader(bool header);
    bool isHeader() const { return m_header; }
    //! The option's icon (an image under the resources, "" for none) in an
    //! icon column of SearchComboBox::IconSize at the row's left, kept while
    //! \p column is on (the box's options have icons). The icon panel is made
    //! the first time the column is on and kept, so binding the row again
    //! makes no control; the same icon again changes nothing.
    void setIcon(const String &icon, bool column);
    //! The icon's panel, or null before the column was first on.
    ImagePanel *getIconPanel() const { return m_icon; }

    //! The icon at the left of its icon column, centred down the row.
    void arrange(skin::Base *skin, Dim dim) override;
    //! Disabled by the box's selection limit, a click's release tells the
    //! box of the refused pick (Button's press ignores a disabled row).
    void onMouseClickLeft(int x, int y, bool down) override;

    //! A real move of the mouse over it highlights its option; a hover that
    //! only follows the rows scrolling under a resting mouse does not, so
    //! the keyboard's highlight stays where the keys put it.
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

    //! MenuItem's colours: Button's, its hover colour while highlighted.
    void updateColors() override;

private:
    SearchComboBox *m_box=nullptr;
    bool m_highlighted=false;
    bool m_checked=false;
    bool m_header=false;
    bool m_iconColumn=false;
    ImagePanel *m_icon=nullptr;
};

//! A filterable SearchComboBox's text field: a TextBox over the box's text
//! area (the box places it, owner-placed, the box's text inset and the
//! chevron's column kept clear), drawn with no frame of its own (the
//! box's surface is behind it), its selection and caret as a TextBox's. It
//! shows the selected option's label until the user edits it; each edit is
//! the box's query. Up, Down, Return and Escape go to the box; a click on it
//! with the list closed opens the list and selects its text, so typing
//! replaces it; losing the keyboard focus closes the list and gives the
//! selection's label back.
class GWENI_EXPORT SearchComboBoxField: public TextBox
{
public:

    GWENI_CONTROL(SearchComboBoxField, TextBox);

public:
    void setComboBox(SearchComboBox *box) { m_box=box; }

    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    bool onKeyReturn(bool down) override;
    bool onKeyEscape(bool down) override;
    //! In an empty field of a multi-select box, it takes the last pick away.
    bool onKeyBackspace(bool down) override;
    //! With the list closed a press opens it with the text selected, and
    //! neither it nor its release places the caret (the TextBox's would
    //! cut the selection at the click).
    void onMouseClickLeft(int x, int y, bool down) override;
    void onLostKeyboardFocus() override;

    //! The text the box shows (no edit: no onTextChanged, the history
    //! cleared), the caret at its end.
    void showText(const String &text);

    //! One edit for the box however many text changes it makes (typing over
    //! a selection erases it, then inserts).
    void insertText(const String &str) override;

protected:
    //! Tells the box of the edit, once its insertText() is over.
    void onTextChanged() override;

private:
    SearchComboBox *m_box=nullptr;
    //! Inside insertText(), and whether the text changed there.
    bool m_inserting=false;
    bool m_changedInInsert=false;
    //! The box took the Return press: the release is the field's too, so it
    //! does not move the focus on as a TextBox's would.
    bool m_returnTaken=false;
};

}//namespace internal

//! A pick-one box over options held as data (a label and a name each), with
//! its list a VirtualList in a Menu, so the list costs the rows it shows
//! however many options there are. It is a Button, as ComboBox is (hover,
//! press, the selected option's label as its text), drawn like a ComboBox
//! (the textured skin's paintComboBox), and at rest a box showing the same
//! text at the same size draws the same pixels as one.
//!
//! A press opens the list below the box (above it where it would run past
//! the canvas's bottom) and a second press closes it; a click on a row picks
//! that option. While the list is open Up and Down move the highlight
//! through the shown options, wrapping, scrolling it into view, Return picks
//! it and Escape closes the list; while it is closed they change the
//! selection, as a ComboBox's do. A pick fires onSelection when it changes
//! the selection. The list follows the box: opened next to it, it is placed
//! in every layout pass the box moves in, in that frame, and it opens over a
//! Popup the box is in without closing it.
//!
//! Filterable (setFilterable(true)), a SearchComboBoxField over the box's
//! text area takes the keyboard (made on first use, so a plain box has none;
//! the box's own text is then empty and the field shows the selection).
//! Typing opens the list and shows the options whose label contains the
//! field's text, case-insensitively (ASCII letters; the lower-cased labels
//! are kept with the options), all of them for an empty text, and
//! highlights the first; no option matching shows one disabled "No matches"
//! row. Each edit fires onTextChangedCaller. A keystroke matches over the
//! options' data (an option whose label is the text highlighted before the
//! other matches), makes and deletes no control and binds again only the
//! rows whose option changed. The list closing without a pick (Escape, a
//! press outside it, the box toggling it) and the field losing the keyboard
//! focus give the field back the selection's label.
//!
//! Free text (setAllowCustomValue(true), which makes it filterable): a typed
//! text that is no option's label (case aside) shows an Add “<text>” row
//! after the matches (alone when nothing matches, in place of "No matches"),
//! highlighted when no option matches. Return on it, Return with the list
//! closed, or the field losing the focus, with such a text, fires
//! onCustomValue (the info's string the text). A handler may refuse it with
//! refuseCustomValue(): the field then keeps the text in the skin's
//! SearchComboRefusedText colour, until it is edited, Escape gives the value
//! back, or something is picked. Accepted, it is the value: getValue() is
//! the text, getSelectedIndex() NoOption, the field shows it, and the box
//! adds no option (the app may; a text that is an option's label picks that
//! option instead). The list closing on a press outside it leaves a
//! free-text box's field as it is, for Return or the lost focus to decide;
//! Escape gives the value back, over a Popup too (input::onKeyEvent offers
//! a focus inside the shown Popup the key before the canvas closes it; a
//! field outside it whose list the canvas closes on Escape, the list open
//! over the popup, gives it back through Canvas::closingOnEscape()).
//!
//! Multi-select (setMultiSelect(true)): the box holds picks, each shown as a
//! removable Chip in pick order, then the field when filterable, wrapped onto
//! rows in the box's own arrange (ChipGap and RowGap apart, the field after
//! the last chip when MinFieldWidth fits beside it), the box growing to its
//! rows (its height flag Expand, so a request is the least it is). A pick of
//! an option not picked adds it, of a picked one takes it away; picked rows
//! show a check; the list stays open, and a filterable box's field is emptied
//! for the next query. The chip's x, and Backspace in an empty field (or on
//! a plain box), take a pick away. Each change fires onSelectionChange once;
//! getSelectedIndices()/getSelectedValues() read the picks and
//! setSelectedIndices() sets them, firing nothing. With free text a taken
//! text is a pick of its own, a chip like the others. Up and Down on the
//! closed box open the list. The open list follows the box's new bottom edge
//! in the frame a chip wraps or goes.
//!
//! Categories (addOption()'s third argument, Option::category; one level):
//! the list shows the options with no category first, then each category's
//! under a header row of its text, the categories in the order first given,
//! each one's options in option order (FilteredList groups the matches). A
//! header row is in the same pool, bound like any row; it takes no
//! highlight, selection or press, Up and Down pass over it, and while
//! filtering a category with no match shows no header. Closed,
//! Up and Down step through the options in that order.
//!
//! Icons (addOption()'s fourth argument, Option::icon, an image under the
//! resources): once any option has one, every row keeps an IconSize column
//! at its left (an icon panel made once per pooled row, so a keystroke makes
//! no control; a row shown another icon loads it), a single-select box keeps
//! one before its text showing the selection's icon, and a multi-select pick's
//! chip shows its option's icon before its label.
//!
//! A selection limit (setMaxSelected(), multi-select): at it the unpicked
//! rows and the Add row show disabled and take no highlight or pick (the keys
//! pass over them, onPickRefused fires for one picked anyway), and taking a
//! pick away lifts it; reaching or leaving it binds the pooled rows again.
//!
//! The value is data, not an index: an app may replace the options at any
//! time (setOptions(), clearOptions() and addOption(), an async search's
//! results from onTextChangedCaller). The selection, and each multi-select
//! pick, stays on an option of the same label and name; while the options
//! hold none it is held, still the value (getValue(), the shown text, the
//! chip, getSelectedValues(), Escape and a lost focus showing it again) but
//! at no index (getSelectedIndex() NoOption, getSelectedIndices() leaving it
//! out), and is that option's again once one equal to it comes back. Only a
//! pick, the user's x or Backspace, or the app's setSelectedIndex() and
//! setSelectedIndices() change it. A box fitting its widest label changes
//! width with each result set: give a box whose options are search results a
//! width of its own.
class GWENI_EXPORT SearchComboBox: public Button
{
public:

    GWENI_CONTROL(SearchComboBox, Button);

public:
    //! One option: what the box and its list show, and the name an app keys
    //! it by (getValue()).
    struct Option
    {
        String label;
        String name;
        //! Empty for none; else the list shows it under a header of this
        //! text (the class).
        String category;
        //! An image under the resources, "" for none: shown in its row and
        //! on the box (or its chip) when picked (the class).
        String icon;
    };

    //! The list (closed or open) goes with the box.
    ~SearchComboBox() override;

    //! The chevron's column and the paddings are a ComboBox's.
    static constexpr int ChevronSize=ComboBox::ChevronSize;
    static constexpr int ChevronInset=ComboBox::ChevronInset;
    static constexpr int VerticalPadding=ComboBox::VerticalPadding;
    //! The most rows the open list shows; past them it scrolls.
    static constexpr size_t MaxShownRows=10;
    //! A row's text padding above and below its line (a MenuItem's).
    static constexpr int RowPaddingY=4;
    //! An option icon's side, in its row, on the box and on a chip, and the
    //! units between it and the text.
    static constexpr int IconSize=16;
    static constexpr int IconGap=4;
    //! A picked row's check: its side, and its inset from the row's right
    //! edge, inside the row's right text padding (RowPaddingRight).
    static constexpr int CheckSize=10;
    static constexpr int CheckInset=3;
    static constexpr int RowPaddingRight=16;
    //! No option selected or highlighted.
    static constexpr int NoOption=-1;

    //! Appends an option. A held selection or pick equal to it is its; the
    //! first one added to a box with no value (no selection, held or not, and
    //! no free-text value) is selected, with no event (as
    //! ComboBox::addItem), unless the field holds what the user typed, which
    //! it keeps, as setOptions() does.
    void addOption(const String &label, const String &name="", const String &category="",
        const String &icon="");
    //! Replaces the options. The selection stays on an equal option (the
    //! same label and name) among them, else it is held (the class); with
    //! nothing selected the first option is, unless the field holds what the
    //! user typed; a free-text value stays the value. Multi-select, each pick
    //! of an option stays on an equal one, else it is held, its chip
    //! staying. No event fires. While the field holds what
    //! the user typed (an app refilling the options from
    //! onTextChangedCaller), it keeps it and the open list shows the new
    //! options matching it; the value shows again when the edit ends. An
    //! open list's highlight goes to its first row (a refill from an
    //! onSelectionChange handler included).
    void setOptions(std::vector<Option> options);
    //! No options; the value is held, as setOptions({}) holds it
    //! (setSelectedIndex(NoOption) or setSelectedIndices({}) drop it).
    void clearOptions();

    size_t getOptionCount() const { return m_options.size(); }
    const Option &getOption(size_t index) const { return m_options[index]; }

    //! The selected option, or NoOption (nothing, a free-text value, or a
    //! held selection).
    int getSelectedIndex() const { return m_selected; }
    //! Whether the selection is held: an option no option equals now.
    bool isSelectionHeld() const { return m_held; }
    //! Selects option \p index (NoOption, or one out of range, for none),
    //! firing nothing; a free-text or held value is dropped.
    void setSelectedIndex(int index);
    //! The selected option's name (held or not), or its label when it has
    //! none; a free-text value's text; empty with nothing selected.
    String getValue() override;

    //! Fired once per pick or Up/Down step that changes the selection. The
    //! box goes on after its events: a handler deletes it with
    //! delayedDelete(), as any control. Each event comes after the box's own
    //! work (the list closed, the field showing the value), so a handler may
    //! move the focus (the next field of a form) or open a dialog: the box
    //! leaves the focus where it put it: the field losing the focus to it
    //! closes the list at once, and the rest of what a lost focus does (the
    //! value shown, a free-text box taking or refusing what it holds) is
    //! done once, after the handler and the box's work, never inside the
    //! handler. A handler's throw goes on to the box's caller.
    gweni::event::Caller onSelection;
    //! Fired once per edit of the field (the info's string is its text),
    //! after the list has opened or filtered for it; a handler refilling the
    //! options (setOptions()) filters it again, and one moving the focus
    //! leaves the box as a lost focus does.
    gweni::event::Caller onTextChangedCaller;
    //! Fired when a typed text that is no option's label is to become the
    //! value (the info's string); refuseCustomValue() from the handler keeps
    //! the value as it was.
    gweni::event::Caller onCustomValue;

    //! Free text (above); on, it makes the box filterable, which stays on
    //! while free text is allowed.
    void setAllowCustomValue(bool allow);
    bool isCustomValueAllowed() const { return m_allowCustom; }
    //! From an onCustomValue handler: the text is not taken.
    void refuseCustomValue() { m_refusing=true; }
    //! Whether the value is a free-text one (getValue() its text).
    bool hasCustomValue() const { return m_hasCustom; }
    //! Whether the field shows a text a handler refused.
    bool isCustomValueRefused() const { return m_refused; }
    //! The Add row's text for \p text: Add “text”.
    static String addRowText(const String &text);

    //! A text field over the box filters the list (above). Off again, the
    //! field is hidden and the box shows the selection itself.
    void setFilterable(bool filterable);
    bool isFilterable() const { return m_filterable; }
    //! The field, or null before setFilterable(true) first made it.
    internal::SearchComboBoxField *getField() const { return m_field; }
    //! What the shown options are matched against: the field's text since
    //! its last edit, empty while the list is closed or was opened unedited.
    const String &getQuery() const { return m_filter.query(); }
    //! The text of the disabled row shown when no option matches.
    static const char *noMatchesText() { return "No matches"; }

    //! Multi-select (above). Either way the picks or the selection start
    //! empty, firing nothing; on, the height flag becomes Expand, and off
    //! it is the one it was before.
    void setMultiSelect(bool multi);
    bool isMultiSelect() const { return m_multi; }
    //! The picked options, in pick order (free-text and held picks left
    //! out).
    std::vector<int> getSelectedIndices() const;
    //! Every pick's value, in pick order: an option's name (its label without
    //! one), a held one's included, or a free-text pick's text.
    std::vector<String> getSelectedValues() const;
    //! The picks become these options, in this order (out of range and
    //! repeated ones left out, free-text and held picks dropped), firing
    //! nothing.
    void setSelectedIndices(const std::vector<int> &indices);
    //! Whether option \p index is picked.
    bool isPicked(int index) const;
    //! The chips, in pick order.
    std::vector<Chip *> getChips() const;
    //! Fired once per change of the picks (the info's integer the option
    //! picked or taken away, NoOption for a free-text or held one).
    gweni::event::Caller onSelectionChange;

    //! The most picks a user may make, 0 (the default) for no limit. At it
    //! the unpicked rows (and the Add row) are drawn disabled, take no
    //! highlight and pick nothing, a free text is refused (the field in the
    //! refused colour), and each refused pick fires onPickRefused; a pick
    //! taken away (its chip's x, Backspace) lifts it. setSelectedIndices()
    //! keeps the first this many; a limit lowered below the picks keeps them.
    void setMaxSelected(size_t count);
    size_t getMaxSelected() const { return m_maxSelected; }
    //! Multi-select with a limit and that many picks.
    bool atSelectionLimit() const;
    //! Fired for a pick the limit refused (the info's integer the option,
    //! NoOption for a free text).
    gweni::event::Caller onPickRefused;

    //! Each user's pick (onSelection, or in multi-select a change of the
    //! picks, onSelectionChange) is a discrete edit (docs/architecture.md ->
    //! "The edit lifecycle"), after its event. Its value as text is the
    //! selected option's label (a free-text value's text), in multi-select
    //! the picked options' labels joined by ", "; set back (options of those
    //! labels) through setSelectedIndex() or setSelectedIndices(), firing
    //! nothing.
    //!
    //! Mixed (asValueEditor()->setMixed()) the box shows
    //! ValueEditor::MixedText and no chips (hidden, taking no room), its value
    //! kept beneath (the setters meanwhile change it, unshown); a user's pick
    //! clears it before its event, one discrete edit even of the option beneath.
    ValueEditor *asValueEditor() override { return &m_edits; }
    bool AccelOnlyFocus() override { return true; }

    //! Units between two chips on a row, and between two rows.
    static constexpr int ChipGap=4;
    static constexpr int RowGap=2;
    //! The least room the field takes beside the last chip; less, and it
    //! goes to a row of its own.
    static constexpr int MinFieldWidth=40;
    //! Where the chips and the field go at the box's \p width: each chip's
    //! rect, then the field's (empty with no field), in the box's units; and
    //! the box's height for them.
    void flowRects(int width, std::vector<Rect> &chips, Rect &field, int &height);

    void openList();
    void closeList();
    bool isListOpen() const;
    //! Neither disabled nor read-only: a list, a pick or typing is taken.
    bool takesEdits();
    //! The list, made with the box (null once deleted from outside).
    internal::SearchComboBoxList *getList() const { return m_list; }
    internal::SearchComboBoxOptions *getOptionsList() const { return m_rows; }

    //! The options the open list shows, in order (indices into the options):
    //! those the query matches, every option for an empty one. The list may
    //! show one row after them that is no option: the Add row
    //! (isAddRowShown()), or with no match and no free text "No matches".
    //! With categories these are the matches in the matcher's order, not
    //! the rows' (getShownRowKeys()).
    const std::vector<size_t> &getShownOptions() const { return m_filter.matches(); }
    //! What the open list's rows show, before the row after them: an
    //! option's index or a header's key (FilteredList::isHeaderKey(),
    //! headerCategory()); the shown options with no categories.
    const std::vector<size_t> &getShownRowKeys() const { return m_filter.shownKeys(); }
    //! The categories, in the order they were first given (a header's
    //! category indexes it).
    const std::vector<String> &getCategories() const { return m_categories; }
    //! Whether any option has an icon: the rows and a single-select box then
    //! keep an icon column.
    bool hasIcons() const { return m_iconCount > 0; }
    //! The box's icon panel (the selection's icon), or null before any
    //! option had an icon.
    ImagePanel *getIconPanel() const { return m_icon; }
    bool isAddRowShown() const { return m_addRow; }
    //! Whether the Add row is the highlighted one.
    bool isAddRowHighlighted() const { return m_addRow && (m_filter.highlightPosition() == m_filter.shownKeys().size()); }
    //! The highlighted row's position, or VirtualList::NoItem.
    size_t getHighlightedRow() const { return m_filter.highlightPosition(); }
    //! The open list's rows: the shown options, their headers and the row
    //! after them.
    size_t shownRowCount() const;
    //! The option the keys move through the open list, or NoOption.
    int getHighlightedIndex() const { return m_filter.highlightedOption(); }
    //! Highlights option \p index (shown in the list), scrolling it into
    //! view; NoOption takes the highlight away.
    void setHighlightedIndex(int index);
    //! How many times the list's binder has filled a row, since the box was
    //! made: what a keystroke binds again, for tests and tools.
    size_t getRowBindCount() const { return m_filter.bindCount(); }

    void onPress(event::Info info) override;
    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    bool onKeyReturn(bool down) override;
    bool onKeyEscape(bool down) override;
    //! A plain multi-select box: the last pick away.
    bool onKeyBackspace(bool down) override;
    //! A filterable box gives the focus to its field.
    void onKeyboardFocus() override;
    //! Filterable, a press on the box (its chevron's column) leaves the
    //! focus where it is: its release focuses the field (onPress).
    bool pressKeepsKeyboardFocus() override { return m_filterable; }
    //! The field and the chips are disabled with the box, and disabling
    //! closes the list. A disabled box opens no list and picks nothing (Up,
    //! Down, Return, Backspace and its rows do nothing), and its field losing
    //! the focus gives back the value's text rather than taking a free-text
    //! value.
    void setDisabled(bool disabled) override;
    using ParentClass::setFont;
    //! The field takes the box's font too.
    void setFont(const gweni::Font &font) override;
    //! The field over the text area (multi-select: the chips and the field
    //! where flowRects() puts them), along each axis before the children.
    void arrange(skin::Base *skin, Dim dim) override;

    //! In X, the widest option's label in this box's font as well as the
    //! shown text and a free-text value, with the text padding and the
    //! chevron column, as a ComboBox's: the labels are measured again only when they or the font
    //! (the renderer's text layout) changed. Multi-select, in Y the height
    //! flowRects() gives at the box's width, final by then.
    void calculateSize(skin::Base *skin, Dim dim) override;
    void updateColors() override;
    void renderFocus(skin::Base *skin) override {}

    bool isMenuComponent() override
    {
        return true;
    }

protected:

    friend class internal::SearchComboBoxList;
    friend class internal::SearchComboBoxRow;
    friend class internal::SearchComboBoxField;

    //! The list is being deleted: it is no longer held.
    void listDeleted();
    void readOnlyChanged();
    //! The list was shown or hidden, by the box or from outside (a press
    //! outside it, the canvas's Escape over a Popup, Canvas::closingOnEscape()):
    //! the box's open look follows it.
    void listVisibilityChanged(event::Info info);
    void makeList();
    //! Makes \p index the selection and shows its label (NoOption: none,
    //! empty), firing onSelection with \p doEvents when it changed; whether
    //! it changed.
    bool select(int index, bool doEvents);
    //! While one is alive the box is at work (an edit, a pick, a value
    //! taken, one of its events): the field losing the focus meanwhile only
    //! closes the list, and what the lost focus takes or gives back waits
    //! until the outermost one ends (settleLostFocus()).
    struct Busy
    {
        explicit Busy(SearchComboBox &box);
        ~Busy() noexcept(false);

        Busy(const Busy &)=delete;
        Busy &operator=(const Busy &)=delete;

        SearchComboBox &m_box;
        int m_exceptions;
    };

    //! The selection as an edit compares it: the selected option, held or
    //! free-text value, and each pick's option, free text and label and name
    //! (not valueText(), which leaves custom picks out and is the same for
    //! two options of one label).
    struct SelectionState
    {
        int selected=NoOption;
        bool held=false;
        Option heldOption;
        bool hasCustom=false;
        String custom;
        struct PickState
        {
            int option=NoOption;
            bool custom=false;
            Option value;
        };
        std::vector<PickState> picks;

        bool operator==(const SelectionState &other) const;
        bool operator!=(const SelectionState &other) const { return !(*this == other); }
    };
    SelectionState selectionState() const;

    //! While one is alive a user's pick or step is under way: the outermost
    //! one keeps the selection from before it (m_editBase), which
    //! callEvent() compares with the selection after the handlers, so a pick
    //! a handler turned back reports no edit. One made with \p enabled false
    //! (a setter's call, which fires nothing) takes no snapshot.
    struct EditBase
    {
        explicit EditBase(SearchComboBox &box, bool enabled=true);
        ~EditBase();

        EditBase(const EditBase &)=delete;
        EditBase &operator=(const EditBase &)=delete;

        SearchComboBox &m_box;
        bool m_outermost;
    };

    //! \p caller called with \p info as one of the box's events, the box
    //! Busy meanwhile.
    void callEvent(gweni::event::Caller &caller, gweni::event::Info info);
    //! The outermost Busy ended: if the field lost the focus meanwhile (a
    //! handler opened a dialog or focused another control) and has not got
    //! it back, what a lost focus does, once, now that the box's work is
    //! done.
    void settleLostFocus();
    //! What the field losing the focus does: the list closed, a free-text
    //! box taking its text (resolveText()), any other showing the value.
    void loseFocus();
    //! The query over: the field emptied (no edit, no refusal) and, open,
    //! the list showing every option again.
    void clearQuery();
    //! The focus to the input (focusInput()) unless an event moved it from
    //! \p focused, the keyboard focus before the box's work began.
    void focusInputUnlessMoved(const Base *focused);
    //! The selection's label on the box, or in the field when filterable.
    void showSelection();
    //! Whether the field holds text the user typed: an edit of it made it,
    //! and showing the value, the value's own text resolved or emptying the
    //! field after a multi-select pick ends it. An app refilling the options then leaves it as it is.
    bool fieldHoldsEdit() const;
    //! The new options' index of an option equal to \p option (its label
    //! and name), or NoOption.
    static int findOption(const std::vector<Option> &options, const Option &option);
    //! The field's text was edited: the new query, the list opened or
    //! filtered.
    void fieldTextChanged();
    //! Whether the click opened the list (closed and enabled).
    bool fieldClicked();
    void fieldLostFocus();
    //! The keyboard focus to the field when filterable, else to the box.
    void focusInput();
    //! Shows the list for the current query; the highlight the selection
    //! (opened by a press) or the first shown option (by an edit).
    void showList(bool edited);
    //! The query changed while open: the shown options again, the first
    //! highlighted and scrolled to.
    void filter();
    //! The shown options (m_matches) for the query, and whether the "No
    //! matches" row shows in their place.
    void matchOptions();
    //! Where the highlight starts for a query: the first row that takes it.
    size_t firstHighlight() const;
    //! Picks what the row at \p position shows.
    void pickPosition(size_t position);
    //! The value's text: the free-text value, or the selection's label.
    String shownValueText() const;
    //! The text showSelection() gives the field: the dash while mixed, none
    //! multi-select, else shownValueText(). The field holding it is no edit.
    String fieldValueText() const;
    //! The selected option, held or not, or null.
    const Option *selectedOption() const;
    //! The field's refused colour on or off.
    void setRefused(bool refused);
    //! The option whose label is \p text, case aside, or NoOption.
    int optionWithLabel(const String &text) const;
    //! A free-text box takes the field's text as the value (see the class).
    void resolveText();
    //! onCustomValue for \p text; whether it was taken. Multi-select, a
    //! text not picked yet becomes a pick (\p added true; true too for one
    //! picked beneath a mixed box), and the caller fires onSelectionChange
    //! once its own work is done.
    bool commitCustom(const String &text, bool &added);
    //! Picks option \p index from the list: selects it and closes the list.
    void pick(int index, bool doEvents);
    //! Multi-select: option \p index picked if it was not, taken away if it
    //! was, firing nothing (the caller fires onSelectionChange once its own
    //! work is done); the list stays open.
    void togglePick(int index);
    //! A pick added: option \p index, or free text \p text with NoOption.
    void addPick(int index, const String &text);
    //! Pick \p at taken away, its chip hidden and deleted after the frame.
    void removePick(size_t at, bool doEvents);
    //! A chip's x was clicked.
    void chipRemoved(event::Info info);
    //! The picks dropped, firing nothing; free-text ones kept with \p keepCustom.
    void clearPicks(bool keepCustom);
    //! After a multi-select pick: the field emptied for the next query, the
    //! list showing every option again, the highlight on \p position's option.
    //! The focus back to the input unless an event moved it from \p focused.
    void afterMultiPick(int option, const Base *focused);
    //! Whether the limit refuses the row showing \p key now: at it, an
    //! unpicked option's row and the Add row.
    bool limitRefuses(size_t key) const;
    //! The limit reached or left: the shown rows bound again.
    void limitChanged();
    //! A click on a row the limit disabled: its refusal reported.
    void rowRefused(internal::SearchComboBoxRow *row);
    void firePickRefused(int index);
    //! The row showing option \p index checked or not.
    void refreshCheck(int index);
    //! onSelectionChange for option \p index (NoOption: a free-text pick).
    void fireSelectionChange(int index);
    void rowPressed(event::Info info);
    void bindRow(Base *row, size_t item);
    //! A row was moved over: its option becomes the highlight, not scrolled
    //! to (it is on screen).
    void rowHovered(internal::SearchComboBoxRow *row);
    //! The index of \p category among m_categories, added if new
    //! (FilteredList::NoCategory for an empty one or past MaxCategories).
    size_t categoryIndex(const String &category);
    //! The option before (\p direction -1) or after (1) option \p index
    //! in the unfiltered list's order (NoOption: the first or last), or
    //! NoOption past the end: what Up and Down select on a closed box.
    int adjacentOption(int index, int direction) const;
    //! The icon column on the box, and the selection's icon in it: a
    //! single-select box with icons keeps the column (its text inset after
    //! it), a multi-select one leaves icons to its chips.
    void updateIcon();
    //! The options changed: the lower-cased labels, and while the list is
    //! open the shown options again with every row bound again.
    void optionsChanged();
    //! The row height of the list in this box's list font.
    int rowHeight();
    int optionsTextWidth();

    std::vector<Option> m_options;
    //! The options' categories, each once, in the order first given.
    std::vector<String> m_categories;
    //! How many options have an icon, and the box's icon panel (made with
    //! the first one).
    size_t m_iconCount=0;
    ImagePanel *m_icon=nullptr;
    //! The shared list part: each option's label lower-cased, the query, the
    //! shown options (matched by substring), the Add or "No matches" row
    //! after them, the highlight and the rows' binding.
    FilteredList m_filter;
    //! The position in m_matches of the option whose label is the query, or
    //! VirtualList::NoItem.
    size_t m_exactPos=VirtualList::NoItem;
    //! The query matched nothing: the list shows the "No matches" row.
    bool m_noMatch=false;
    //! The list shows the Add row after the matches.
    bool m_addRow=false;
    bool m_allowCustom=false;
    //! The value is the free-text m_custom (m_selected NoOption).
    bool m_hasCustom=false;
    String m_custom;
    bool m_refused=false;
    //! fieldHoldsEdit()
    bool m_fieldEdited=false;
    //! Set by refuseCustomValue() during onCustomValue.
    bool m_refusing=false;
    //! How many Busy are alive.
    int m_busy=0;
    //! The selection before the user's pick an EditBase is alive for.
    SelectionState m_editBase;
    bool m_hasEditBase=false;
    //! The field lost the focus while the box was Busy.
    bool m_lostFocusPending=false;
    int m_selected=NoOption;
    //! The selection is m_heldOption, which no option equals now
    //! (m_selected NoOption).
    bool m_held=false;
    Option m_heldOption;
    bool m_filterable=false;
    internal::SearchComboBoxField *m_field=nullptr;

    //! Multi-select: the picks in order, each its option (NoOption for free
    //! text, or held), whether it is free text, its option's label and name
    //! (free text: the text as its label) and its chip; m_picked whether each
    //! option is.
    struct Pick
    {
        int option=NoOption;
        bool custom=false;
        Option value;
        Chip *chip=nullptr;
    };
    bool m_multi=false;
    //! The height flag setMultiSelect(true) replaced, given back by false.
    SizeFlag m_singleHeightFlag=SizeFlag::Fixed;
    std::vector<Pick> m_picks;
    //! setMaxSelected(); whether the rows were last bound at the limit.
    size_t m_maxSelected=0;
    bool m_limitShown=false;
    std::vector<char> m_picked;

    internal::SearchComboBoxList *m_list=nullptr;
    internal::SearchComboBoxOptions *m_rows=nullptr;

    //! What optionsTextWidth() measured: each option's width, valid while
    //! m_widthsValid and the font, renderer and text layout are these.
    std::vector<int> m_optionWidths;
    //! The largest of m_optionWidths.
    int m_widestWidth=0;
    bool m_widthsValid=false;
    gweni::Font m_widthsFont;
    const renderer::Base *m_widthsRenderer=nullptr;
    unsigned m_widthsSerial=0;

    ValueEditor m_edits{this};
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_searchcombobox_h_
