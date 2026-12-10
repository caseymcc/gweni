/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  See license in gweni.h
 */


#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/imagePanel.h>
#include <gweni/skin.h>

#include <algorithm>
#include <exception>
#include <utility>

namespace gweni
{
namespace controls
{

namespace internal
{

///////////////////////////////////////////////////////////////////////////
//SearchComboBoxList

// No scrolling of its own: the options list in it scrolls, and the menu is as
// high as that list.
GWENI_CONTROL_CONSTRUCTOR(SearchComboBoxList)
{
    setScroll(false, false);
    setDisableIconMargin(true);
    setTabable(false);
}

SearchComboBoxList::~SearchComboBoxList()
{
    if(m_box)
        m_box->listDeleted();
}

// Menu's height (its content's, up to the canvas's) cut to the shown rows:
// the options list in it is MaxShownRows high, and its rows past the item
// count are hidden.
void SearchComboBoxList::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if((dim != Dim::Y) || !m_options)
        return;

    const Padding &inner=m_innerPanel->getPadding();
    const size_t rows=std::min(m_options->getItemCount(), SearchComboBox::MaxShownRows);
    const int height=static_cast<int>(rows)*m_options->getRowHeight()+inner.top+inner.bottom
        +m_padding.top+m_padding.bottom;

    m_preferredSize.height=std::min(m_preferredSize.height, height);
}

int SearchComboBoxList::boxWidth()
{
    if(!m_box || (getAnchor() != m_box) || hidden() || !getCanvas() || (getParent() != getCanvas()))
        return -1;

    return m_box->getCanvasBounds().w;
}

// The width it is given is the box's, which Menu::arrange takes through
// policyResize as the preferred one: a width the content asks for would make
// it as wide as its widest row, which the box's own width already fits.
void SearchComboBoxList::arrange(skin::Base *skin, Dim dim)
{
    const int width=boxWidth();

    if(width >= 0)
    {
        m_preferredSize.width=width;

        // Menu::arrange sets only the height in Y; the box's width may have
        // become final since the X arrange
        if((dim == Dim::Y) && (getWidth() != width))
            setArrangedBounds(getX(), getY(), width, getHeight());
    }

    ParentClass::arrange(skin, dim);
}

///////////////////////////////////////////////////////////////////////////
//SearchComboBoxOptions

// The rows meet the menu's padding: no inset of its own.
GWENI_CONTROL_CONSTRUCTOR(SearchComboBoxOptions)
{
    m_innerPanel->setMargin(Margin(0, 0, 0, 0));
    setDock(DockPosition::Top);
}

// A fixed viewport, so the pool (VirtualList: the viewport's rows plus one)
// does not follow the matches.
void SearchComboBoxOptions::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(dim == Dim::Y)
        m_preferredSize.height=static_cast<int>(SearchComboBox::MaxShownRows)*getRowHeight();
}

///////////////////////////////////////////////////////////////////////////
//SearchComboBoxRow

// A MenuItem's text inset (the menu's padding and the item's), and no focus:
// a press on it leaves the keyboard focus with the box.
GWENI_CONTROL_CONSTRUCTOR(SearchComboBoxRow)
{
    setTextPadding(Padding(2, SearchComboBox::RowPaddingY, SearchComboBox::RowPaddingRight,
        SearchComboBox::RowPaddingY));
    setKeyboardInputEnabled(false);
    setTabable(false);
}

void SearchComboBoxRow::setHighlighted(bool highlighted)
{
    if(m_highlighted == highlighted)
        return;

    m_highlighted=highlighted;
    redraw();
}

void SearchComboBoxRow::setChecked(bool checked)
{
    if(m_checked == checked)
        return;

    m_checked=checked;
    redraw();
}

void SearchComboBoxRow::setHeader(bool header)
{
    if(m_header == header)
        return;

    m_header=header;
    redraw();
}

// The column's room in the row's left text padding, set when the column comes
// or goes (the box's options gain or lose their icons), so a bind that keeps
// it lays nothing out.
void SearchComboBoxRow::setIcon(const String &icon, bool column)
{
    if(column != m_iconColumn)
    {
        m_iconColumn=column;

        Padding padding=getTextPadding();
        const int room=SearchComboBox::IconSize+SearchComboBox::IconGap;

        padding.left+=column?room:-room;
        setTextPadding(padding);

        if(column && !m_icon)
        {
            m_icon=newChild<ImagePanel>();
            m_icon->setPlacement(Placement::Owner);
            m_icon->setScaleMode(ImageScaleMode::Fit);
            m_icon->setMouseInputEnabled(false);
        }
    }

    if(!m_icon)
        return;

    if(column && !icon.empty())
        m_icon->setImage(icon);
    else
        m_icon->clearImage();
}

// Where the column starts: the inset a row's text has without it.
void SearchComboBoxRow::arrange(skin::Base *skin, Dim dim)
{
    if(m_icon)
    {
        const Rect &bounds=m_icon->getBounds();
        const int size=SearchComboBox::IconSize;
        const int left=getTextPadding().left-size-SearchComboBox::IconGap;

        if(dim == Dim::X)
            placeChild(m_icon, Rect(std::max(0, left), bounds.y, size, size));
        else
            placeChild(m_icon, Rect(bounds.x, (getHeight()-size)/2, size, size));
    }
    ParentClass::arrange(skin, dim);
}

void SearchComboBoxRow::onMouseClickLeft(int x, int y, bool down)
{
    if(!down && isDisabled() && !m_header && m_box && containsCanvasPoint(x, y))
        m_box->rowRefused(this);
    ParentClass::onMouseClickLeft(x, y, down);
}

void SearchComboBoxRow::onMouseMoved(int x, int y, int deltaX, int deltaY)
{
    ParentClass::onMouseMoved(x, y, deltaX, deltaY);

    if(m_box)
        m_box->rowHovered(this);
}

void SearchComboBoxRow::updateColors()
{
    const auto &colors=getSkin()->Colors.Button;

    if(m_header)
        setTextColorFromState(getSkin()->Colors.SearchComboHeaderText);
    else if(isDisabled())
        setTextColorFromState(colors.Disabled, true);
    else if(m_highlighted)
        setTextColorFromState(colors.Hover);
    else
        setTextColorFromState(colors.Normal);
}

///////////////////////////////////////////////////////////////////////////
//SearchComboBoxField

// Its box sets its placement, paddings, alignment and font (setFilterable).
GWENI_CONTROL_CONSTRUCTOR(SearchComboBoxField)
{
}

// The keys the box acts on while the field has the focus. Up and Down are
// not a single-line TextBox's own; Return is (its release moves the focus
// on), and Escape is the box's.
bool SearchComboBoxField::onKeyUp(bool down)
{
    return m_box?m_box->onKeyUp(down):ParentClass::onKeyUp(down);
}

bool SearchComboBoxField::onKeyDown(bool down)
{
    return m_box?m_box->onKeyDown(down):ParentClass::onKeyDown(down);
}

bool SearchComboBoxField::onKeyReturn(bool down)
{
    if(down)
    {
        m_returnTaken=m_box && m_box->onKeyReturn(true);
        return m_returnTaken || ParentClass::onKeyReturn(true);
    }

    if(m_returnTaken)
    {
        m_returnTaken=false;
        return true;
    }

    return ParentClass::onKeyReturn(false);
}

bool SearchComboBoxField::onKeyEscape(bool down)
{
    if(m_box && m_box->onKeyEscape(down))
        return true;

    return ParentClass::onKeyEscape(down);
}

bool SearchComboBoxField::onKeyBackspace(bool down)
{
    if(m_box && m_box->isMultiSelect() && m_box->takesEdits() && getText().empty())
    {
        if(down && !m_box->m_picks.empty())
            m_box->removePick(m_box->m_picks.size()-1, true);
        return true;
    }

    return ParentClass::onKeyBackspace(down);
}

void SearchComboBoxField::onMouseClickLeft(int x, int y, bool down)
{
    // The opening press selects the text and holds the mouse as a TextBox
    // press does, so an item drag around the box starts none; its release is
    // the TextBox's, which keeps the selection.
    if(down && m_box && m_box->fieldClicked())
    {
        holdPressKeepingSelection();
        return;
    }

    ParentClass::onMouseClickLeft(x, y, down);
}

void SearchComboBoxField::onLostKeyboardFocus()
{
    ParentClass::onLostKeyboardFocus();

    if(m_box)
        m_box->fieldLostFocus();
}

void SearchComboBoxField::insertText(const String &str)
{
    m_inserting=true;
    m_changedInInsert=false;
    ParentClass::insertText(str);
    m_inserting=false;

    if(m_changedInInsert && m_box)
        m_box->fieldTextChanged();
}

void SearchComboBoxField::onTextChanged()
{
    ParentClass::onTextChanged();

    if(m_inserting)
        m_changedInInsert=true;
    else if(m_box)
        m_box->fieldTextChanged();
}

void SearchComboBoxField::showText(const String &text)
{
    if(text == getText())
        return;

    setText(text, false);
    moveCaretToend();
}

}//namespace internal

///////////////////////////////////////////////////////////////////////////
//SearchComboBox

// A ComboBox's size, paddings and text placement, with no arrow child: the
// renderer paints the chevron in the right padding.
GWENI_CONTROL_CONSTRUCTOR(SearchComboBox)
{
    setSize(100, 20);
    setTextAlignment(Alignment::Left|Alignment::CenterV);
    setTextPadding(Padding(ChevronInset, 0, 3, 0));
    setText("");
    setMargin(Margin(3, 0, 0, 0));
    setPadding(Padding(0, VerticalPadding, ChevronSize+ChevronInset, VerticalPadding));
    setTabable(true);
    setKeyboardInputEnabled(true);

    m_edits.setFormatter([this]() {
        if(!m_multi)
        {
            if(m_hasCustom)
                return m_custom;
            const Option *option=selectedOption();
            return option?option->label:String();
        }

        String text;

        for(int index : getSelectedIndices())
        {
            if(!text.empty())
                text+=", ";
            text+=m_options[static_cast<size_t>(index)].label;
        }
        return text;
    });
    m_edits.setParser([this](const String &text) {
        auto indexOf=[this](const String &label) {
            for(size_t i=0; i < m_options.size(); ++i)
            {
                if(m_options[i].label == label)
                    return static_cast<int>(i);
            }
            return static_cast<int>(NoOption);
        };

        if(!m_multi)
        {
            const int index=indexOf(text);

            if(index == NoOption)
                return false;
            // a paste is the user's change: onSelection, as for a pick
            select(index, m_edits.isPasting());
            return true;
        }

        std::vector<int> indices;
        size_t start=0;

        while(start < text.size())
        {
            size_t comma=text.find(", ", start);

            if(comma == String::npos)
                comma=text.size();

            const int index=indexOf(text.substr(start, comma-start));

            if(index == NoOption)
                return false;
            indices.push_back(index);
            start=comma+2;
        }
        const String before=m_edits.valueText();

        setSelectedIndices(indices);
        // a paste is the user's change: one onSelectionChange for the set
        if(m_edits.isPasting() && (m_edits.valueText() != before))
            fireSelectionChange(NoOption);
        return true;
    });
    m_edits.addClipboardAccelerators();
    // mixed, the box shows ValueEditor::MixedText and no chips, its value
    // kept beneath
    m_edits.setStateHandler([this](ValueEditor::State state) {
        if(state == ValueEditor::State::ReadOnly)
            return readOnlyChanged();
        // inherited, its text (and its field's) in the inherited colours
        if(state == ValueEditor::State::Inherited)
        {
            if(m_field)
                m_field->asValueEditor()->setInherited(m_edits.isInherited());
            return updateColors();
        }
        if(state != ValueEditor::State::Mixed)
            return;
        for(const Pick &pick : m_picks)
            pick.chip->setHidden(m_edits.isMixed());
        if(m_multi)
            invalidate();
        showSelection();
    });
}

SearchComboBox::~SearchComboBox()
{
    // the field and the chips go with the box (~Base), and must not reach it
    // meanwhile
    if(m_field)
        m_field->setComboBox(nullptr);

    for(Pick &pick : m_picks)
    {
        if(pick.chip)
            pick.chip->onRemove.removeHandler(this);
    }

    internal::SearchComboBoxList *list=m_list;

    if(!list)
        return;

    m_list=nullptr;
    m_rows=nullptr;
    m_filter.setRows(nullptr, nullptr);
    list->setComboBox(nullptr);

    Canvas *canvas=list->getCanvas();

    // a canvas tearing down deletes it with its other children
    if(canvas && canvas->releasingChildren())
        return;

    list->onVisibilityChanged.removeHandler(this);

    if(!list->hidden())
        list->hide();

    // delayed: this may run from the list's own row press (an onSelection
    // handler deleting the box, which it does with delayedDelete(): the box
    // goes on after its events, as every gweni control does)
    if(canvas)
        list->delayedDelete();
    else
        delete list;
}

// Made on the first open, on the canvas: a box never opened has no list.
void SearchComboBox::makeList()
{
    Canvas *canvas=getCanvas();

    if(!canvas)
        return;

    m_list=canvas->newChild<internal::SearchComboBoxList>();
    m_list->setComboBox(this);
    m_list->setHidden(true);

    m_rows=m_list->newChild<internal::SearchComboBoxOptions>();
    m_list->setOptions(m_rows);
    m_rows->setRowFactory([this](Base *parent) -> Base *
        {
            internal::SearchComboBoxRow *row=parent->newChild<internal::SearchComboBoxRow>();

            row->setComboBox(this);
            return row;
        });
    m_rows->setRowBinder([this](Base *row, size_t item) { bindRow(row, item); });
    m_filter.setRows(m_rows, [](Base *control, bool highlighted)
        {
            if(auto *row=gweni_cast<internal::SearchComboBoxRow>(control))
                row->setHighlighted(highlighted);
        });
    m_filter.setSkip([this](size_t key) { return limitRefuses(key); });
    m_rows->onItemPressed.add(this, &SearchComboBox::rowPressed);
    m_list->onVisibilityChanged.add(this, &SearchComboBox::listVisibilityChanged);
}

// Closed, by the box or from outside (a press outside it), without a pick or
// after one: the query is over. The field shows the value again; with free
// text a press outside keeps what was typed, which Return or the field
// losing the focus then takes or gives back (resolveText()). An Escape is
// the field's own (onKeyEscape(), offered it first inside a Popup too),
// but for the canvas's: with the field outside the shown Popup and the list
// open over it, the canvas closes the list and the field never sees the
// key, so that Escape (Canvas::closingOnEscape()) gives the value back too.
void SearchComboBox::listVisibilityChanged(event::Info)
{
    redraw();

    if(isListOpen())
        return;

    m_filter.clearQuery();

    const Canvas *canvas=getCanvas();

    if(!m_allowCustom || (canvas && canvas->closingOnEscape()))
        showSelection();
}

void SearchComboBox::listDeleted()
{
    m_list=nullptr;
    m_rows=nullptr;
    m_filter.setRows(nullptr, nullptr);
}

namespace
{
bool sameOption(const SearchComboBox::Option &a, const SearchComboBox::Option &b)
{
    return (a.label == b.label) && (a.name == b.name);
}

// What a shown row is when it is no option.
constexpr size_t AddRowKey=static_cast<size_t>(-2);
constexpr size_t NoMatchKey=static_cast<size_t>(-3);
}

size_t SearchComboBox::categoryIndex(const String &category)
{
    if(category.empty())
        return FilteredList::NoCategory;

    for(size_t i=0; i < m_categories.size(); ++i)
    {
        if(m_categories[i] == category)
            return i;
    }

    if(m_categories.size() >= FilteredList::MaxCategories)
        return FilteredList::NoCategory;

    m_categories.push_back(category);
    return m_categories.size()-1;
}

void SearchComboBox::addOption(const String &label, const String &name, const String &category,
    const String &icon)
{
    m_options.push_back({label, name, category, icon});
    m_filter.addText(label, categoryIndex(category));

    if(!icon.empty() && (m_iconCount++ == 0))
        updateIcon();
    m_picked.push_back(0);
    // a new label in this box's width
    invalidate();

    const int index=static_cast<int>(m_options.size())-1;
    const Option &added=m_options.back();

    // a held value equal to it is its again (setOptions()); held, it had no
    // equal option before this one
    if(m_held && sameOption(added, m_heldOption))
    {
        m_selected=index;
        m_held=false;
    }

    for(Pick &pick : m_picks)
    {
        if(!pick.custom && (pick.option == NoOption) && !m_picked[index] && sameOption(added, pick.value))
        {
            pick.option=index;
            m_picked[index]=1;
        }
    }

    // the first option is the default, unless something is the value or the
    // box picks several; while the user types it stays in the field and
    // nothing is selected, the pick that ends the edit selecting
    // (setOptions())
    if((m_selected == NoOption) && !m_held && !m_hasCustom && !m_multi && !fieldHoldsEdit())
        select(index, false);

    if(isListOpen())
        optionsChanged();
}

bool SearchComboBox::fieldHoldsEdit() const
{
    return m_filterable && m_fieldEdited;
}

int SearchComboBox::findOption(const std::vector<Option> &options, const Option &option)
{
    for(size_t i=0; i < options.size(); ++i)
    {
        if(sameOption(options[i], option))
            return static_cast<int>(i);
    }
    return NoOption;
}

// The selection and the picks stay on equal options, or are held while there
// is none (the options an app's search results, the user's value is still
// theirs); a free-text value stays the value; with nothing selected the first
// option is, or none while the user types. The field keeps what the user is
// typing, which the open list matches against the new options: an app
// refilling them from onTextChangedCaller (an async search) runs after the
// box filtered for that edit, which then filters again here.
void SearchComboBox::setOptions(std::vector<Option> options)
{
    const bool edited=fieldHoldsEdit();

    // the selected option as data, held or not
    if(m_selected != NoOption)
    {
        m_heldOption=m_options[m_selected];
        m_held=true;
    }

    m_options=std::move(options);
    m_filter.clearTexts();
    m_categories.clear();

    const bool hadIcons=(m_iconCount > 0);

    m_iconCount=0;

    for(const Option &option : m_options)
    {
        m_filter.addText(option.label, categoryIndex(option.category));
        m_iconCount+=option.icon.empty()?0:1;
    }

    if(hadIcons != (m_iconCount > 0))
        updateIcon();

    m_picked.assign(m_options.size(), 0);

    // a pick of an option is on an equal one (once), else held, its chip
    // staying
    for(Pick &pick : m_picks)
    {
        if(pick.custom)
            continue;

        const int now=findOption(m_options, pick.value);

        pick.option=((now == NoOption) || m_picked[now])?NoOption:now;

        if(pick.option != NoOption)
            m_picked[now]=1;
    }

    m_widthsValid=false;
    m_filter.setHighlightState(VirtualList::NoItem);

    m_selected=NoOption;

    if(m_held)
    {
        m_selected=findOption(m_options, m_heldOption);
        m_held=(m_selected == NoOption);
    }
    // nothing selected: the first option, but not while the user types, so
    // the value is never one they did not pick and the pick that ends the
    // edit fires onSelection
    else if(!m_hasCustom && !m_multi && !edited && !m_options.empty())
        m_selected=0;

    // shown again even when the index stays: the option at it can be another
    if(!edited)
        showSelection();
    invalidate();

    if(isListOpen())
        optionsChanged();
    else
    {
        // nothing shown: no index into the old options is left
        m_filter.clearMatches();
        m_exactPos=VirtualList::NoItem;
        m_addRow=false;
        m_noMatch=false;
    }
}

void SearchComboBox::clearOptions()
{
    setOptions({});
}

void SearchComboBox::setSelectedIndex(int index)
{
    if(m_multi)
        return setSelectedIndices({index});

    select(index, false);
}

const SearchComboBox::Option *SearchComboBox::selectedOption() const
{
    if(m_held)
        return &m_heldOption;
    return (m_selected == NoOption)?nullptr:&m_options[m_selected];
}

String SearchComboBox::getValue()
{
    if(m_hasCustom)
        return m_custom;

    const Option *option=selectedOption();

    if(!option)
        return String();
    return option->name.empty()?option->label:option->name;
}

bool SearchComboBox::select(int index, bool doEvents)
{
    EditBase base(*this, doEvents);

    if((index < 0) || (static_cast<size_t>(index) >= m_options.size()))
        index=NoOption;

    if((index == m_selected) && !m_hasCustom && !m_held)
        return false;

    m_selected=index;
    m_held=false;
    m_hasCustom=false;
    m_custom.clear();
    setRefused(false);
    showSelection();

    if(doEvents)
        callEvent(onSelection, event::Info(this));
    return true;
}

SearchComboBox::Busy::Busy(SearchComboBox &box):
    m_box(box),
    m_exceptions(std::uncaught_exceptions())
{
    ++m_box.m_busy;
}

// The settle runs the box's handlers, so a throw from one goes on to the
// caller (noexcept(false)); it runs only when nothing is unwinding. A
// handler that threw: the lost focus it left noted is dropped, not taken by
// a later, unrelated end of the box's work.
SearchComboBox::Busy::~Busy() noexcept(false)
{
    if(--m_box.m_busy != 0)
        return;

    if(std::uncaught_exceptions() == m_exceptions)
        m_box.settleLostFocus();
    else
        m_box.m_lostFocusPending=false;
}

bool SearchComboBox::SelectionState::operator==(const SelectionState &other) const
{
    if((selected != other.selected) || (held != other.held) || (hasCustom != other.hasCustom)
        || (picks.size() != other.picks.size()))
        return false;
    if(held && !sameOption(heldOption, other.heldOption))
        return false;
    if(hasCustom && (custom != other.custom))
        return false;
    for(size_t i=0; i < picks.size(); ++i)
    {
        const PickState &a=picks[i];
        const PickState &b=other.picks[i];

        if((a.option != b.option) || (a.custom != b.custom) || !sameOption(a.value, b.value))
            return false;
    }
    return true;
}

SearchComboBox::SelectionState SearchComboBox::selectionState() const
{
    SelectionState state;

    state.selected=m_selected;
    state.held=m_held;
    if(m_held)
        state.heldOption=m_heldOption;
    state.hasCustom=m_hasCustom;
    if(m_hasCustom)
        state.custom=m_custom;
    state.picks.reserve(m_picks.size());
    for(const Pick &pick : m_picks)
        state.picks.push_back({pick.option, pick.custom, pick.value});
    return state;
}

SearchComboBox::EditBase::EditBase(SearchComboBox &box, bool enabled):
    m_box(box),
    m_outermost(enabled && !box.m_hasEditBase)
{
    if(!m_outermost)
        return;
    m_box.m_editBase=m_box.selectionState();
    m_box.m_hasEditBase=true;
}

SearchComboBox::EditBase::~EditBase()
{
    if(!m_outermost)
        return;
    m_box.m_hasEditBase=false;
    m_box.m_editBase=SelectionState();
}

// A handler opening a dialog or moving the focus takes the focus from the
// field: that lost focus closes the list at once, and what it takes or gives
// back waits until the box's work around the event (a pick, a free-text
// value, a refusal) is done.
void SearchComboBox::callEvent(event::Caller &caller, event::Info info)
{
    Busy busy(*this);
    // a user's pick gives a mixed box its value, before its handlers run
    const bool unmixed=m_edits.isMixed() && (&caller == &onSelection || &caller == &onSelectionChange)
        && !m_edits.isPasting();

    if(unmixed)
        m_edits.setMixed(false);
    caller.call(this, info);
    // the user's picks are the only calls of these (a paste's phases are
    // pasteValue()'s, after the parser)
    // (and one a handler turned back, to the value from before the pick, is
    // no edit)
    if((&caller == &onSelection || &caller == &onSelectionChange) && !m_edits.isPasting()
        && (unmixed || !m_hasEditBase || (selectionState() != m_editBase)))
        m_edits.discrete();
}

// Each pass a fresh lost focus: a handler of an event loseFocus() fires may
// take the focus again (it is not the field's then, so nothing is left to
// take: the field shows the value, is empty, or is refused).
void SearchComboBox::settleLostFocus()
{
    while(m_lostFocusPending)
    {
        m_lostFocusPending=false;

        if(m_field && (KeyboardFocus != m_field))
            loseFocus();
    }
}

void SearchComboBox::focusInputUnlessMoved(const Base *focused)
{
    if(KeyboardFocus == focused)
        focusInput();
}

String SearchComboBox::shownValueText() const
{
    if(m_hasCustom)
        return m_custom;

    const Option *option=selectedOption();

    return option?option->label:String();
}

// Multi-select, the chips are the value: the box shows no text, and the
// field is empty for the next query. Mixed, the dash.
String SearchComboBox::fieldValueText() const
{
    if(m_edits.isMixed())
        return ValueEditor::MixedText;
    return m_multi?String():shownValueText();
}

void SearchComboBox::showSelection()
{
    const String text=fieldValueText();

    // the edit, if any, is over
    m_fieldEdited=false;
    setRefused(false);

    if(m_filterable)
    {
        setText("");
        m_field->showText(text);
    }
    else
        setText(text);

    updateIcon();
}

// The column's room in the text inset, so the field and the text start after
// it; the box's width counts it (calculateSize()).
void SearchComboBox::updateIcon()
{
    const bool column=(m_iconCount > 0) && !m_multi;

    if(column && !m_icon)
    {
        m_icon=newChild<ImagePanel>();
        m_icon->setPlacement(Placement::Owner);
        m_icon->setScaleMode(ImageScaleMode::Fit);
        m_icon->setMouseInputEnabled(false);
    }

    const int left=ChevronInset+(column?IconSize+IconGap:0);
    Padding padding=getTextPadding();

    if(padding.left != left)
    {
        padding.left=left;
        setTextPadding(padding);
    }

    if(!m_icon)
        return;

    const Option *option=column?selectedOption():nullptr;

    if(option && !option->icon.empty())
        m_icon->setImage(option->icon);
    else
        m_icon->clearImage();
}

void SearchComboBox::setRefused(bool refused)
{
    if(m_refused == refused)
        return;

    m_refused=refused;

    if(m_field)
        m_field->setDefaultSkinTextColor(refused?internal::SkinTextColor::SearchComboRefused:
            internal::SkinTextColor::LabelDefault);
}

// The value shown again even when the pick is the selected option: the
// field holds the query (or a refused text), which would otherwise stay and,
// with free text, be taken as a value when the field loses the focus.
//
// onSelection last, so a handler's focus move stays.
void SearchComboBox::pick(int index, bool doEvents)
{
    EditBase base(*this);

    // a pick from mixed is the user's change, of the option beneath too
    const bool mixed=m_edits.isMixed();
    const bool changed=select(index, false);

    // select() showed a changed one
    if(!changed)
        showSelection();
    closeList();
    focusInput();

    if((changed || mixed) && doEvents)
        callEvent(onSelection, event::Info(this));
}

void SearchComboBox::focusInput()
{
    if(m_filterable)
        m_field->focus();
    else
        focus();
}

bool SearchComboBox::isListOpen() const
{
    return m_list && !m_list->hidden();
}

int SearchComboBox::rowHeight()
{
    return measureLineHeight(getSkin()->getDefaultFont())+2*RowPaddingY;
}

void SearchComboBox::setFilterable(bool filterable)
{
    // free text needs the field
    if(!filterable && m_allowCustom)
        return;

    if(m_filterable == filterable)
        return;

    if(filterable && !m_field)
    {
        m_field=newChild<internal::SearchComboBoxField>();
        m_field->setComboBox(this);
        m_field->setPlacement(Placement::Owner);
        m_field->setPadding(Padding(0, 0, 0, 0));
        m_field->setTextPadding(Padding(0, 0, 0, 0));
        m_field->setTextAlignment(Alignment::Left|Alignment::CenterV);
        m_field->setFont(getFont());
        m_field->setDisabled(isDisabled());
        m_field->setEditable(!m_edits.isReadOnly());
        m_field->asValueEditor()->setInherited(m_edits.isInherited());
    }

    const bool hadFocus=isFocussed() || (m_field && m_field->isFocussed());

    m_filterable=filterable;
    closeList();
    m_field->setHidden(!filterable);
    // The field takes the Tab stop and the keyboard: a press on the box
    // keeps the field's focus (pressKeepsKeyboardFocus), and a focus() of
    // the box passes it on.
    setTabable(!filterable);
    setKeyboardInputEnabled(!filterable);
    showSelection();

    if(hadFocus)
        focusInput();
}

void SearchComboBox::setAllowCustomValue(bool allow)
{
    if(allow)
        setFilterable(true);

    m_allowCustom=allow;

    if(isListOpen())
        optionsChanged();
}

// The query matched over the cached labels: every option for an empty one.
// With free text, a query that is no option's label (case aside) adds the
// Add row after the matches; otherwise one that matches nothing shows the
// "No matches" row.
// (the filter's substring matcher: a match whose lower-cased label is as long
// as the query is the query, case aside).
void SearchComboBox::matchOptions()
{
    const String &query=m_filter.lowerQuery();

    m_filter.match();
    m_exactPos=VirtualList::NoItem;

    const std::vector<size_t> &matches=m_filter.matches();
    // positions are rows: with categories, the headers among them
    const std::vector<size_t> &keys=m_filter.shownKeys();

    if(!query.empty())
    {
        for(size_t i=0; i < keys.size(); ++i)
        {
            if(!FilteredList::isHeaderKey(keys[i]) && (m_filter.lowerText(keys[i]).size() == query.size()))
            {
                m_exactPos=i;
                break;
            }
        }
    }

    const bool exact=(m_exactPos != VirtualList::NoItem);

    m_addRow=m_allowCustom && !query.empty() && !exact;
    m_noMatch=!m_allowCustom && !query.empty() && matches.empty();

    // the Add row names the query, so it is bound again whenever it shows
    if(m_addRow)
        m_filter.setTrailingRow(AddRowKey, true, true);
    else if(m_noMatch)
        m_filter.setTrailingRow(NoMatchKey, false, false);
    else
        m_filter.clearTrailingRow();
}

size_t SearchComboBox::shownRowCount() const
{
    return m_filter.shownRowCount();
}

// The option whose label is the query (case aside), so in a single-select
// free-text box Return picks what Tab would; else the first match, else the Add row (Return then adds what
// was typed).
size_t SearchComboBox::firstHighlight() const
{
    if(m_exactPos != VirtualList::NoItem)
        return m_exactPos;

    return m_filter.firstHighlightable();
}

void SearchComboBox::optionsChanged()
{
    matchOptions();
    m_filter.setHighlightState(VirtualList::NoItem);
    m_filter.highlight(firstHighlight(), false);

    if(m_rows)
    {
        m_rows->setItemCount(shownRowCount());
        // the options may be others than the rows were bound with
        m_rows->refresh();
        // the row Return picks in view: a refill after a scroll (an async
        // search's results) would leave it above the viewport
        if(m_filter.highlightPosition() != VirtualList::NoItem)
            m_rows->scrollToItem(m_filter.highlightPosition());
    }
}

void SearchComboBox::showList(bool edited)
{
    // a disabled or read-only box picks nothing, so it shows no list either
    if(!takesEdits())
        return;

    if(!m_list)
        makeList();

    if(!m_list)
        return;

    if(!edited)
        m_filter.clearQuery();

    matchOptions();

    // from the selection when opened, from the first row when typed into
    size_t position=VirtualList::NoItem;

    if(edited)
        position=firstHighlight();
    else if(m_selected != NoOption)
        position=m_filter.hasCategories()?m_filter.positionOf(static_cast<size_t>(m_selected)):
            static_cast<size_t>(m_selected);

    m_filter.setHighlightState(position);
    m_rows->setRowHeight(rowHeight());
    m_rows->setItemCount(shownRowCount());
    m_rows->refresh();
    // a category's first option: its header in view too
    if((position != VirtualList::NoItem) && (position > 0) && FilteredList::isHeaderKey(m_filter.rowKey(position-1)))
        m_rows->scrollToItem(position-1);
    m_rows->scrollToItem((position == VirtualList::NoItem)?0:position);
    m_list->openNextTo(this, PopupPlacement::Below, 0);
}

bool SearchComboBox::takesEdits()
{
    return !isDisabled() && !m_edits.isReadOnly();
}

// Read-only, the box shows its value and takes the focus and Ctrl+C, but opens
// no list, picks nothing and takes no typing; its chips show no x.
void SearchComboBox::readOnlyChanged()
{
    const bool readOnly=m_edits.isReadOnly();

    if(readOnly)
        closeList();
    if(m_field)
        m_field->setEditable(!readOnly);
    for(const Pick &pick : m_picks)
        pick.chip->setRemovable(!readOnly);
}

void SearchComboBox::openList()
{
    showList(false);
}

void SearchComboBox::closeList()
{
    if(!isListOpen())
        return;

    m_list->close();
}

void SearchComboBox::filter()
{
    std::vector<size_t> previous;

    m_filter.rowKeys(previous);
    matchOptions();
    m_filter.setHighlightState(firstHighlight());
    m_filter.rebindChanged(previous);

    const size_t position=m_filter.highlightPosition();

    m_rows->scrollToItem((position == VirtualList::NoItem)?0:position);
}

void SearchComboBox::fieldTextChanged()
{
    m_filter.setQuery(m_field->getText());
    m_fieldEdited=true;
    // an edit is no longer the refused value
    setRefused(false);

    if(isListOpen())
        filter();
    else
        showList(true);

    event::Info info(this);

    info.string=m_filter.query();
    callEvent(onTextChangedCaller, info);
}

// A click on the field with the list closed opens it with the field's text
// selected, so what is typed replaces it. A disabled box opens nothing.
bool SearchComboBox::fieldClicked()
{
    if(isListOpen() || !takesEdits())
        return false;

    if(Canvas *canvas=getCanvas())
        canvas->closeMenus();

    showList(false);
    m_field->onSelectAll(m_field);
    return true;
}

// Free text: what was typed is taken (resolveText()), else the value comes
// back.
void SearchComboBox::fieldLostFocus()
{
    // to a handler of the box's own event, or during its work: once it is
    // done (settleLostFocus())
    if(m_busy > 0)
    {
        closeList();
        m_lostFocusPending=true;
        return;
    }

    loseFocus();
}

void SearchComboBox::loseFocus()
{
    closeList();

    if(m_allowCustom && !isDisabled())
        resolveText();
    else
        showSelection();
}

int SearchComboBox::optionWithLabel(const String &text) const
{
    const String lower=FilteredList::lowerAscii(text);

    for(size_t i=0; i < m_filter.textCount(); ++i)
    {
        if(m_filter.lowerText(i) == lower)
            return static_cast<int>(i);
    }
    return NoOption;
}

// The field's text as the value: unchanged, or refused already, nothing; an
// option's label (case aside), that option; empty, the value back; anything
// else, a free-text value.
void SearchComboBox::resolveText()
{
    EditBase base(*this);

    Busy busy(*this);
    const String text=m_field->getText();

    // refused, the text stays the user's edit
    if(m_refused)
        return;

    // the text showSelection() gave the field (a mixed box's dash): no edit
    if(text == fieldValueText())
    {
        m_fieldEdited=false;
        return;
    }

    // multi-select: an option's label picks it (if it is not), anything else
    // is a free-text pick
    if(m_multi)
    {
        if(text.empty())
        {
            m_fieldEdited=false;
            return;
        }

        const int option=optionWithLabel(text);

        if(option == NoOption)
        {
            bool added=false;

            if(commitCustom(text, added))
                clearQuery();
            if(added)
                fireSelectionChange(NoOption);
        }
        else
        {
            const bool add=!isPicked(option);
            // from mixed, the option picked beneath is the user's edit too,
            // as pick() takes it
            const bool mixed=m_edits.isMixed();

            // past the limit, refused as a row's pick is: the text stays
            if(add && limitRefuses(static_cast<size_t>(option)))
            {
                setRefused(true);
                firePickRefused(option);
                return;
            }

            if(add)
                togglePick(option);
            clearQuery();

            if(add || mixed)
                fireSelectionChange(option);
        }
        return;
    }

    const int option=optionWithLabel(text);

    // an option's label in another case shows as the option's, the selected
    // one's included (select() leaves an unchanged index alone)
    if(option != NoOption)
    {
        // from mixed, the option beneath is the user's edit too (pick())
        const bool mixed=m_edits.isMixed();
        const bool changed=select(option, false);

        if(!changed)
            showSelection();

        if(changed || mixed)
            callEvent(onSelection, event::Info(this));
    }
    else if(text.empty())
        showSelection();
    else
    {
        bool added=false;

        commitCustom(text, added);
    }
}

// The handler may refuse it (refuseCustomValue()); the field then keeps it in
// the refused colour, and the value stays what it was.
bool SearchComboBox::commitCustom(const String &text, bool &added)
{
    Busy busy(*this);
    event::Info info(this);

    added=false;
    const SelectionState before=selectionState();

    // a new free-text pick past the limit: refused before the app is asked
    if(m_multi && atSelectionLimit())
    {
        bool picked=false;

        for(const Pick &pick : m_picks)
            picked=picked || (pick.custom && (pick.value.label == text));

        if(!picked)
        {
            setRefused(true);
            firePickRefused(NoOption);
            return false;
        }
    }

    info.string=text;
    m_refusing=false;
    callEvent(onCustomValue, info);

    if(m_refusing)
    {
        m_refusing=false;
        setRefused(true);
        return false;
    }

    if(m_multi)
    {
        // a text picked already is not picked twice
        bool picked=false;

        for(const Pick &pick : m_picks)
            picked=picked || (pick.custom && (pick.value.label == text));

        if(!picked)
            addPick(NoOption, text);
        // from mixed, a text picked beneath is the user's edit too, as
        // pick() takes it: the caller's onSelectionChange clears mixed
        added=!picked || m_edits.isMixed();
        return true;
    }

    // an accepted value gives a mixed box its value (a pick, as pick()'s)
    const bool mixed=m_edits.isMixed();

    m_selected=NoOption;
    m_held=false;
    m_hasCustom=true;
    m_custom=text;
    if(mixed)
        m_edits.setMixed(false);
    showSelection();
    // its width is in the box's (calculateSize)
    invalidate();
    if(mixed || (selectionState() != before))
        m_edits.discrete();
    return true;
}

void SearchComboBox::onKeyboardFocus()
{
    ParentClass::onKeyboardFocus();

    if(m_filterable)
        m_field->focus();
}

void SearchComboBox::setDisabled(bool disabled)
{
    // a disabled box picks nothing: its open list goes
    if(disabled)
        closeList();

    ParentClass::setDisabled(disabled);

    if(m_field)
        m_field->setDisabled(disabled);

    for(Pick &pick : m_picks)
        pick.chip->setDisabled(disabled);
}

void SearchComboBox::setFont(const gweni::Font &font)
{
    ParentClass::setFont(font);

    if(m_field)
        m_field->setFont(font);
}

// The field covers the text area: from the text inset to the text padding
// before the chevron's column, the box's height, so its text lands where the
// box's own would.
void SearchComboBox::arrange(skin::Base *skin, Dim dim)
{
    if(m_icon)
    {
        const Rect &bounds=m_icon->getBounds();

        if(dim == Dim::X)
            placeChild(m_icon, Rect(m_padding.left+ChevronInset, bounds.y, IconSize, IconSize));
        else
            placeChild(m_icon, Rect(bounds.x, (getHeight()-IconSize)/2, IconSize, IconSize));
    }

    if(m_multi)
    {
        std::vector<Rect> chips;
        Rect field;
        int height;

        flowRects(getWidth(), chips, field, height);

        for(size_t i=0; i < m_picks.size(); ++i)
        {
            const Rect &bounds=m_picks[i].chip->getBounds();

            if(dim == Dim::X)
                placeChild(m_picks[i].chip, Rect(chips[i].x, bounds.y, chips[i].w, bounds.h));
            else
                placeChild(m_picks[i].chip, Rect(bounds.x, chips[i].y, bounds.w, chips[i].h));
        }

        if(m_field && !m_field->hidden())
        {
            const Rect &bounds=m_field->getBounds();

            if(dim == Dim::X)
                placeChild(m_field, Rect(field.x, bounds.y, field.w, bounds.h));
            else
                placeChild(m_field, Rect(bounds.x, field.y, bounds.w, field.h));
        }
    }
    else if(m_field && !m_field->hidden())
    {
        const Rect &bounds=m_field->getBounds();
        const Padding &text=getTextPadding();

        if(dim == Dim::X)
            placeChild(m_field, Rect(m_padding.left+text.left, bounds.y,
                std::max(0, getWidth()-m_padding.left-text.left-m_padding.right-text.right), bounds.h));
        else
            placeChild(m_field, Rect(bounds.x, 0, bounds.w, getHeight()));
    }

    ParentClass::arrange(skin, dim);
}

void SearchComboBox::onPress(event::Info)
{
    Canvas *canvas=getCanvas();

    if(!canvas)
        return;

    if(m_filterable)
        m_field->focus();

    if(isListOpen())
    {
        canvas->closeMenus();
        return;
    }

    canvas->closeMenus();
    openList();

    if(m_filterable)
        m_field->onSelectAll(m_field);
}

String SearchComboBox::addRowText(const String &text)
{
    return "Add \xe2\x80\x9c"+text+"\xe2\x80\x9d";
}

void SearchComboBox::bindRow(Base *control, size_t item)
{
    internal::SearchComboBoxRow *row=gweni_cast<internal::SearchComboBoxRow>(control);

    if(!row || (item >= shownRowCount()))
        return;

    m_filter.countBind();

    const size_t key=m_filter.rowKey(item);

    if((key == NoMatchKey) || FilteredList::isHeaderKey(key))
    {
        const bool header=(key != NoMatchKey);

        row->setText(header?m_categories[FilteredList::headerCategory(key)]:String(noMatchesText()));
        row->setHeader(header);
        row->setIcon(String(), hasIcons());
        row->setDisabled(true);
        row->setHighlighted(false);
        row->setChecked(false);
        return;
    }

    row->setText((key == AddRowKey)?addRowText(m_filter.query()):m_options[key].label);
    row->setHeader(false);
    row->setIcon((key == AddRowKey)?String():m_options[key].icon, hasIcons());
    // at the limit only the picks can be taken away
    row->setDisabled(limitRefuses(key));
    row->setHighlighted(item == m_filter.highlightPosition());
    row->setChecked((key != AddRowKey) && isPicked(static_cast<int>(key)));
}

// An option row picks it; the Add row adds what was typed, closing the list
// unless the handler refused it.
void SearchComboBox::pickPosition(size_t position)
{
    if(!takesEdits())
        return;

    EditBase base(*this);
    Busy busy(*this);
    const size_t key=m_filter.rowKey(position);
    // a handler of onCustomValue or onSelectionChange may have moved it
    const Base *const focused=KeyboardFocus;

    if(limitRefuses(key))
    {
        if(key == AddRowKey)
            setRefused(true);
        firePickRefused((key == AddRowKey)?NoOption:static_cast<int>(key));
        return;
    }

    if(key == AddRowKey)
    {
        // a copy: a handler may set the field's text
        const String text=m_field->getText();
        bool added=false;

        if(!commitCustom(text, added))
            return;

        if(m_multi)
        {
            // the field emptied (the query no longer the text), then the event
            afterMultiPick(NoOption, focused);

            if(added)
                fireSelectionChange(NoOption);
        }
        else
        {
            closeList();
            focusInputUnlessMoved(focused);
        }
        return;
    }

    if((key == NoMatchKey) || FilteredList::isHeaderKey(key))
        return;

    if(m_multi)
    {
        togglePick(static_cast<int>(key));
        afterMultiPick(static_cast<int>(key), focused);
        fireSelectionChange(static_cast<int>(key));
    }
    else
        pick(static_cast<int>(key), true);
}

void SearchComboBox::rowPressed(event::Info info)
{
    if(info.integer < shownRowCount())
        pickPosition(info.integer);
}

// The option's place among the shown ones, O(matches) on data.
void SearchComboBox::setHighlightedIndex(int index)
{
    m_filter.highlight((index < 0)?VirtualList::NoItem:m_filter.positionOf(static_cast<size_t>(index)), true);
}

void SearchComboBox::rowHovered(internal::SearchComboBoxRow *row)
{
    m_filter.rowHovered(row);
}

// The options in the order an unfiltered list shows them: those in no
// category first, then each category's, each group in option order. Without
// categories that is option order (an index step); with them a scan, O(options).
int SearchComboBox::adjacentOption(int index, int direction) const
{
    const int count=static_cast<int>(m_options.size());

    if(count == 0)
        return NoOption;

    if(!m_filter.hasCategories())
    {
        if(index == NoOption)
            return (direction > 0)?0:count-1;

        const int next=index+direction;

        return ((next >= 0) && (next < count))?next:NoOption;
    }

    // (group, index): group 0 for no category, c+1 for category c
    auto rank=[this](int option)
        {
            const size_t category=m_filter.category(static_cast<size_t>(option));

            return std::make_pair((category == FilteredList::NoCategory)?size_t(0):category+1, option);
        };
    const bool none=(index == NoOption);
    const auto at=none?std::make_pair(size_t(0), 0):rank(index);
    int best=NoOption;

    for(int i=0; i < count; ++i)
    {
        const auto r=rank(i);

        if(!none && ((direction > 0)?!(at < r):!(r < at)))
            continue;
        if((best == NoOption) || ((direction > 0)?(r < rank(best)):(rank(best) < r)))
            best=i;
    }
    return best;
}

bool SearchComboBox::onKeyUp(bool down)
{
    if(!down || !takesEdits())
        return true;

    if(isListOpen())
        m_filter.step(-1);
    else if(m_multi)
        openList();
    else if(m_selected != NoOption)
    {
        const int previous=adjacentOption(m_selected, -1);

        if(previous != NoOption)
            select(previous, true);
    }

    return true;
}

bool SearchComboBox::onKeyDown(bool down)
{
    if(!down || !takesEdits())
        return true;

    if(isListOpen())
        m_filter.step(1);
    else if(m_multi)
        openList();
    else if((m_selected == NoOption) && !m_options.empty())
        select(adjacentOption(NoOption, 1), true);
    else if(m_selected != NoOption)
    {
        const int next=adjacentOption(m_selected, 1);

        if(next != NoOption)
            select(next, true);
    }

    return true;
}

// Open, the highlighted row is picked (the Add row adds the text). Closed,
// a free-text box takes what was typed (resolveText()).
bool SearchComboBox::onKeyReturn(bool down)
{
    if(!takesEdits())
        return false;

    if(!isListOpen())
    {
        if(!m_allowCustom || (m_field->getText() == fieldValueText()))
            return false;

        if(down)
            resolveText();
        return true;
    }

    if(down && (m_filter.highlightPosition() != VirtualList::NoItem))
        pickPosition(m_filter.highlightPosition());
    // the Add row the limit takes no highlight on: its refusal said
    else if(down && m_addRow && limitRefuses(AddRowKey))
        pickPosition(m_filter.shownKeys().size());
    return true;
}

bool SearchComboBox::onKeyBackspace(bool down)
{
    if(!m_multi || !takesEdits())
        return false;

    if(down && !m_picks.empty())
        removePick(m_picks.size()-1, true);
    return true;
}

// Open, it closes the list and gives the field back the value; closed with
// the field edited (the list toggled shut, a refused value), it gives it
// back too.
bool SearchComboBox::onKeyEscape(bool down)
{
    const bool edited=m_filterable && (m_field->getText() != fieldValueText());

    if(!isListOpen() && !edited)
        return false;

    if(down)
    {
        closeList();
        showSelection();
    }
    return true;
}


///////////////////////////////////////////////////////////////////////////
// Multi-select

void SearchComboBox::setMultiSelect(bool multi)
{
    if(m_multi == multi)
        return;

    closeList();
    clearPicks(false);
    m_multi=multi;
    m_selected=NoOption;
    m_held=false;
    m_hasCustom=false;
    m_custom.clear();
    setRefused(false);

    // the box grows with its rows of chips: a request is the least it is;
    // single again, the height flag it had before
    if(multi)
    {
        m_singleHeightFlag=getSizeFlags().vertical;
        setSizeFlags({getSizeFlags().horizontal, SizeFlag::Expand});
    }
    else
        setSizeFlags({getSizeFlags().horizontal, m_singleHeightFlag});

    showSelection();
    invalidate();
}

std::vector<int> SearchComboBox::getSelectedIndices() const
{
    std::vector<int> indices;

    for(const Pick &pick : m_picks)
    {
        if(pick.option != NoOption)
            indices.push_back(pick.option);
    }
    return indices;
}

std::vector<String> SearchComboBox::getSelectedValues() const
{
    std::vector<String> values;

    for(const Pick &pick : m_picks)
    {
        if(pick.custom || pick.value.name.empty())
            values.push_back(pick.value.label);
        else
            values.push_back(pick.value.name);
    }
    return values;
}

void SearchComboBox::setSelectedIndices(const std::vector<int> &indices)
{
    if(!m_multi)
        return;

    clearPicks(false);

    for(int index : indices)
    {
        if((m_maxSelected > 0) && (m_picks.size() >= m_maxSelected))
            break;

        if((index >= 0) && (static_cast<size_t>(index) < m_options.size()) && !isPicked(index))
        {
            addPick(index, String());
            refreshCheck(index);
        }
    }
}

bool SearchComboBox::isPicked(int index) const
{
    return (index >= 0) && (static_cast<size_t>(index) < m_picked.size()) && m_picked[index];
}

std::vector<Chip *> SearchComboBox::getChips() const
{
    std::vector<Chip *> chips;

    for(const Pick &pick : m_picks)
        chips.push_back(pick.chip);
    return chips;
}

// A removable chip, owner-placed by the box (arrange), taking no keyboard: a
// press on it leaves the focus with the field (pressKeepsKeyboardFocus) or
// gives it to the box.
void SearchComboBox::addPick(int index, const String &text)
{
    Chip *chip=newChild<Chip>();

    chip->setPlacement(Placement::Owner);
    chip->setText((index == NoOption)?text:m_options[index].label);
    // read-only, the chips show no x
    chip->setRemovable(!m_edits.isReadOnly());
    chip->setKeyboardInputEnabled(false);
    chip->setTabable(false);
    chip->setDisabled(isDisabled());
    chip->onRemove.add(this, &SearchComboBox::chipRemoved);
    chip->setHidden(m_edits.isMixed());

    // the option's icon before the label, at the rows' icon size (Button's
    // image is the texture's size)
    if((index != NoOption) && !m_options[index].icon.empty())
    {
        chip->setImage(m_options[index].icon);

        if(ImagePanel *icon=chip->getImagePanel())
        {
            icon->setScaleMode(ImageScaleMode::Fit);
            icon->setMouseInputEnabled(false);
            icon->setSize(IconSize, IconSize);

            Padding padding=chip->getTextPadding();

            padding.left=icon->getMargin().left+IconSize+IconGap;
            chip->setTextPadding(padding);
        }
    }

    Pick pick;

    pick.option=index;
    pick.custom=(index == NoOption);
    pick.value=pick.custom?Option{text, String(), String()}:m_options[index];
    pick.chip=chip;
    m_picks.push_back(std::move(pick));

    if(index != NoOption)
        m_picked[index]=1;

    invalidate();
    limitChanged();
}

// Hidden at once and deleted after the frame: this can run from the chip's own
// remove button's click.
void SearchComboBox::removePick(size_t at, bool doEvents)
{
    EditBase base(*this, doEvents);

    if(at >= m_picks.size())
        return;

    const Pick pick=m_picks[at];

    m_picks.erase(m_picks.begin()+static_cast<std::ptrdiff_t>(at));

    if(pick.option != NoOption)
        m_picked[pick.option]=0;

    // hidden, it takes no click: its onRemove (which may be running now)
    // keeps its handler until the chip goes
    pick.chip->hide();
    pick.chip->delayedDelete();
    invalidate();
    refreshCheck(pick.option);
    limitChanged();

    if(doEvents)
        fireSelectionChange(pick.option);
}

void SearchComboBox::chipRemoved(event::Info info)
{
    for(size_t i=0; i < m_picks.size(); ++i)
    {
        if(m_picks[i].chip == info.controlCaller)
            return removePick(i, true);
    }
}

void SearchComboBox::clearPicks(bool keepCustom)
{
    for(size_t i=m_picks.size(); i-- > 0;)
    {
        if(!keepCustom || !m_picks[i].custom)
            removePick(i, false);
    }
}

void SearchComboBox::togglePick(int index)
{
    if(isPicked(index))
    {
        for(size_t i=0; i < m_picks.size(); ++i)
        {
            if(m_picks[i].option == index)
                return removePick(i, false);
        }
        return;
    }

    addPick(index, String());
    refreshCheck(index);
}

void SearchComboBox::fireSelectionChange(int index)
{
    event::Info info(this);

    info.integer=static_cast<size_t>(index);
    callEvent(onSelectionChange, info);
}

void SearchComboBox::firePickRefused(int index)
{
    event::Info info(this);

    info.integer=static_cast<size_t>(index);
    callEvent(onPickRefused, info);
}

void SearchComboBox::setMaxSelected(size_t count)
{
    if(m_maxSelected == count)
        return;

    m_maxSelected=count;
    limitChanged();
}

bool SearchComboBox::atSelectionLimit() const
{
    return m_multi && (m_maxSelected > 0) && (m_picks.size() >= m_maxSelected);
}

bool SearchComboBox::limitRefuses(size_t key) const
{
    if(!atSelectionLimit())
        return false;

    if(key == AddRowKey)
        return true;

    return (key < m_options.size()) && !isPicked(static_cast<int>(key));
}

// Only when the limit is reached or left: the pooled rows bound again (a
// handful, whatever the options), a highlight on a row the limit now refuses
// taken away.
void SearchComboBox::limitChanged()
{
    const bool atLimit=atSelectionLimit();

    if(atLimit == m_limitShown)
        return;

    m_limitShown=atLimit;

    if(!m_rows || !isListOpen())
        return;

    m_rows->refresh();

    const size_t position=m_filter.highlightPosition();

    if((position != VirtualList::NoItem) && !m_filter.isHighlightable(position))
        m_filter.highlight(VirtualList::NoItem, false);
}

void SearchComboBox::rowRefused(internal::SearchComboBoxRow *row)
{
    if(!m_rows || isDisabled())
        return;

    const size_t item=m_rows->itemForRow(row);

    if(item >= shownRowCount())
        return;

    const size_t key=m_filter.rowKey(item);

    if(!limitRefuses(key))
        return;
    if(key == AddRowKey)
        setRefused(true);
    firePickRefused((key == AddRowKey)?NoOption:static_cast<int>(key));
}

void SearchComboBox::refreshCheck(int index)
{
    if(!m_rows || (index == NoOption))
        return;

    for(Base *control : m_rows->getRows())
    {
        const size_t item=m_rows->itemForRow(control);

        if((item < m_filter.shownKeys().size()) && (m_filter.rowKey(item) == static_cast<size_t>(index)))
        {
            if(auto *row=gweni_cast<internal::SearchComboBoxRow>(control))
            {
                row->setChecked(isPicked(index));
                // a pick taken away while still at a lowered limit is refused
                row->setDisabled(limitRefuses(static_cast<size_t>(index)));
            }
        }
    }
}

// The list stays open. A query typed is over: the field is emptied and the
// list shows every option again (only the rows whose option changed bound
// again), the highlight on the option just picked.
void SearchComboBox::afterMultiPick(int option, const Base *focused)
{
    clearQuery();

    if(option != NoOption)
        setHighlightedIndex(option);

    focusInputUnlessMoved(focused);
}

// The field emptied whatever it holds, a refusal over with it.
void SearchComboBox::clearQuery()
{
    if(!m_filterable)
        return;

    setRefused(false);

    if(!m_field->getText().empty())
        m_field->showText(String());
    m_fieldEdited=false;

    if(m_filter.query().empty())
        return;

    m_filter.clearQuery();

    if(isListOpen())
        filter();
}

// Each chip at its preferred size (cut to the row), left to right from the
// text inset, a new row when the next does not fit; the field after the last
// chip when MinFieldWidth fits beside it, on a row of its own otherwise, to
// the row's end. A row is as high as the highest of the chips' and the field's
// line; the box is its rows and its vertical padding, at least its one-line
// height.
void SearchComboBox::flowRects(int width, std::vector<Rect> &chips, Rect &field, int &height)
{
    const Padding &text=getTextPadding();
    const int left=m_padding.left+text.left;
    const int right=std::max(left, width-m_padding.right-text.right);
    const bool hasField=m_field && !m_field->hidden();
    int rowHeight=hasField?measureLineHeight(m_field->getFont()):0;

    for(const Pick &pick : m_picks)
        rowHeight=std::max(rowHeight, pick.chip->getPreferredSize().height);

    if(rowHeight <= 0)
        rowHeight=measureLineHeight(getFont());

    int x=left;
    int y=m_padding.top;

    chips.clear();

    for(const Pick &pick : m_picks)
    {
        // mixed, the chips are hidden and take no room
        if(m_edits.isMixed())
        {
            chips.push_back(Rect(left, m_padding.top, 0, 0));
            continue;
        }

        const int w=std::min(pick.chip->getPreferredSize().width, right-left);

        if((x > left) && (x+w > right))
        {
            x=left;
            y+=rowHeight+RowGap;
        }

        chips.push_back(Rect(x, y, w, rowHeight));
        x+=w+ChipGap;
    }

    if(hasField)
    {
        if((x > left) && (x+MinFieldWidth > right))
        {
            x=left;
            y+=rowHeight+RowGap;
        }
        field=Rect(x, y, right-x, rowHeight);
    }
    else
        field=Rect();

    const bool empty=(m_picks.empty() || m_edits.isMixed()) && !hasField;

    height=empty?0:y+rowHeight+m_padding.bottom;
}

void SearchComboBox::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    // the rows at the width the X arrange gave the box, final by now
    if(m_multi && (dim == Dim::Y))
    {
        std::vector<Rect> chips;
        Rect field;
        int height;

        flowRects(getWidth(), chips, field, height);
        m_preferredSize.height=std::max(m_preferredSize.height, preferredFromContent(height, Dim::Y));
        return;
    }

    if((dim != Dim::X) || (m_options.empty() && !m_hasCustom && !m_held))
        return;

    // a free-text or held value too: only one is, measured as the box lays out
    const bool other=m_hasCustom || m_held;
    const int widest=std::max(optionsTextWidth(),
        other?measureText(getFont(), shownValueText()).x:0);
    const Padding &textPadding=getTextPadding();

    m_preferredSize.width=std::max(m_preferredSize.width, preferredFromContent(
        widest+textPadding.left+textPadding.right+m_padding.left+m_padding.right, Dim::X));
}

// Appended options are measured alone; a new set, font or text layout
// measures every label again.
int SearchComboBox::optionsTextWidth()
{
    const renderer::Base *renderer=getSkin()?getSkin()->getRenderer():nullptr;
    const unsigned serial=renderer?renderer->textLayoutSerial():0;
    const gweni::Font &font=getFont();

    if(!m_widthsValid || !(font == m_widthsFont) || (renderer != m_widthsRenderer) || (serial != m_widthsSerial))
    {
        m_optionWidths.clear();
        m_widestWidth=0;
    }

    // fewer options than measured (a new set is measured from scratch)
    if(m_optionWidths.size() > m_options.size())
    {
        m_optionWidths.resize(m_options.size());
        m_widestWidth=0;

        for(int width : m_optionWidths)
            m_widestWidth=std::max(m_widestWidth, width);
    }

    while(m_optionWidths.size() < m_options.size())
    {
        m_optionWidths.push_back(measureText(font, m_options[m_optionWidths.size()].label).x);
        m_widestWidth=std::max(m_widestWidth, m_optionWidths.back());
    }

    m_widthsValid=true;
    m_widthsFont=font;
    m_widthsRenderer=renderer;
    m_widthsSerial=serial;
    return m_widestWidth;
}

void SearchComboBox::updateColors()
{
    if(!shouldDrawBackground())
        return setTextColorFromState(getSkin()->Colors.Button.Normal);

    ParentClass::updateColors();
    if(m_edits.isInherited() && !isDisabled())
        setTextColorFromState(getSkin()->Colors.ComboBoxInheritedText);
}

}//namespace controls
}//namespace gweni
