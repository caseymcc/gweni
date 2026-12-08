/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/gweni.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/hsvColorPicker.h>
#include <gweni/controls/label.h>
#include <gweni/controls/popup.h>
#include <gweni/controls/textBox.h>
#include <gweni/utility.h>

#include <algorithm>

namespace gweni
{
namespace controls
{

namespace
{
//! A number field's width: three digits and the TextBox padding.
constexpr int NumberWidth=34;
//! The hex field's width: "#RRGGBBAA" and the padding.
constexpr int HexWidth=84;
//! The intensity field's width: "-10.00" and the padding.
constexpr int IntensityWidth=44;
//! The eyedropper button's width.
constexpr int EyedropperWidth=36;
//! The units between the swatch, a label and the field it names.
constexpr int Gap=4;
//! The units between the picker and a swatch row, and between the rows.
constexpr int RowGap=6;

const char *const ChannelNames[4]={"R", "G", "B", "A"};

unsigned char &channelRef(gweni::Color &color, int channel)
{
    switch(channel)
    {
    case 0: return color.r;
    case 1: return color.g;
    case 2: return color.b;
    default: return color.a;
    }
}

//! \p text as an optional '-' and 1-6 digits, in \p value.
bool parseInt(const String &text, int &value)
{
    const size_t start=(!text.empty() && text[0] == '-')?1:0;

    if(text.size() == start || text.size()-start > 6)
        return false;
    for(size_t i=start; i < text.size(); ++i)
    {
        if(text[i] < '0' || text[i] > '9')
            return false;
    }
    value=atoi(text.c_str());
    return true;
}

std::vector<gweni::Color> &recentList()
{
    static std::vector<gweni::Color> recent;

    return recent;
}
}

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(ColorSwatchRow)
{
    setSizeFlags({SizeFlag::Shrink, SizeFlag::Shrink});
}

ColorButton *ColorSwatchRow::getButton(size_t i) const
{
    return i < m_colors.size()?m_buttons[i]:nullptr;
}

void ColorSwatchRow::setColors(const std::vector<gweni::Color> &colors)
{
    if(colors == m_colors)
        return;

    const size_t shownBefore=m_colors.size();

    m_colors=colors;
    while(m_buttons.size() < m_colors.size())
    {
        ColorButton *button=newChild<ColorButton>();

        button->setPlacement(Placement::Owner);
        button->setSize(Cell, Cell);
        button->onPressCaller.add(this, &ColorSwatchRow::onButtonPressed);
        m_buttons.push_back(button);
    }
    for(size_t i=0; i < m_buttons.size(); ++i)
    {
        const bool shown=i < m_colors.size();

        if(shown)
            m_buttons[i]->setColor(m_colors[i]);
        m_buttons[i]->setHidden(!shown);
    }
    // a new count is a new size; new colours alone only mark the buttons
    if(m_colors.size() != shownBefore)
        invalidate();
}

void ColorSwatchRow::calculateSize(skin::Base *skin, Dim dim)
{
    // the buttons are placed here, not measured as children
    ParentClass::calculateSize(skin, dim);

    const int count=(int)m_colors.size();
    const int columns=std::min(count, Columns);
    const int rows=(count+Columns-1)/Columns;
    const int Pitch=Cell+Gap;

    if(dim == Dim::X)
        m_preferredSize.width=preferredFromContent(columns?columns*Pitch-Gap:0, Dim::X);
    else
        m_preferredSize.height=preferredFromContent(rows?rows*Pitch-Gap:0, Dim::Y);
}

void ColorSwatchRow::layout(skin::Base *skin)
{
    // placed here, not in arrangeHorizontal/arrangeVertical: a row of 16
    // buttons or more lays out only its changed children, a walk that skips
    // those (Base::m_changedChildren)
    ParentClass::layout(skin);
    for(size_t i=0; i < m_buttons.size(); ++i)
        placeChild(m_buttons[i], (int)(i%Columns)*(Cell+Gap), (int)(i/Columns)*(Cell+Gap), Cell, Cell);
}

void ColorSwatchRow::onButtonPressed(event::Info info)
{
    onColorPressed.call(this, info.controlCaller);
}

}//namespace internal

GWENI_CONTROL_CONSTRUCTOR(ColorEdit)
{
    // as wide and as high as its swatch and fields
    setSizeFlags({SizeFlag::Shrink, SizeFlag::Shrink});

    m_swatch=newChild<ColorButton>();
    m_swatch->setDock(DockPosition::Left);
    m_swatch->setColor(m_color);
    m_swatch->onPressCaller.add(this, &ColorEdit::onSwatchPressed);
    // a press focuses the swatch (no Tab stop), so Ctrl+C and Ctrl+V reach it
    m_swatch->setKeyboardInputEnabled(true);

    buildFields();

    m_edits.setFormatter([this]() {
        const String hex=ColorButton::toHex(m_color, m_alpha);

        return m_hdr?hex+" "+ValueEditor::numberText(m_intensity):hex;
    });
    m_edits.setParser([this](const String &text) {
        // "#RRGGBBAA", with HDR optionally a space and the stops after it
        const size_t space=text.find(' ');
        gweni::Color color;
        float stops=m_intensity;

        if(!ColorButton::fromHex(text.substr(0, space), color, m_alpha))
            return false;
        if(space != String::npos)
        {
            double value=0.0;

            if(!m_hdr || !DragNumber::parseNumber(text.substr(space+1), value))
                return false;
            stops=(float)value;
        }
        applyValue(color, stops, nullptr, true);
        return true;
    });
    m_edits.addClipboardAccelerators(m_swatch);
    // mixed: a neutral swatch and every field the dash, the colour beneath
    m_edits.setStateHandler([this](ValueEditor::State state) {
        if(state == ValueEditor::State::Mixed)
            showMixed();
        else if(state == ValueEditor::State::ReadOnly)
            showReadOnly();
        // inherited, the fields' text in the TextBox family's inherited colour
        else
        {
            for(TextBox *field : m_fields)
            {
                if(field)
                    field->asValueEditor()->setInherited(m_edits.isInherited());
            }
            if(m_intensityField)
                m_intensityField->asValueEditor()->setInherited(m_edits.isInherited());
        }
    });
    m_edits.onEdit.add(this, &ColorEdit::onOwnEdit);
}

void ColorEdit::showMixed()
{
    const bool mixed=m_edits.isMixed();

    m_swatch->setMixed(mixed);
    for(TextBox *field : m_fields)
    {
        if(field)
            field->asValueEditor()->setMixed(mixed);
    }
    if(m_intensityField)
        m_intensityField->asValueEditor()->setMixed(mixed);
}

// Read-only: the fields take the focus, a selection and Ctrl+C but no typing,
// the swatch opens no picker (an open one closes) and the eyedropper is
// disabled (a reply meanwhile changes nothing, pickColor()).
void ColorEdit::showReadOnly()
{
    const bool readOnly=m_edits.isReadOnly();

    if(readOnly && isPickerOpen())
        m_popup->close();
    for(TextBox *field : m_fields)
    {
        if(field)
            field->asValueEditor()->setReadOnly(readOnly);
    }
    if(m_intensityField)
        m_intensityField->asValueEditor()->setReadOnly(readOnly);
    if(m_eyedropper)
        m_eyedropper->setDisabled(!takesEdits());
}

void ColorEdit::setDisabled(bool active)
{
    if(active == isDisabled())
        return;

    // the picker closes with its anchor, the swatch, disabled (a Popup's
    // rule), and opens on no disabled anchor
    ParentClass::setDisabled(active);
    m_swatch->setDisabled(active);
    for(int i=0; i < 4; ++i)
    {
        if(m_fields[i])
            m_fields[i]->setDisabled(active);
        if(m_labels[i])
            m_labels[i]->setDisabled(active);
    }
    if(m_intensityLabel)
        m_intensityLabel->setDisabled(active);
    if(m_intensityField)
        m_intensityField->setDisabled(active);
    if(m_eyedropper)
        m_eyedropper->setDisabled(!takesEdits());
}

bool ColorEdit::takesEdits()
{
    return !isDisabled() && !m_edits.isReadOnly();
}

void ColorEdit::pickColor(const gweni::Color &color, Base *part)
{
    if(!takesEdits())
        return;

    // the colour picked shows, a mixed one's too, and is the user's edit
    // once it is not the colour shown (as a part's edit that unmixes)
    const bool wasMixed=m_edits.isMixed();
    const bool changed=applyColor(color, nullptr, true);

    m_edits.setMixed(false);
    if(changed || wasMixed)
        m_edits.discrete(part);
}

const std::vector<gweni::Color> &ColorEdit::recentColors()
{
    return recentList();
}

void ColorEdit::addRecentColor(const gweni::Color &color)
{
    std::vector<gweni::Color> &recent=recentList();

    recent.erase(std::remove(recent.begin(), recent.end(), color), recent.end());
    recent.insert(recent.begin(), color);
    if(recent.size() > RecentCount)
        recent.resize(RecentCount);
}

void ColorEdit::clearRecentColors()
{
    recentList().clear();
}

void ColorEdit::onOwnEdit(event::Info info)
{
    switch((EditPhase)info.integer)
    {
    case EditPhase::Begin:
        m_editChanged=false;
        break;
    case EditPhase::Update:
        m_editChanged=true;
        break;
    case EditPhase::Commit:
        if(m_editChanged)
            addRecentColor(m_color);
        m_editChanged=false;
        break;
    case EditPhase::Cancel:
        m_editChanged=false;
        break;
    }
}

void ColorEdit::setSwatches(const std::vector<gweni::Color> &swatches)
{
    m_swatches=swatches;
    if(m_swatchRow)
    {
        m_swatchRow->setColors(m_swatches);
        m_swatchRow->setHidden(m_swatches.empty());
    }
}

void ColorEdit::onSwatchChosen(event::Info info)
{
    ColorButton *button=gweni_cast<ColorButton>(info.control);

    // a pick is the whole edit in one
    if(button)
        pickColor(button->getColor(), button);
}

void ColorEdit::onPartEdit(event::Info info)
{
    const EditPhase phase=static_cast<EditPhase>(info.integer);

    // a user's edit of a part gives a mixed ColorEdit its colour
    if(phase == EditPhase::Begin)
    {
        m_editBeganMixed=m_edits.isMixed();
        if(m_editBeganMixed)
            m_edits.setMixed(false);
    }

    // a field, or the picker (whose own parts' edits are the picker's)
    m_edits.forward(info, info.controlCaller, (phase == EditPhase::Begin) && m_editBeganMixed);

    // its Cancel, the colour beneath back, makes it mixed again
    if(phase == EditPhase::Cancel || phase == EditPhase::Commit)
    {
        const bool remix=(phase == EditPhase::Cancel) && m_editBeganMixed;

        m_editBeganMixed=false;
        if(remix)
            m_edits.setMixed(true);
    }
}

void ColorEdit::buildFields()
{
    // a field's edit ends with the field
    if(m_edits.isEditing() && ((channelOf(m_edits.editPart()) >= 0) || (m_intensityField && m_edits.editPart() == m_intensityField)))
        m_edits.commit();

    for(int i=0; i < 4; ++i)
    {
        delete m_labels[i];
        delete m_fields[i];
        m_labels[i]=nullptr;
        m_fields[i]=nullptr;
    }

    // The fields are TextBoxes, which are Fixed: each keeps the 20-unit
    // height and the width asked for here, its text scrolling inside it.
    if(m_mode == ColorEditMode::Hex)
    {
        TextBox *field=newChild<TextBox>();

        field->setDock(DockPosition::Left);
        field->setMargin(Margin(Gap, 0, 0, 0));
        field->setSize(HexWidth, 20);
        m_fields[0]=field;
    }
    else
    {
        for(int i=0; i < 4; ++i)
        {
            Label *label=newChild<Label>();

            label->setText(ChannelNames[i]);
            label->setDock(DockPosition::Left);
            label->setMargin(Margin(Gap, 0, 2, 0));
            label->setTextAlignment(Alignment::Left|Alignment::CenterV);
            m_labels[i]=label;

            TextBox *field=newChild<TextBoxNumeric>();

            field->setDock(DockPosition::Left);
            field->setSize(NumberWidth, 20);
            m_fields[i]=field;
        }
        m_labels[3]->setHidden(!m_alpha);
        m_fields[3]->setHidden(!m_alpha);
    }

    for(int i=0; i < 4; ++i)
    {
        if(!m_fields[i])
            continue;
        m_fields[i]->setText(fieldText(i), false);
        m_fields[i]->setMaxTextLength(m_mode == ColorEditMode::Hex ? 9 : 3);
        m_fields[i]->onTextChangedCaller.add(this, &ColorEdit::onFieldTyped);
        m_fields[i]->onLostFocusCaller.add(this, &ColorEdit::onFieldLostFocus);
        m_fields[i]->asValueEditor()->onEdit.add(this, &ColorEdit::onPartEdit);
        m_fields[i]->setDisabled(isDisabled());
        m_fields[i]->asValueEditor()->setMixed(m_edits.isMixed());
        m_fields[i]->asValueEditor()->setReadOnly(m_edits.isReadOnly());
        m_fields[i]->asValueEditor()->setInherited(m_edits.isInherited());
        if(m_labels[i])
            m_labels[i]->setDisabled(isDisabled());
    }

    // after the new fields, docked Left in child order
    buildIntensityField();
}

void ColorEdit::keepEyedropperLast()
{
    if(m_eyedropper)
        m_eyedropper->bringToFront();
}

void ColorEdit::setSampleHandler(SampleHandler handler)
{
    m_sampleHandler=std::move(handler);
    // a reply asked for under the old handler is no longer wanted
    m_sampleSerial=0;
    if(!m_eyedropper && m_sampleHandler)
    {
        m_eyedropper=newChild<Button>();
        m_eyedropper->setText("Pick");
        m_eyedropper->setToolTipText("Sample a colour");
        m_eyedropper->setDock(DockPosition::Left);
        m_eyedropper->setMargin(Margin(Gap, 0, 0, 0));
        m_eyedropper->setSize(EyedropperWidth, 20);
        m_eyedropper->onPressCaller.add(this, &ColorEdit::onEyedropperPressed);
        m_eyedropper->setDisabled(!takesEdits());
    }
    if(m_eyedropper)
        m_eyedropper->setHidden(!m_sampleHandler);
}

void ColorEdit::onEyedropperPressed(event::Info)
{
    requestSample();
}

void ColorEdit::requestSample()
{
    if(!m_sampleHandler || !takesEdits())
        return;

    // a new request supersedes one still pending
    const unsigned serial=++m_lastSampleSerial;
    const size_t id=getControlId();

    m_sampleSerial=serial;
    m_sampleHandler(this, [id, serial](const gweni::Color &color) {
        // by id: a reply for a ColorEdit deleted meanwhile finds none
        if(ColorEdit *edit=gweni_cast<ColorEdit>(Base::getControlById(id)))
            edit->takeSample(serial, color);
    });
}

void ColorEdit::takeSample(unsigned serial, gweni::Color color)
{
    if(serial == 0 || serial != m_sampleSerial)
        return;
    m_sampleSerial=0;
    pickColor(color, m_eyedropper);
}

void ColorEdit::buildIntensityField()
{
    delete m_intensityLabel;
    delete m_intensityField;
    m_intensityLabel=nullptr;
    m_intensityField=nullptr;
    if(!m_hdr)
    {
        keepEyedropperLast();
        return;
    }

    m_intensityLabel=newChild<Label>();
    m_intensityLabel->setText("EV");
    m_intensityLabel->setDock(DockPosition::Left);
    m_intensityLabel->setMargin(Margin(Gap, 0, 2, 0));
    m_intensityLabel->setTextAlignment(Alignment::Left|Alignment::CenterV);

    m_intensityField=newChild<DragNumber>();
    m_intensityField->setDock(DockPosition::Left);
    m_intensityField->setRange(-MaxStops, MaxStops);
    m_intensityField->setSpeed(0.05);
    m_intensityField->setFormat("%.2f");
    m_intensityField->setSize(IntensityWidth, 20);
    m_intensityField->setNumber(m_intensity, false);
    m_intensityField->onValueChanged.add(this, &ColorEdit::onIntensityChanged);
    m_intensityField->asValueEditor()->onEdit.add(this, &ColorEdit::onPartEdit);
    m_intensityLabel->setDisabled(isDisabled());
    m_intensityField->setDisabled(isDisabled());
    m_intensityField->asValueEditor()->setMixed(m_edits.isMixed());
    m_intensityField->asValueEditor()->setReadOnly(m_edits.isReadOnly());
    m_intensityField->asValueEditor()->setInherited(m_edits.isInherited());
    keepEyedropperLast();
}

void ColorEdit::setHdr(bool hdr)
{
    if(hdr == m_hdr)
        return;

    // an intensity edit ends with its field
    if(!hdr && m_edits.isEditing() && m_intensityField && m_edits.editPart() == m_intensityField)
        m_edits.commit();
    m_hdr=hdr;
    m_swatch->setHdr(m_hdr);
    if(!m_hdr)
        applyValue(m_color, 0.0f, nullptr, true);
    buildIntensityField();
}

void ColorEdit::setIntensity(float stops, bool doEvents)
{
    applyValue(m_color, stops, nullptr, doEvents);
}

void ColorEdit::onIntensityChanged(event::Info)
{
    if(m_intensityField)
        applyValue(m_color, (float)m_intensityField->getNumber(), m_intensityField, true);
}

void ColorEdit::setMode(ColorEditMode mode)
{
    if(mode == m_mode)
        return;

    m_mode=mode;
    buildFields();
}

void ColorEdit::setAlphaEnabled(bool enabled)
{
    if(enabled == m_alpha)
        return;

    m_alpha=enabled;
    if(m_mode == ColorEditMode::Rgba)
    {
        m_labels[3]->setHidden(!m_alpha);
        m_fields[3]->setHidden(!m_alpha);
    }

    gweni::Color color=m_color;

    if(!m_alpha)
        color.a=255;
    if(!applyColor(color, nullptr, true) && m_mode == ColorEditMode::Hex)
        m_fields[0]->setText(fieldText(0), false);
}

TextBox *ColorEdit::getField(int channel) const
{
    if(channel < 0 || channel > 3)
        return nullptr;
    return m_fields[channel];
}

String ColorEdit::fieldText(int channel) const
{
    if(m_mode == ColorEditMode::Hex)
        return ColorButton::toHex(m_color, m_alpha);

    gweni::Color color=m_color;

    return toString(+channelRef(color, channel));
}

int ColorEdit::channelOf(Base *field) const
{
    for(int i=0; i < 4; ++i)
    {
        if(field && field == m_fields[i])
            return i;
    }
    return -1;
}

bool ColorEdit::parseField(int channel, const String &text, gweni::Color &color, bool lenient) const
{
    if(m_mode == ColorEditMode::Hex)
        return ColorButton::fromHex(text, color, m_alpha);

    int value=0;

    if(!parseInt(text, value))
        return false;
    if(!lenient && (value < 0 || value > 255))
        return false;
    channelRef(color, channel)=(unsigned char)clamp(value, 0, 255);
    return true;
}

void ColorEdit::setColor(const gweni::Color &color, bool doEvents)
{
    applyColor(color, nullptr, doEvents);
}

bool ColorEdit::applyColor(gweni::Color color, Base *source, bool doEvents)
{
    return applyValue(color, m_intensity, source, doEvents);
}

bool ColorEdit::applyValue(gweni::Color color, float stops, Base *source, bool doEvents)
{
    if(!m_alpha)
        color.a=255;
    stops=m_hdr?clamp(stops, -MaxStops, MaxStops):0.0f;

    const bool newColor=!(color == m_color);
    const bool newStops=stops != m_intensity;

    if(!newColor && !newStops)
        return false;

    m_intensity=stops;
    if(newStops && m_intensityField && source != m_intensityField)
        m_intensityField->setNumber(m_intensity, false);
    if(!newColor)
    {
        if(doEvents)
            onColorChanged.call(this);
        return true;
    }

    m_color=color;
    m_swatch->setColor(m_color);

    // a field whose text stays the same marks nothing (Label::setText)
    for(int i=0; i < 4; ++i)
    {
        if(m_fields[i] && m_fields[i] != source)
            m_fields[i]->setText(fieldText(i), false);
    }

    if(m_picker && source != m_picker && isPickerOpen())
    {
        m_settingPicker=true;
        m_picker->setColor(m_color);
        m_settingPicker=false;
    }

    if(doEvents)
        onColorChanged.call(this);
    return true;
}

void ColorEdit::onFieldTyped(event::Info info)
{
    const int channel=channelOf(info.controlCaller);

    if(channel < 0)
        return;

    gweni::Color color=m_color;

    if(parseField(channel, m_fields[channel]->getText(), color, false))
        applyColor(color, m_fields[channel], true);
}

void ColorEdit::onFieldLostFocus(event::Info info)
{
    const int channel=channelOf(info.controlCaller);

    if(channel < 0)
        return;

    gweni::Color color=m_color;

    // a number clamped here is a change inside the field's edit, which
    // commits after this
    if(parseField(channel, m_fields[channel]->getText(), color, true) && applyColor(color, m_fields[channel], true))
        m_edits.changed(m_fields[channel]);
    // the value it holds, clamped or reverted: "300" shows "255", "" the
    // colour's number again
    m_fields[channel]->setText(fieldText(channel), false);
}

void ColorEdit::onPickerChanged(event::Info)
{
    if(m_settingPicker || !m_picker)
        return;

    gweni::Color color=m_picker->getColor();

    color.a=m_color.a;
    applyColor(color, m_picker, true);
}

bool ColorEdit::isPickerOpen() const
{
    return m_popup && m_popup->isOpen();
}

void ColorEdit::onSwatchPressed(event::Info)
{
    togglePicker();
}

void ColorEdit::togglePicker()
{
    if(isPickerOpen())
    {
        m_popup->close();
        return;
    }

    if(!getCanvas() || m_edits.isReadOnly())
        return;

    if(!m_popup)
    {
        // this control's: deleted with it, wherever it is then
        m_popup=createPopup();
        m_picker=m_popup->newChild<HSVColorPicker>();
        m_picker->setSize(250, 130);
        m_picker->onColorChanged.add(this, &ColorEdit::onPickerChanged);
        m_picker->asValueEditor()->onEdit.add(this, &ColorEdit::onPartEdit);
        m_picker->setDock(DockPosition::Top);

        m_swatchRow=m_popup->newChild<internal::ColorSwatchRow>();
        m_swatchRow->setDock(DockPosition::Top);
        m_swatchRow->setMargin(Margin(0, RowGap, 0, 0));
        m_swatchRow->onColorPressed.add(this, &ColorEdit::onSwatchChosen);
        m_swatchRow->setColors(m_swatches);
        m_swatchRow->setHidden(m_swatches.empty());

        m_recentRow=m_popup->newChild<internal::ColorSwatchRow>();
        m_recentRow->setDock(DockPosition::Top);
        m_recentRow->setMargin(Margin(0, RowGap, 0, 0));
        m_recentRow->onColorPressed.add(this, &ColorEdit::onSwatchChosen);
    }

    // the recent colours as they are now: not reordered under the mouse
    // while it is open
    m_recentRow->setColors(recentColors());
    m_recentRow->setHidden(recentColors().empty());

    // the picker's "before" swatch is the colour it opened with
    m_settingPicker=true;
    m_picker->setColor(m_color, false, true);
    m_settingPicker=false;
    m_popup->open(m_swatch);
}

}//namespace controls
}//namespace gweni
