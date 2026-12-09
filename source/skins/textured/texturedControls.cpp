#include "gweni/skins/textured/texturedControls.h"
#include "gweni/skins/textured/texturedSkin.h"

#include "gweni/controls/canvas.h"
#include "gweni/controls/reorderable.h"
#include "gweni/controls/breadcrumb.h"
#include "gweni/controls/progressBar.h"
#include "gweni/controls/comboBox.h"
#include "gweni/controls/searchComboBox.h"
#include "gweni/controls/thumbnailGrid.h"
#include "gweni/controls/checkBox.h"
#include "gweni/controls/codeEditor.h"
#include "gweni/controls/collapsiblePanel.h"
#include "gweni/controls/drawer.h"
#include "gweni/controls/logView.h"
#include "gweni/controls/multiStateButton.h"
#include "gweni/controls/terminal.h"
#include "gweni/controls/scrollBarButton.h"
#include "gweni/controls/iconButton.h"
#include "gweni/controls/scrollBarBar.h"
#include "gweni/controls/statusBar.h"
#include "gweni/controls/tabControl.h"
#include "gweni/controls/toolBar.h"
#include "gweni/controls/text.h"
#include "gweni/controls/collapsibleCategory.h"
#include "gweni/controls/listBox.h"
#include "gweni/controls/slider.h"
#include "gweni/controls/rangeSlider.h"
#include "gweni/controls/spinner.h"
#include "gweni/controls/calendar.h"
#include "gweni/controls/plotHistogram.h"
#include "gweni/controls/plotLines.h"
#include "gweni/controls/knob.h"
#include "gweni/controls/chart.h"
#include "gweni/controls/richText.h"
#include "gweni/controls/markdownDocument.h"
#include "gweni/controls/nodeGraph.h"
#include "gweni/controls/colorControls.h"
#include "gweni/controls/colorPicker.h"
#include "gweni/controls/colorButton.h"
#include "gweni/controls/dragNumber.h"
#include "gweni/controls/gradientEditor.h"
#include "gweni/controls/vectorField.h"
#include "gweni/controls/badge.h"
#include "gweni/controls/chip.h"
#include "gweni/controls/switch.h"
#include "gweni/controls/textBox.h"
#include "gweni/controls/separator.h"
#include "gweni/controls/segmentedButtons.h"
#include "gweni/controls/stepper.h"
#include "gweni/controls/selectable.h"
#include "gweni/controls/navigationRail.h"
#include "gweni/controls/splitterBar.h"
#include "gweni/controls/splitContainer.h"
#include "gweni/controls/menuItem.h"
#include "gweni/controls/dropDownButton.h"
#include "gweni/controls/splitButton.h"
#include "gweni/controls/bullet.h"
#include "gweni/controls/windowButtons.h"
#include "gweni/controls/dialogs/dialog.h"
#include "gweni/controls/toast.h"
#include "gweni/controls/properties.h"
#include "gweni/controls/dataTable.h"
#include "gweni/controls/treeTable.h"
#include "gweni/controls/dateEdit.h"
#include "gweni/controls/filePathEditor.h"
#include "gweni/controls/treeNode.h"
#include "gweni/controls/propertyTree.h"
#include "gweni/tools/inspector.h"

#include <algorithm>
#include <cmath>


namespace gweni
{
namespace skin
{
namespace textured
{

//Base
// Fallback renderer used by any control that has no skin renderer of its own.
// A plain controls::Base is a generic, transparent container (grouping/scroll
// holders, inner panels), so it draws nothing. Any *specific* control type that
// falls back to here is genuinely unskinned, so paint it bright red to stand out.
void Base::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // Controls with no skin renderer of their own are generic grouping containers
    // (rows, inner panels, holders) and draw nothing, so the dark theme shows
    // through. (Earlier this painted unskinned controls red as a debug aid.)
    renderer->hidePrimitive(m_primitives[0]);
}


/////////////////////////////////////////////////////////////////////////////
////Button
//size_t Button::Normal;
//size_t Button::Hover;
//size_t Button::Down;
//size_t Button::Disabled;
//
//void Button::staticInit(TexturedSkin *skin)
//{
//    Normal=skin->getTextureEntryId("Button.Normal");
//    Hover=skin->getTextureEntryId("Button.Hover");
//    Down=skin->getTextureEntryId("Button.Down");
//    Disabled=skin->getTextureEntryId("Button.Disabled");
//}
//
//void Button::generate(renderer::Base *renderer, controls::Base *baseControl)
//{
//}
//
//void Button::update(renderer::Base *renderer, controls::Base *baseControl)
//{
////    Button *button=(Button *)baseControl;
////
////    if(button->isDepressed())
////        Down::draw(renderer::Base *render, size_t *primitiveIds, Rect r,
////        const Color &col=colors::White, unsigned int draw=~0);
//}
//
//void Button::remove(renderer::Base *renderer, controls::Base *baseControl)
//{}

///////////////////////////////////////////////////////////////////////////
//CategoryHeaderButton
//6
size_t CategoryHeaderButton::Button;
BorderedPrimitive CategoryHeaderButton::ButtonPrimitive;

void CategoryHeaderButton::staticInit(TexturedSkin *skin)
{
    Button=skin->getTextureEntryId("CategoryList.Header");
    ButtonPrimitive.init(skin, Button);
    m_staticInit=true;
}

void CategoryHeaderButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::CategoryHeader);
}

///////////////////////////////////////////////////////////////////////////
//CollapsibleCategory
//
size_t CollapsibleCategory::Background;
BorderedPrimitive CollapsibleCategory::BackgroundPrimitive;

void CollapsibleCategory::staticInit(TexturedSkin *skin)
{
    Background=skin->getTextureEntryId("CategoryList.Inner");
    BackgroundPrimitive.init(skin, Background);
    m_staticInit=true;
}

void CollapsibleCategory::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::CategoryInner);
}

///////////////////////////////////////////////////////////////////////////
//CategoryList
size_t CategoryList::Outer;
size_t CategoryList::Inner;
size_t CategoryList::Header;

BorderedPrimitive CategoryList::OuterPrimitive;
BorderedPrimitive CategoryList::InnerPrimitive;
BorderedPrimitive CategoryList::HeaderPrimitive;

void CategoryList::staticInit(TexturedSkin *skin)
{
    Outer=skin->getTextureEntryId("CategoryList.Outer");
    Inner=skin->getTextureEntryId("CategoryList.Inner");
    Header=skin->getTextureEntryId("CategoryList.Header");

    OuterPrimitive.init(skin, Outer);
    InnerPrimitive.init(skin, Inner);
    HeaderPrimitive.init(skin, Header);
}

void CategoryList::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::CategoryList);
}

///////////////////////////////////////////////////////////////////////////
//CategoryButton
gweni::Color CategoryButton::Normal;
gweni::Color CategoryButton::Selected;
gweni::Color CategoryButton::Hover;
gweni::Color CategoryButton::AltNormal;
gweni::Color CategoryButton::AltSelected;
gweni::Color CategoryButton::AltHover;

void CategoryButton::staticInit(TexturedSkin *skin)
{
    Normal=skin->Colors.Category.Line.Button;
    Selected=skin->Colors.Category.Line.Button_Hover;
    Hover=skin->Colors.Category.Line.Button_Selected;
    AltNormal=skin->Colors.Category.LineAlt.Button;
    AltSelected=skin->Colors.Category.LineAlt.Button_Hover;
    AltHover=skin->Colors.Category.LineAlt.Button_Selected;

    m_staticInit=true;
}

void CategoryButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::CategoryButton *control=static_cast<controls::CategoryButton *>(baseControl);

    const tokyonight::Surface *surface;
    if(control->isDepressed() || control->getToggleState())
        surface=&tokyonight::ListItemSel;
    else if(control->isHovered())
        surface=&tokyonight::ListItemHover;
    else
        surface=&tokyonight::ListItem;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, *surface);
}

///////////////////////////////////////////////////////////////////////////
//Canvas
void Canvas::staticInit(TexturedSkin *skin)
{
    m_staticInit=true;
}

void Canvas::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // the whole canvas in the Canvas surface, or nothing with its background
    // off again (Canvas::setDrawBackground), where an app's own scene shows
    if(baseControl->shouldDrawBackground() && baseControl->visible())
    {
        const tokyonight::Surface &surface=tokyonight::Canvas;
        renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface.radius,
            surface.borderWidth, surface.top, surface.bottom, surface.border, baseControl->getZIndex());
    }
    else
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//CheckBox
// The frame of a CheckBox or RadioButton: disabled first, then hovered (the
// box itself or the label of its row), then at rest.
static const tokyonight::Surface &checkSurface(controls::CheckBox *control)
{
    if(control->isDisabled())
        return tokyonight::CheckDisabled;
    if(control->isHovered() || control->isLabelHovered())
        return tokyonight::CheckHover;
    return tokyonight::CheckOff;
}

void CheckBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    // property::CheckBox, which once reported "CheckBox" too, is PropertyCheckBox
    // now (typeNameClashes() fails ControlTest on such a clash); the cast stays a
    // guard against an app class named CheckBox, which then draws nothing here.
    controls::CheckBox *control=dynamic_cast<controls::CheckBox *>(baseControl);

    if(!control)
    {
        for(size_t primitive : m_primitives)
            renderer->hidePrimitive(primitive);
        return;
    }

    // Dark box frame, lit while it or its row's label is hovered; blue
    // checkmark glyph overlaid when checked. Disabled: a faint frame and a
    // muted tick, and no hover.
    const bool disabled=control->isDisabled();

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, checkSurface(control));

    // mixed: a dash across the box's middle, in place of the tick; inherited:
    // the tick or dash in CheckInherited's colour
    const bool mixed=control->asValueEditor()->isMixed();
    const bool inherited=control->asValueEditor()->isInherited();

    if(baseControl->visible() && mixed)
    {
        const gweni::Rect r=baseControl->getRenderBounds();
        const tokyonight::Surface &dash=inherited?tokyonight::CheckInherited:tokyonight::CheckMixed;
        const int w=std::max(2, r.w/2);
        const gweni::Rect bar(r.x+(r.w-w)/2, r.y+r.h/2-1, w, 2);

        renderer->drawRoundedRect(m_primitives[1], bar, dash.radius, dash.borderWidth,
            disabled?tokyonight::Muted:dash.top, disabled?tokyonight::Muted:dash.bottom,
            disabled?tokyonight::Muted:dash.border, baseControl->getZIndex()+1);
    }
    else if(baseControl->visible() && control->isChecked())
        renderer->drawIcon(m_primitives[1], baseControl->getRenderBounds(), 0, 0,
            disabled?tokyonight::Muted:(inherited?tokyonight::CheckInherited.top:tokyonight::Blue),
            baseControl->getZIndex()+1);
    else
        renderer->hidePrimitive(m_primitives[1]);
}


///////////////////////////////////////////////////////////////////////////
//ComboBox
size_t ComboBox::Normal;
size_t ComboBox::Hover;
size_t ComboBox::Down;
size_t ComboBox::Disabled;

BorderedPrimitive ComboBox::NormalPrimitive;
BorderedPrimitive ComboBox::HoverPrimitive;
BorderedPrimitive ComboBox::DownPrimitive;
BorderedPrimitive ComboBox::DisabledPrimitive;

void ComboBox::staticInit(TexturedSkin *skin)
{
    Normal=skin->getTextureEntryId("Input.ComboBox.Normal");
    Hover=skin->getTextureEntryId("Input.ComboBox.Hover");
    Down=skin->getTextureEntryId("Input.ComboBox.Down");
    Disabled=skin->getTextureEntryId("Input.ComboBox.Disabled");

    NormalPrimitive.init(skin, Normal);
    HoverPrimitive.init(skin, Hover);
    DownPrimitive.init(skin, Down);
    DisabledPrimitive.init(skin, Disabled);

    m_staticInit=true;
}

// A combo box's look, ComboBox's and SearchComboBox's: the Button surface for
// its state (disabled, then down or open, then hovered, else normal) in
// primitives[0], and the down chevron in primitives[1], at the box's z+1 in
// the column it keeps as its right padding, ChevronInset from its right edge.
namespace
{
void paintComboBox(renderer::Base *renderer, std::vector<size_t> &primitives,
    controls::Base *box, bool downOrOpen)
{
    const tokyonight::Surface *surface;

    if(box->isDisabled())
        surface=&tokyonight::ButtonDisabled;
    else if(downOrOpen)
        surface=&tokyonight::ButtonDown;
    else if(box->isHovered())
        surface=&tokyonight::ButtonHover;
    else
        surface=&tokyonight::ButtonNormal;

    tokyonight::paintSurface(renderer, primitives.data(), box, *surface);

    if(primitives.size() < 2)
        return;

    const gweni::Rect r=box->getRenderBounds();
    const int sz=controls::ComboBox::ChevronSize;
    const gweni::Rect arrow{ r.x+r.w-sz-controls::ComboBox::ChevronInset, r.y+(r.h-sz)/2, sz, sz };

    if(box->visible())
        renderer->drawIcon(primitives[1], arrow, 1, 0, tokyonight::FgDark, box->getZIndex()+1);
    else
        renderer->hidePrimitive(primitives[1]);
}

}//namespace

void ComboBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    // As for CheckBox: property::ComboBox is PropertyComboBox now, and the cast
    // guards against another class named ComboBox.
    controls::ComboBox *control=dynamic_cast<controls::ComboBox *>(baseControl);

    if(!control)
    {
        for(size_t primitive : m_primitives)
            renderer->hidePrimitive(primitive);
        return;
    }

    paintComboBox(renderer, m_primitives, baseControl, control->isDepressed() || control->isMenuOpen());
}


///////////////////////////////////////////////////////////////////////////
//SearchComboBox
void SearchComboBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::SearchComboBox *box=static_cast<controls::SearchComboBox *>(baseControl);

    paintComboBox(renderer, m_primitives, baseControl, box->isDepressed() || box->isListOpen());
}


///////////////////////////////////////////////////////////////////////////
//SearchComboBoxRow
void SearchComboBoxRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::SearchComboBoxRow *row=static_cast<controls::internal::SearchComboBoxRow *>(baseControl);

    // MenuItem's look: nothing while idle (the slot hidden, not drawn
    // transparent, which would write depth over the menu's backdrop)
    if(row->isHighlighted() && !row->isDisabled() && baseControl->visible())
    {
        const tokyonight::Surface &surface=tokyonight::MenuHover;

        renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface.radius,
            surface.borderWidth, surface.top, surface.bottom, surface.border, baseControl->getZIndex());
    }
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(m_primitives.size() < 2)
        return;

    // in the row's right text padding, as a ComboBox's chevron is in its box's
    const gweni::Rect r=baseControl->getRenderBounds();
    const int sz=controls::SearchComboBox::CheckSize;
    const gweni::Rect check{ r.x+r.w-sz-controls::SearchComboBox::CheckInset, r.y+(r.h-sz)/2, sz, sz };

    if(row->isChecked() && baseControl->visible())
        renderer->drawIcon(m_primitives[1], check, 0, 0, row->getTextColor(), baseControl->getZIndex()+1);
    else
        renderer->hidePrimitive(m_primitives[1]);
}


///////////////////////////////////////////////////////////////////////////
//GroupBox
size_t GroupBox::Normal;
BorderedPrimitive GroupBox::NormalPrimitive;

void GroupBox::staticInit(TexturedSkin *skin)
{
    m_staticInit=true;

    Normal=skin->getTextureEntryId(name);
    NormalPrimitive.init(skin, Normal);
}

void GroupBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::GroupBox);
}



///////////////////////////////////////////////////////////////////////////
//Input
void Input::staticInit(TexturedSkin *skin)
{
    ButtonTemplate<InputButton>::staticInit(skin);
    ButtonTemplate<InputButtonUp>::staticInit(skin);
    ButtonTemplate<InputButtonDown>::staticInit(skin);

    m_staticInit=true;
}

void Input::update(renderer::Base *renderer, controls::Base *baseControl)
{}


///////////////////////////////////////////////////////////////////////////
//ListBox
size_t ListBox::Background;
size_t ListBox::Hovered;
//size_t ListBox::EvenLine;
//size_t ListBox::OddLine;
//size_t ListBox::EvenLineSelected;
//size_t ListBox::OddLineSelected;

BorderedPrimitive ListBox::BackgroundPrimitive;
BorderedPrimitive ListBox::HoveredPrimitive;

void ListBox::staticInit(TexturedSkin *skin)
{
    Background=skin->getTextureEntryId("ListBox.Background");
    Hovered=skin->getTextureEntryId("ListBox.Hovered");
//    EvenLine=skin->getTextureEntryId("ListBox.EvenLine");
//    OddLine=skin->getTextureEntryId("ListBox.OddLine");
//    EvenLineSelected=skin->getTextureEntryId("ListBox.EvenLineSelected");
//    OddLineSelected=skin->getTextureEntryId("ListBox.OddLineSelected");
    BackgroundPrimitive.init(skin, Background);
    HoveredPrimitive.init(skin, Hovered);

    m_staticInit=true;
}

void ListBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::PanelDark);
}

///////////////////////////////////////////////////////////////////////////
//VirtualList
void VirtualList::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::PanelDark);
}

///////////////////////////////////////////////////////////////////////////
//ThumbnailGrid
void ThumbnailGrid::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::PanelDark);
}

void ThumbnailPlaceholder::update(renderer::Base *renderer, controls::Base *baseControl)
{
    auto *placeholder=static_cast<controls::internal::ThumbnailPlaceholder *>(baseControl);

    if(m_primitives.empty())
        return;
    if(placeholder->visible() && placeholder->isShown())
    {
        const tokyonight::Surface &s=tokyonight::ThumbnailPlaceholder;

        renderer->drawRoundedRect(m_primitives[0], placeholder->getRenderBounds(), s.radius, s.borderWidth,
            s.top, s.bottom, s.border, placeholder->getZIndex());
    }
    else
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//ListBoxRow
size_t ListBoxRow::EvenLine;
size_t ListBoxRow::OddLine;
size_t ListBoxRow::EvenLineSelected;
size_t ListBoxRow::OddLineSelected;

BorderedPrimitive ListBoxRow::EvenLinePrimitive;
BorderedPrimitive ListBoxRow::OddLinePrimitive;
BorderedPrimitive ListBoxRow::EvenLineSelectedPrimitive;
BorderedPrimitive ListBoxRow::OddLineSelectedPrimitive;

void ListBoxRow::staticInit(TexturedSkin *skin)
{
    EvenLine=skin->getTextureEntryId("ListBox.EvenLine");
    OddLine=skin->getTextureEntryId("ListBox.OddLine");
    EvenLineSelected=skin->getTextureEntryId("ListBox.EvenLineSelected");
    OddLineSelected=skin->getTextureEntryId("ListBox.OddLineSelected");

    EvenLinePrimitive.init(skin, EvenLine);
    OddLinePrimitive.init(skin, OddLine);
    EvenLineSelectedPrimitive.init(skin, EvenLineSelected);
    OddLineSelectedPrimitive.init(skin, OddLineSelected);

    m_staticInit=true;
}

void ListBoxRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::ListBoxRow *control=static_cast<controls::ListBoxRow *>(baseControl);

    const tokyonight::Surface *surface;
    if(control->isSelected())
        surface=&tokyonight::ListItemSel;
    else if(baseControl->isHovered())
        surface=&tokyonight::ListItemHover;
    else
        surface=&tokyonight::ListItem;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, *surface);
}

///////////////////////////////////////////////////////////////////////////
//Menu
size_t Menu::RightArrow;
size_t Menu::Check;

size_t Menu::Strip;
size_t Menu::Background;
size_t Menu::BackgroundWithMargin;
size_t Menu::Hover;

BorderedPrimitive Menu::BackgroundPrimitive;

void Menu::staticInit(TexturedSkin *skin)
{
    RightArrow=skin->getTextureEntryId("Menu.RightArrow");
    Check=skin->getTextureEntryId("Menu.Check");
    Strip=skin->getTextureEntryId("Menu.Strip");
    Background=skin->getTextureEntryId("Menu.Background");
    BackgroundWithMargin=skin->getTextureEntryId("Menu.BackgroundWithMargin");
    Hover=skin->getTextureEntryId("Menu.Hover");

    BackgroundPrimitive.init(skin, Background);

    m_staticInit=true;
}

void Menu::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Menu::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Menu);
}

void Menu::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//MenuStrip
void MenuStrip::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // a strip whose surface is off (setShouldDrawBackground(false): it sits on
    // a bar that draws its own) hides its primitive
    if(!baseControl->shouldDrawBackground())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::MenuStrip);
}

///////////////////////////////////////////////////////////////////////////
//MenuItem
void MenuItem::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::MenuItem *item=static_cast<controls::MenuItem *>(baseControl);
    const bool highlighted=item->isHighlighted();

    // an idle row draws nothing: a transparent rect would still write depth over
    // the backdrop, so the slot is hidden instead (drawRoundedRect shows it)
    if(highlighted && baseControl->visible())
    {
        const tokyonight::Surface &surface=tokyonight::MenuHover;

        renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface.radius,
            surface.borderWidth, surface.top, surface.bottom, surface.border, baseControl->getZIndex());
    }
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(m_primitives.size() < 2)
        return;

    const gweni::Rect check=checkRect(item);

    if(baseControl->visible() && item->isCheckable() && item->isChecked() && check.w > 0)
        renderer->drawIcon(m_primitives[1], check, 0, 0, item->getTextColor(), baseControl->getZIndex()+1);
    else
        renderer->hidePrimitive(m_primitives[1]);
}

gweni::Rect MenuItem::checkRect(controls::MenuItem *item)
{
    if(item->onStrip())
        return gweni::Rect(0, 0, 0, 0);

    const gweni::Rect r=item->getRenderBounds();
    const int column=item->getTextPadding().left;
    const int sz=((column<r.h)?column:r.h)*6/10;

    if(sz <= 0)
        return gweni::Rect(0, 0, 0, 0);

    return gweni::Rect(r.x+(column-sz)/2, r.y+(r.h-sz)/2, sz, sz);
}

///////////////////////////////////////////////////////////////////////////
//BreadcrumbItem
// A path item's or the ellipsis's one slot: the state's fill, with
// BreadcrumbItemFocus's ring while it has the keyboard focus (and its fill
// at rest: the ring takes the fill's alpha, so it needs one).
static void paintBreadcrumbItem(renderer::Base *renderer, size_t *primitives, controls::Button *button)
{
    const bool enabled=!button->isDisabled();
    const bool focused=(KeyboardFocus == button) && enabled;
    tokyonight::Surface surface=(button->isDepressed() && enabled)?tokyonight::BreadcrumbItemDown:
        ((button->isHovered() && enabled)?tokyonight::BreadcrumbItemHover:
        (focused?tokyonight::BreadcrumbItemFocus:tokyonight::BreadcrumbItem));

    if(focused)
    {
        surface.border=tokyonight::BreadcrumbItemFocus.border;
        surface.borderWidth=tokyonight::BreadcrumbItemFocus.borderWidth;
    }
    tokyonight::paintSurface(renderer, primitives, button, surface);
}

void BreadcrumbItem::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::BreadcrumbItem *item=static_cast<controls::internal::BreadcrumbItem *>(baseControl);

    if(!item->isClickable())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    paintBreadcrumbItem(renderer, m_primitives.data(), item);
}

///////////////////////////////////////////////////////////////////////////
//BreadcrumbEllipsis
void BreadcrumbEllipsis::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    paintBreadcrumbItem(renderer, m_primitives.data(), static_cast<controls::Button *>(baseControl));
}

///////////////////////////////////////////////////////////////////////////
//BreadcrumbSeparator
void BreadcrumbSeparator::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::BreadcrumbSeparator *separator=
        static_cast<controls::internal::BreadcrumbSeparator *>(baseControl);

    if(!separator->visible() || !separator->getText().empty())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const int size=controls::internal::BreadcrumbSeparator::ChevronSize;
    // Overflow can narrow a separator to zero. Keep the fixed-size icon
    // inside this part without changing the clip of the rest of the path.
    if(bounds.w<size || bounds.h<size)
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    const gweni::Rect icon(bounds.x+(bounds.w-size)/2, bounds.y+(bounds.h-size)/2, size, size);

    // No backdrop on this part, so its icon needs only its own depth layer.
    renderer->drawIcon(m_primitives[0], icon, 1, 3, separator->getSkin()->Colors.Breadcrumb.Separator,
        baseControl->getZIndex());
}

///////////////////////////////////////////////////////////////////////////
//DropDownButton
void DropDownButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::DropDownButton *button=static_cast<controls::DropDownButton *>(baseControl);

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, buttonSurface(button));

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    // kind 1's directions: 0 down
    renderer->drawIcon(m_primitives[1], controls::DropDownButton::chevronRect(baseControl->getRenderBounds()),
        1, 0, button->getTextColor(), baseControl->getZIndex()+1);
}

///////////////////////////////////////////////////////////////////////////
//ToolBar, ToolButton, ToolBarOverflowButton
void ToolBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::ToolBar);
}

namespace
{
// A tool button's look: Down pressed (or with its menu open), On a toggle
// that is on (disabled too, as a Button's on look is, so the bar shows what
// the menu's check does), Hover hovered, else the flat rest look (disabled
// too); disabled, its text dimmed; focused, ButtonFocus's border on it.
tokyonight::Surface toolButtonSurface(controls::Button *button)
{
    tokyonight::Surface surface=tokyonight::ToolButton;
    const bool on=button->isToggle() && button->getToggleState();

    if(button->isDisabled())
    {
        if(on)
            surface=tokyonight::ToolButtonOn;
    }
    else if(button->isDepressed())
        surface=tokyonight::ToolButtonDown;
    else if(on)
        surface=tokyonight::ToolButtonOn;
    else if(button->isHovered())
        surface=tokyonight::ToolButtonHover;
    if(button->isFocussed())
        surface.border=tokyonight::ButtonFocus.border;
    return surface;
}
}

void ToolButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl,
        toolButtonSurface(static_cast<controls::Button *>(baseControl)));
}

void ToolBarOverflowButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::Button *button=static_cast<controls::Button *>(baseControl);
    const gweni::Rect r=baseControl->getRenderBounds();

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, toolButtonSurface(button));

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    // kind 1, the DropDownButton's chevron size, pointing where the menu
    // opens: direction 0 down, 3 right (a vertical bar's)
    const int sz=controls::DropDownButton::ChevronSize;
    const auto *bar=gweni_cast<controls::ToolBar>(baseControl->getParent());
    const int direction=(bar && bar->isVertical())?3:0;

    renderer->drawIcon(m_primitives[1], gweni::Rect(r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz), 1, direction,
        button->getTextColor(), baseControl->getZIndex()+1);
}

///////////////////////////////////////////////////////////////////////////
//SplitButton
void SplitButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::SplitButton *split=static_cast<controls::SplitButton *>(baseControl);
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const controls::Base *arrow=split->getArrowPart();
    const gweni::Rect divider(bounds.x+arrow->getX()-controls::SplitButton::Divider, bounds.y,
        controls::SplitButton::Divider, bounds.h);

    // The divider joins the two outlines: focused or disabled, the parts' border
    // colour (both parts draw the same one then), so the outline has no notch
    // at its top and bottom rows; otherwise its own surface.
    tokyonight::Surface surface=tokyonight::SplitButtonDivider;

    if(split->isDisabled() || split->isFocussed())
    {
        const Color border=split->isDisabled()
            ?buttonSurface(split->getMainPart(), false).border:tokyonight::ButtonFocus.border;

        surface.top=border;
        surface.bottom=border;
        surface.border=border;
    }

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface, divider);
}

///////////////////////////////////////////////////////////////////////////
//SplitButtonMain
void SplitButtonMain::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::SplitButtonMain *part=static_cast<controls::internal::SplitButtonMain *>(baseControl);
    controls::SplitButton *split=part->getSplitButton();
    const bool focused=split && split->isFocussed();

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, buttonSurface(part, focused),
        baseControl->getRenderBounds(),
        renderer::SquareTopRight|renderer::SquareBottomRight|renderer::NoBorderRight);
}

///////////////////////////////////////////////////////////////////////////
//SplitButtonArrow
void SplitButtonArrow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::SplitButtonArrow *part=static_cast<controls::internal::SplitButtonArrow *>(baseControl);
    controls::SplitButton *split=part->getSplitButton();
    const bool focused=split && split->isFocussed();
    const gweni::Rect bounds=baseControl->getRenderBounds();

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, buttonSurface(part, focused),
        bounds, renderer::SquareTopLeft|renderer::SquareBottomLeft|renderer::NoBorderLeft);

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    const int size=controls::DropDownButton::ChevronSize;
    const gweni::Rect chevron(bounds.x+(bounds.w-size)/2, bounds.y+(bounds.h-size)/2, size, size);

    // kind 1's directions: 0 down
    renderer->drawIcon(m_primitives[1], chevron, 1, 0, part->getTextColor(), baseControl->getZIndex()+1);
}

///////////////////////////////////////////////////////////////////////////
//RightArrow
void RightArrow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    // the item's text colour, so the chevron follows its hover and disabled looks
    controls::Label *item=gweni_cast<controls::Label>(baseControl->getParent());
    const gweni::Color colour=item?item->getTextColor():tokyonight::Fg;

    // kind 1's directions: 0 down, 3 right
    const gweni::Rect r=baseControl->getRenderBounds();
    const int sz=((r.w<r.h)?r.w:r.h)*6/10;
    const gweni::Rect chevron{ r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz };

    renderer->drawIcon(m_primitives[0], chevron, 1, 3, colour, baseControl->getZIndex());
}

///////////////////////////////////////////////////////////////////////////
//Panel
void OverlayPanel::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(!m_primitives.empty())
        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Panel);
}

void DrawerContent::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(!m_primitives.empty())
        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Panel);
}

void DrawerStrip::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    auto *strip=static_cast<controls::internal::DrawerStrip *>(baseControl);
    const auto &colors=baseControl->getSkin()->Colors.CollapsiblePanel;
    const tokyonight::Surface *state;
    gweni::Color glyph=colors.Chevron;

    if(strip->isDisabled())
    {
        state=&tokyonight::CollapsiblePanelHeaderDisabled;
        glyph=colors.ChevronDisabled;
    }
    else if(strip->isDepressed())
        state=&tokyonight::CollapsiblePanelHeaderDown;
    else if(strip->isHovered())
        state=&tokyonight::CollapsiblePanelHeaderHover;
    else
        state=&tokyonight::CollapsiblePanelHeader;

    tokyonight::Surface surface=*state;

    if(!strip->isDisabled() && strip->isFocussed())
    {
        surface.border=tokyonight::CollapsiblePanelHeaderFocus.border;
        surface.borderWidth=tokyonight::CollapsiblePanelHeaderFocus.borderWidth;
    }
    tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, surface);

    const gweni::Rect r=baseControl->getRenderBounds();

    if(baseControl->visible() && r.w > 0 && r.h > 0)
    {
        gweni::Rect chevron=strip->getChevronRect();

        chevron.x+=r.x;
        chevron.y+=r.y;
        renderer->drawIcon(m_primitives[1], chevron, 1, strip->getChevronDirection(), glyph,
            baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

size_t Panel::Normal;
size_t Panel::Bright;
size_t Panel::Dark;
size_t Panel::Highlight;

BorderedPrimitive Panel::NormalPrimitive;

void Panel::staticInit(TexturedSkin *skin)
{
    Normal=skin->getTextureEntryId("Panel.Normal");
    Bright=skin->getTextureEntryId("Panel.Bright");
    Dark=skin->getTextureEntryId("Panel.Dark");
    Highlight=skin->getTextureEntryId("Panel.Highlight");

    m_staticInit=true;
}

void Panel::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Panel::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Panel);
}

void Panel::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
// Simple container/panel renderers: each draws one SDF rounded surface.
#define GWENI_SIMPLE_PANEL(Class, surface)                                     \
size_t Class::Background;                                                       \
BorderedPrimitive Class::BackgroundPrimitive;                                   \
void Class::staticInit(TexturedSkin *skin)                                      \
{                                                                              \
    m_staticInit=true;                                                         \
}                                                                              \
void Class::update(renderer::Base *renderer, controls::Base *baseControl)      \
{                                                                              \
    if(m_primitives.empty())                                                   \
        return;                                                                \
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface); \
}

GWENI_SIMPLE_PANEL(PageControl, tokyonight::Panel)
GWENI_SIMPLE_PANEL(CollapsibleList, tokyonight::CategoryList)
GWENI_SIMPLE_PANEL(CategoryInner, tokyonight::CategoryInner)
#undef GWENI_SIMPLE_PANEL

// A TabControl's page frame; none while its control asks for no background
// (a DockSpace group of one frameless panel).
size_t TabControlInner::Background;
BorderedPrimitive TabControlInner::BackgroundPrimitive;
void TabControlInner::staticInit(TexturedSkin * /*skin*/)
{
    m_staticInit=true;
}

void TabControlInner::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;
    if(!baseControl->shouldDrawBackground())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::TabControl);
    // shown again once its background is asked for
    if(baseControl->getStateChange() & controls::StateChange_Background)
        renderer->showPrimitive(baseControl->visible()?4:0, m_primitives[0]);
}


///////////////////////////////////////////////////////////////////////////
//ProgressBar
size_t ProgressBar::Back;
size_t ProgressBar::Front;

BorderedPrimitive ProgressBar::BackgroundPrimitive;
BorderedPrimitive ProgressBar::FrontPrimitive;

void ProgressBar::staticInit(TexturedSkin *skin)
{
    Back=skin->getTextureEntryId("ProgressBar.Back");
    Front=skin->getTextureEntryId("ProgressBar.Front");

    BackgroundPrimitive.init(skin, Back);
    FrontPrimitive.init(skin, Front);

    m_staticInit=true;
}

void ProgressBar::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void ProgressBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::ProgressBar *progress=static_cast<controls::ProgressBar *>(baseControl);
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const int zIndex=baseControl->getZIndex();
    const bool visible=baseControl->visible();

    if(visible)
    {
        const tokyonight::Surface &back=tokyonight::ProgressBack;
        renderer->drawRoundedRect(m_primitives[0], bounds, back.radius, back.borderWidth,
            back.top, back.bottom, back.border, zIndex);

        gweni::Rect front=bounds;

        if(progress->isIndeterminate())
        {
            // the moving segment, already cut to the track: the bar's own
            // render() is clipped by its parent's region, not its own
            front=progress->indeterminateSegment(bounds);
        }
        else
        {
            float p=progress->getProgress();
            p=(p < 0.0f) ? 0.0f : (p > 1.0f ? 1.0f : p);

            if(progress->isHorizontal())
                front.w=(int)(bounds.w*p);
            else
            {
                // a vertical bar fills from the bottom up
                front.h=(int)(bounds.h*p);
                front.y=bounds.y+bounds.h-front.h;
            }
        }

        // +1, over the track (depthLayers() reserves it)
        const tokyonight::Surface &fr=tokyonight::ProgressFront;
        renderer->drawRoundedRect(m_primitives[1], front, fr.radius, fr.borderWidth,
            fr.top, fr.bottom, fr.border, zIndex+1);
    }

    if((baseControl->getStateChange()&controls::StateChange_Visibility) ||
        (baseControl->getStateChange()&controls::StateChange_Created))
    {
        renderer->showPrimitive(visible?4:0, m_primitives[0]);
        renderer->showPrimitive(visible?4:0, m_primitives[1]);
    }
}

void ProgressBar::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//CodeEditor
// A blink or a caret move (StateChange_Caret alone) rewrites the caret's slot
// alone; the field is painted again on any other change. The caret's rect is
// worked out from the editor's last layout every time, so a slot whose bytes
// stay the same is not written.
void CodeEditor::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::CodeEditor *editor=static_cast<controls::CodeEditor *>(baseControl);

    if(editor->getStateChange() != controls::StateChange_Caret)
    {
        // plain (a form field): the text field's look
        const tokyonight::Surface &surface=editor->isPlain()
            ?(editor->isDisabled()?tokyonight::TextBoxDisabled
                :editor->isFocussed()?tokyonight::TextBoxFocus:tokyonight::TextBox)
            :(editor->isFocussed()?tokyonight::CodeEditorFocus:tokyonight::CodeEditor);

        tokyonight::paintSurface(renderer, m_primitives.data(), editor, surface);
    }

    const Rect caret=editor->getCaretBounds();
    const Rect &bounds=editor->getRenderBounds();

    if(!editor->visible() || !editor->isFocussed() || !editor->isCaretVisible() || caret.w <= 0 || caret.h <= 0)
    {
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    renderer->setDrawColor(editor->getSkin()->Colors.Label.Default);
    renderer->drawFilledRect(m_primitives[1], Rect(bounds.x+caret.x, bounds.y+caret.y, caret.w, caret.h),
        editor->getOverlayZIndex());
}

///////////////////////////////////////////////////////////////////////////
//LogView
void LogView::update(renderer::Base *renderer, controls::Base *baseControl)
{
    const tokyonight::Surface &surface=baseControl->isFocussed()?tokyonight::LogViewFocus:tokyonight::LogView;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface);
}

///////////////////////////////////////////////////////////////////////////
//LogViewRow
// A slot per highlight rect, one at least: an unselected row's is hidden, not
// drawn transparent, which would still write depth over the field behind
// it; the slots past the rects are given back.
void LogViewRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::LogViewRow *row=static_cast<controls::internal::LogViewRow *>(baseControl);
    const tokyonight::Surface &selection=tokyonight::LogViewSelection;

    m_rects.clear();
    if(row->visible())
        row->getSelectionRects(m_rects);

    while(m_primitives.size() > std::max<size_t>(1, m_rects.size()))
    {
        renderer->releasePrimitive(m_primitives.back());
        m_primitives.pop_back();
    }
    while(m_primitives.size() < m_rects.size())
    {
        size_t id;

        renderer->generatePrimitive(id);
        m_primitives.push_back(id);
    }

    const Rect &bounds=row->getRenderBounds();

    for(size_t i=0; i < m_rects.size(); ++i)
    {
        const Rect &local=m_rects[i];

        renderer->drawRoundedRect(m_primitives[i], Rect(bounds.x+local.x, bounds.y+local.y, local.w, local.h),
            selection.radius, selection.borderWidth, selection.top, selection.bottom, selection.border,
            row->getTextZIndex());
    }
    if(m_rects.empty())
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//LogViewChevron
// kind 1's directions: 0 down, 3 right; the chevron a square of 6/10 of the
// smaller side, centred, as a menu item's.
void LogViewChevron::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    controls::internal::LogViewChevron *chevron=static_cast<controls::internal::LogViewChevron *>(baseControl);
    const gweni::Rect r=baseControl->getRenderBounds();
    const int sz=((r.w < r.h)?r.w:r.h)*6/10;
    const gweni::Rect icon{r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz};

    renderer->drawIcon(m_primitives[0], icon, 1, chevron->isExpanded()?0:3, chevron->getColor(),
        baseControl->getZIndex());
}

///////////////////////////////////////////////////////////////////////////
//CodeGutter
void CodeGutter::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::CodeGutter);
}

///////////////////////////////////////////////////////////////////////////
//Terminal, TerminalRow
static void resizePlotPrimitives(renderer::Base *renderer, std::vector<size_t> &primitives, size_t count);

void Terminal::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 3)
        return;

    const auto *terminal=static_cast<const controls::Terminal *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();
    const bool all=m_drawnOpacity.moved(renderer) || (sc&(controls::StateChange_Created
        |controls::StateChange_Visibility|controls::StateChange_Geometry)) != 0;
    const Rect bounds=baseControl->getRenderBounds();
    const bool visible=baseControl->visible() && bounds.w > 0 && bounds.h > 0;

    // [0] the background
    if(!visible)
    {
        if(all || m_backgroundValid)
            renderer->hidePrimitive(m_primitives[0]);
        m_backgroundValid=false;
    }
    else
    {
        const Color color=terminal->getDefaultBackground();
        const int z=baseControl->getZIndex();

        if(all || !m_backgroundValid || !(m_backgroundRect == bounds) || !(m_backgroundColor == color)
            || m_backgroundZ != z)
        {
            renderer->drawRoundedRect(m_primitives[0], bounds, 0.0f, 0.0f, color, color, color, z);
            m_backgroundValid=true;
            m_backgroundRect=bounds;
            m_backgroundColor=color;
            m_backgroundZ=z;
        }
    }

    // [1] the cursor and its glyph, in front of every row
    const controls::TerminalCursorLook &look=terminal->getCursorLook();
    const bool shown=visible && look.shown;
    const int z=baseControl->getOverlayZIndex();
    const gweni::Point origin(bounds.x, bounds.y);

    if(m_glyphText == NoText)
        renderer->generateTextPrimitive(m_glyphText);

    if(!shown)
    {
        if(all || m_cursorValid)
            renderer->hidePrimitive(m_primitives[1]);
        if(all || m_glyphShown)
            renderer->hideText(m_glyphText);
        if(all || m_underlineShown)
            renderer->hidePrimitive(m_primitives[2]);
        m_cursorValid=false;
        m_glyphShown=false;
        m_underlineShown=false;
        return;
    }
    if(!all && m_cursorValid && m_cursor == look && m_cursorOrigin.x == origin.x && m_cursorOrigin.y == origin.y
        && m_cursorZ == z)
        return;

    const Rect rect(origin.x+look.rect.x, origin.y+look.rect.y, look.rect.w, look.rect.h);

    if(look.outline)
        renderer->drawRoundedRect(m_primitives[1], rect, 0.0f, 1.0f, look.fill, look.fill, look.border, z);
    else
        renderer->drawRoundedRect(m_primitives[1], rect, 0.0f, 0.0f, look.fill, look.fill, look.fill, z);

    if(look.glyph.empty())
    {
        if(all || m_glyphShown)
            renderer->hideText(m_glyphText);
        m_glyphShown=false;
    }
    else
    {
        renderer->setDrawColor(look.glyphColor);
        renderer->renderText(m_glyphText, terminal->faceFont(look.face), gweni::Point(rect.x, rect.y), z,
            look.glyph);
        renderer->showText(m_glyphText);
        m_glyphShown=true;
    }

    // [2] a composition's underline, along its bottom, in front of its glyphs
    if(look.composing)
    {
        renderer->drawIcon(m_primitives[2], gweni::Rect(rect.x, rect.y+rect.h-2, rect.w, 2), 6, 0, look.glyphColor,
            z+1);
        m_underlineShown=true;
    }
    else if(all || m_underlineShown)
    {
        renderer->hidePrimitive(m_primitives[2]);
        m_underlineShown=false;
    }
    m_cursorValid=true;
    m_cursor=look;
    m_cursorOrigin=origin;
    m_cursorZ=z;
}

void Terminal::remove(renderer::Base *renderer, controls::Base *)
{
    if(m_glyphText != NoText)
        renderer->releaseTextPrimitive(m_glyphText);
    m_glyphText=NoText;
    releasePrimitives(renderer);
}

namespace
{

// How many columns before `column` a text run must start for its origin to be
// a whole device pixel (rowX the row's x in its parent, as the renderer offsets
// it): 0 when it already is, or when none of the 7 before it is (a scale such
// as 1.1, where only a rounding of each glyph against the grid would agree).
// The columns added are blanks, so they may lie left of the first column.
int wholePixelLead(renderer::Base *renderer, int rowX, controls::Terminal *terminal, int column)
{
    const float scale=renderer->scale();
    const int origin=renderer->getRenderOffset().x+rowX;

    for(int lead=0; lead <= 7; ++lead)
    {
        const float x=static_cast<float>(origin+terminal->columnX(column-lead))*scale;

        if(x == std::floor(x))
            return lead;
    }
    return 0;
}

}//namespace

void TerminalRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    auto *row=static_cast<controls::internal::TerminalRow *>(baseControl);
    controls::Terminal *terminal=row->getTerminal();
    const unsigned int sc=baseControl->getStateChange();
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;

    if(!baseControl->visible() || !terminal)
    {
        for(size_t i=0; i < m_texts.size(); ++i)
        {
            if(all || m_runs[i].shown)
                renderer->hideText(m_texts[i]);
            m_runs[i].shown=false;
        }
        for(size_t i=0; i < m_drawn.size(); ++i)
        {
            if(all || m_drawn[i].valid)
                renderer->hidePrimitive(m_primitives[i]);
            m_drawn[i].valid=false;
        }
        for(size_t i=0; i < m_rulesDrawn.size(); ++i)
        {
            if(all || m_rulesDrawn[i].valid)
                renderer->hidePrimitive(m_rulePrimitives[i]);
            m_rulesDrawn[i].valid=false;
        }
        if(m_selectionPrimitive != NoPrimitive && (all || m_selectionDrawn.valid))
            renderer->hidePrimitive(m_selectionPrimitive);
        m_selectionDrawn.valid=false;
        return;
    }

    const std::vector<controls::TerminalTextRun> &runs=row->getTextRuns();
    const std::vector<controls::TerminalBackground> &backgrounds=row->getBackgrounds();
    const std::vector<controls::TerminalRule> &rules=row->getRules();
    const Rect &bounds=baseControl->getRenderBounds();
    const int z=baseControl->getZIndex();
    const Color foreground=terminal->getDefaultForeground();

    // a run per face run: the ones past them given back, new ones taken
    while(m_texts.size() > runs.size())
    {
        renderer->releaseTextPrimitive(m_texts.back());
        m_texts.pop_back();
        m_runs.pop_back();
    }
    while(m_texts.size() < runs.size())
    {
        size_t id;

        renderer->generateTextPrimitive(id);
        m_texts.push_back(id);
        m_runs.emplace_back();
    }

    for(size_t i=0; i < runs.size(); ++i)
    {
        const controls::TerminalTextRun &want=runs[i];
        Run &run=m_runs[i];
        const gweni::Font font=terminal->faceFont(want.face);
        // A run's glyphs are placed at its origin, snapped, plus each pen
        // scaled and rounded on its own, while a background or the selection
        // snaps its cell's edges: the two agree on every cell only when the
        // origin is a whole device pixel. At a scale like 1.25 or 1.5 the run
        // starts that many blank columns to its left (at most 7, none where
        // no column is whole), so its glyphs land on the cells the rects do.
        const int lead=wholePixelLead(renderer, bounds.x, terminal, want.column);
        const gweni::Point pos(bounds.x+terminal->columnX(want.column-lead), bounds.y);
        gweni::String text=want.text;
        std::vector<renderer::ColorSpan> spans=want.spans;

        if(lead > 0)
        {
            text.insert(0, static_cast<size_t>(lead), ' ');
            for(renderer::ColorSpan &span : spans)
            {
                span.begin+=static_cast<size_t>(lead);
                span.end+=static_cast<size_t>(lead);
            }
        }

        if(all || !run.valid || run.text != text || run.font != font || run.spans != spans
            || !(run.color == foreground) || run.pos.x != pos.x || run.pos.y != pos.y || run.zIndex != z+2)
        {
            renderer->setDrawColor(foreground);
            renderer->renderText(m_texts[i], font, pos, z+2, text, spans);
            run.text=text;
            run.font=font;
            run.spans=spans;
            run.color=foreground;
            run.pos=pos;
            run.zIndex=z+2;
        }
        if(all || !run.valid || !run.shown)
        {
            renderer->showText(m_texts[i]);
            run.shown=true;
        }
        run.valid=true;
    }

    resizePlotPrimitives(renderer, m_primitives, backgrounds.size());
    m_drawn.resize(backgrounds.size());

    for(size_t i=0; i < backgrounds.size(); ++i)
    {
        const controls::TerminalBackground &want=backgrounds[i];
        Drawn &drawn=m_drawn[i];
        const int x=terminal->columnX(want.column);
        const gweni::Rect rect(bounds.x+x, bounds.y, terminal->columnX(want.column+want.columns)-x, bounds.h);

        if(!all && drawn.valid && drawn.rect == rect && drawn.color == want.color && drawn.zIndex == z)
            continue;

        renderer->drawRoundedRect(m_primitives[i], rect, 0.0f, 0.0f, want.color, want.color, want.color, z);
        drawn.valid=true;
        drawn.rect=rect;
        drawn.color=want.color;
        drawn.zIndex=z;
    }

    // the rules' lines: a rule runs through the middle of its two-unit rect,
    // an underline one unit under the baseline (a double one's second two
    // under it), a strikethrough a third of the ascender above it, an
    // overline along the row's top
    struct Want
    {
        gweni::Rect rect;
        Color color;
    };
    std::vector<Want> wants;

    if(!rules.empty())
    {
        const int ascender=renderer->fontMetrics(terminal->faceFont(controls::TerminalFace::Regular)).ascender;
        const int baseline=bounds.y+ascender;

        for(const controls::TerminalRule &rule : rules)
        {
            const int x=bounds.x+terminal->columnX(rule.column);
            const int w=bounds.x+terminal->columnX(rule.column+rule.columns)-x;

            switch(rule.kind)
            {
            case controls::TerminalRule::Kind::Underline:
                wants.push_back({gweni::Rect(x, baseline, w, 2), rule.color});
                break;
            case controls::TerminalRule::Kind::DoubleUnderline:
                wants.push_back({gweni::Rect(x, baseline, w, 2), rule.color});
                wants.push_back({gweni::Rect(x, baseline+2, w, 2), rule.color});
                break;
            case controls::TerminalRule::Kind::Strikethrough:
                wants.push_back({gweni::Rect(x, baseline-std::max(1, (ascender+1)/3)-1, w, 2), rule.color});
                break;
            case controls::TerminalRule::Kind::Overline:
                wants.push_back({gweni::Rect(x, bounds.y-1, w, 2), rule.color});
                break;
            }
        }
    }

    resizePlotPrimitives(renderer, m_rulePrimitives, wants.size());
    m_rulesDrawn.resize(wants.size());

    for(size_t i=0; i < wants.size(); ++i)
    {
        Drawn &drawn=m_rulesDrawn[i];

        if(!all && drawn.valid && drawn.rect == wants[i].rect && drawn.color == wants[i].color
            && drawn.zIndex == z+3)
            continue;

        renderer->drawIcon(m_rulePrimitives[i], wants[i].rect, 6, 0, wants[i].color, z+3);
        drawn.valid=true;
        drawn.rect=wants[i].rect;
        drawn.color=wants[i].color;
        drawn.zIndex=z+3;
    }

    // the selection's columns, one rect at z+1: over the backgrounds, behind
    // the glyphs
    const int selectionBegin=row->getSelectionBegin();
    const int selectionEnd=row->getSelectionEnd();

    if(selectionEnd > selectionBegin)
    {
        const int x=terminal->columnX(selectionBegin);
        const gweni::Rect rect(bounds.x+x, bounds.y, terminal->columnX(selectionEnd)-x, bounds.h);
        const Color color=terminal->getPalette().selection;

        if(m_selectionPrimitive == NoPrimitive)
            renderer->generatePrimitive(m_selectionPrimitive);
        if(all || !m_selectionDrawn.valid || !(m_selectionDrawn.rect == rect) || !(m_selectionDrawn.color == color)
            || m_selectionDrawn.zIndex != z+1)
        {
            renderer->drawRoundedRect(m_selectionPrimitive, rect, 0.0f, 0.0f, color, color, color, z+1);
            m_selectionDrawn.valid=true;
            m_selectionDrawn.rect=rect;
            m_selectionDrawn.color=color;
            m_selectionDrawn.zIndex=z+1;
        }
    }
    else if(m_selectionPrimitive != NoPrimitive && (all || m_selectionDrawn.valid))
    {
        renderer->hidePrimitive(m_selectionPrimitive);
        m_selectionDrawn.valid=false;
    }
}

void TerminalRow::remove(renderer::Base *renderer, controls::Base *)
{
    if(m_selectionPrimitive != NoPrimitive)
        renderer->releasePrimitive(m_selectionPrimitive);
    m_selectionPrimitive=NoPrimitive;
    m_selectionDrawn=Drawn();
    for(size_t id:m_rulePrimitives)
        renderer->releasePrimitive(id);
    m_rulePrimitives.clear();
    m_rulesDrawn.clear();
    for(size_t id:m_texts)
        renderer->releaseTextPrimitive(id);
    m_texts.clear();
    m_runs.clear();
    m_drawn.clear();
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//CodeLine
// The line background is drawn only on the current line and a diff row, and
// the selection only where the line has one: an idle row's slots are hidden,
// not drawn transparent, which would still write depth over the field behind
// them.
void CodeLine::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::CodeLine *line=static_cast<controls::CodeLine *>(baseControl);
    const tokyonight::Surface *background=nullptr;

    if(line->isCurrentLine())
        background=&tokyonight::CodeCurrentLine;
    else
    {
        switch(line->getDiffKind())
        {
        case controls::CodeLine::DiffKind::Added:
            background=&tokyonight::DiffAdded;
            break;
        case controls::CodeLine::DiffKind::Removed:
            background=&tokyonight::DiffRemoved;
            break;
        case controls::CodeLine::DiffKind::Hunk:
            background=&tokyonight::DiffHunk;
            break;
        case controls::CodeLine::DiffKind::None:
            break;
        }
    }

    if(line->visible() && background)
        renderer->drawRoundedRect(m_primitives[0], line->getRenderBounds(), background->radius,
            background->borderWidth, background->top, background->bottom, background->border, line->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);

    const tokyonight::Surface &selection=tokyonight::CodeSelection;

    m_rects.clear();
    if(line->visible())
        line->getSelectionRects(m_rects);

    // a slot per rect, two at least: the ones past them given back
    while(m_primitives.size() > std::max<size_t>(2, 1+m_rects.size()))
    {
        renderer->releasePrimitive(m_primitives.back());
        m_primitives.pop_back();
    }
    while(m_primitives.size() < 1+m_rects.size())
    {
        size_t id;

        renderer->generatePrimitive(id);
        m_primitives.push_back(id);
    }

    const Rect &bounds=line->getRenderBounds();

    for(size_t i=0; i < m_rects.size(); ++i)
    {
        const Rect &local=m_rects[i];

        renderer->drawRoundedRect(m_primitives[1+i], Rect(bounds.x+local.x, bounds.y+local.y, local.w, local.h),
            selection.radius, selection.borderWidth, selection.top, selection.bottom, selection.border,
            line->getTextZIndex());
    }
    if(m_rects.empty())
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//HexViewRow
// Every piece of the row's marks, drawn from the view's cell arithmetic at the
// row's place; an absent one hidden (a transparent rect would still write
// depth). The slots of a piece whose rect and look stay are rewritten with the
// same bytes, which the renderer's per-slot diff does not upload.
void HexViewRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2*SlotsPerColumn)
        return;

    auto *row=static_cast<controls::HexViewRow *>(baseControl);
    controls::HexView *view=row->getView();
    const controls::HexRowMarks &marks=row->getMarks();
    const bool shown=row->visible() && view;
    const Rect &bounds=row->getRenderBounds();
    const int z=row->getZIndex();
    static const tokyonight::Surface *const highlights[4]={&tokyonight::HexViewHighlight0,
        &tokyonight::HexViewHighlight1, &tokyonight::HexViewHighlight2, &tokyonight::HexViewHighlight3};

    for(size_t c=0; c < 2; ++c)
    {
        const auto column=(c == 0)?controls::HexView::Column::Hex:controls::HexView::Column::Ascii;
        size_t *ids=m_primitives.data()+c*SlotsPerColumn;
        const auto draw=[&](size_t id, int x, int width, const tokyonight::Surface &surface, int depth)
            {
                renderer->drawRoundedRect(id, Rect(bounds.x+x, bounds.y, width, bounds.h), surface.radius,
                    surface.borderWidth, surface.top, surface.bottom, surface.border, z+depth);
            };
        int x=0;
        int width=0;

        // [0] the cursor
        if(shown && marks.cursor >= 0)
        {
            view->cursorSpan(static_cast<size_t>(marks.cursor), column,
                marks.pendingNibble && !marks.cursorInAscii, x, width);
            draw(ids[0], x, width, tokyonight::HexViewCursor, 3);
        }
        else
            renderer->hidePrimitive(ids[0]);

        // [1] the hovered byte
        if(shown && marks.hover >= 0)
        {
            view->byteSpan(static_cast<size_t>(marks.hover), static_cast<size_t>(marks.hover)+1, column, x, width);
            draw(ids[1], x, width, tokyonight::HexViewHover, 2);
        }
        else
            renderer->hidePrimitive(ids[1]);

        // [2] the selection, past the cursor's byte alone
        if(shown && marks.selectionEnd > marks.selectionBegin)
        {
            view->byteSpan(marks.selectionBegin, marks.selectionEnd, column, x, width);
            draw(ids[2], x, width, tokyonight::HexViewSelection, 1);
        }
        else
            renderer->hidePrimitive(ids[2]);

        // [3..] the highlights
        for(size_t i=0; i < controls::HexRowMarks::MaxHighlights; ++i)
        {
            if(shown && i < marks.highlightCount)
            {
                const controls::HexRowMarks::Piece &piece=marks.highlights[i];

                view->byteSpan(piece.begin, piece.end, column, x, width);
                draw(ids[3+i], x, width, *highlights[piece.surface%4], 0);
            }
            else
                renderer->hidePrimitive(ids[3+i]);
        }
    }
}

///////////////////////////////////////////////////////////////////////////
//Selectable
void Selectable::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::Selectable *row=static_cast<controls::Selectable *>(baseControl);
    const tokyonight::Surface *surface=nullptr;

    if(row->isDisabled())
    {
        if(row->isSelected())
            surface=&tokyonight::SelectableSelectedDisabled;
    }
    else if(row->isDepressed())
        surface=&tokyonight::SelectableDown;
    else if(row->isSelected())
        surface=row->isHovered()?&tokyonight::SelectableSelectedHover:&tokyonight::SelectableSelected;
    else if(row->isHovered())
        surface=&tokyonight::SelectableHover;

    // an idle row draws nothing: a transparent rect would still write depth over
    // what lies behind it, so the slot is hidden instead (drawRoundedRect shows it)
    if(surface && baseControl->visible())
        renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface->radius,
            surface->borderWidth, surface->top, surface->bottom, surface->border, baseControl->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//NavigationRail / NavigationItem
void NavigationRail::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;
    const auto &surface=tokyonight::NavigationRail;
    const bool same=m_surfaceCurrent && m_surface.top == surface.top && m_surface.bottom == surface.bottom
        && m_surface.border == surface.border && m_surface.radius == surface.radius
        && m_surface.borderWidth == surface.borderWidth;
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    if(same && !levelsMoved && !(baseControl->getStateChange()
        &(controls::StateChange_Created|controls::StateChange_Geometry|controls::StateChange_Visibility)))
        return;
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface);
    m_surface=surface;
    m_surfaceCurrent=true;
}

void NavigationItem::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;
    auto *item=static_cast<controls::NavigationItem *>(baseControl);
    const tokyonight::Surface *surface=nullptr;
    const bool focused=item->isNavigationFocused();
    if(item->isDisabled())
    {
        if(item->isSelected())
            surface=&tokyonight::NavItemSelectedDisabled;
    }
    else if(item->isSelected())
        surface=focused?(item->isHovered()?&tokyonight::NavItemSelectedFocusHover:&tokyonight::NavItemSelectedFocus):
            (item->isHovered()?&tokyonight::NavItemSelectedHover:&tokyonight::NavItemSelected);
    else if(item->isDepressed())
        surface=&tokyonight::NavItemDown;
    else if(focused)
        surface=item->isHovered()?&tokyonight::NavItemFocusHover:&tokyonight::NavItemFocus;
    else if(item->isHovered())
        surface=&tokyonight::NavItemHover;

    if(surface && item->visible())
    {
        const uint8_t edges=item->isSelected()?
            renderer::SquareTopLeft|renderer::SquareBottomLeft
                |renderer::NoBorderTop|renderer::NoBorderRight|renderer::NoBorderBottom:0;
        tokyonight::paintSurface(renderer, m_primitives.data(), item, *surface, item->getRenderBounds(), edges);
    }
    else
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//SegmentedButton
void SegmentedButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 3)
        return;

    controls::SegmentedButton *segment=static_cast<controls::SegmentedButton *>(baseControl);
    controls::SegmentedButtons *row=segment->getSegmentedButtons();
    const bool disabled=segment->isDisabled();
    const bool selected=segment->isSelected();
    const tokyonight::Surface *surface=&tokyonight::Segment;

    if(disabled)
        surface=selected?&tokyonight::SegmentOnDisabled:&tokyonight::SegmentDisabled;
    else if(segment->isDepressed())
        surface=&tokyonight::SegmentDown;
    else if(selected && segment->isHovered())
        surface=&tokyonight::SegmentOnHover;
    else if(selected)
        surface=(row && row->asValueEditor()->isInherited())?&tokyonight::SegmentInherited:&tokyonight::SegmentOn;
    else if(segment->isHovered())
        surface=&tokyonight::SegmentHover;

    const int index=row?row->indexOf(segment):0;
    const int last=row?row->segmentCount()-1:0;
    gweni::Rect rect=baseControl->getRenderBounds();
    uint8_t edges=0;

    // a disabled segment keeps the focus it had, without its look
    const bool focused=segment->isFocussed() && !disabled;
    tokyonight::Surface look=*surface;

    if(focused)
        look.border=tokyonight::SegmentFocus.border;

    // the left neighbour draws the shared column; the segment starts a Joint
    // past it, with no border on its left side (in a column the neighbour
    // above draws the shared row, the segment a Joint below it with no top
    // border)
    const bool column=row && row->isVertical();

    if(index > 0)
    {
        if(column)
        {
            edges|=renderer::SquareTopLeft|renderer::SquareTopRight|renderer::NoBorderTop;
            rect.y+=controls::SegmentedButtons::Joint;
            rect.h-=controls::SegmentedButtons::Joint;
        }
        else
        {
            edges|=renderer::SquareTopLeft|renderer::SquareBottomLeft|renderer::NoBorderLeft;
            rect.x+=controls::SegmentedButtons::Joint;
            rect.w-=controls::SegmentedButtons::Joint;
        }
    }
    if(index < last)
        edges|=column?(renderer::SquareBottomLeft|renderer::SquareBottomRight):
            (renderer::SquareTopRight|renderer::SquareBottomRight);

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, look, rect, edges);

    // Focused after the first, its left side is the neighbour's border column
    // painted over in the focus colour: a rect of no width at the column's
    // right edge reaching over it by the border's width, so it covers exactly
    // the device pixels the neighbour's border has, at any scale (a 1-unit
    // joint is 1 or 2 px at 1.5, by where it lands, and the border always 2).
    // In a column it is the top side: a rect of no height reaching up.
    if(baseControl->visible() && focused && (index > 0))
    {
        const uint8_t square=renderer::SquareTopLeft|renderer::SquareTopRight|renderer::SquareBottomLeft|
            renderer::SquareBottomRight;

        renderer->drawRoundedRect(m_primitives[2],
            column?gweni::Rect(rect.x, rect.y, rect.w, 0):gweni::Rect(rect.x, rect.y, 0, rect.h), 0.0f, 0.0f,
            look.border, look.border, look.border, baseControl->getZIndex(),
            square|(column?renderer::NoBorderTop:renderer::NoBorderLeft), look.borderWidth);
        renderer->showPrimitive(4, m_primitives[2]);
    }
    else
        renderer->hidePrimitive(m_primitives[2]);

    if(baseControl->visible() && selected && segment->hasCheckRoom())
    {
        const gweni::Rect &bounds=baseControl->getRenderBounds();
        const gweni::Rect &check=segment->getCheckRect();
        const auto &colors=baseControl->getSkin()->Colors.SegmentedButton;

        renderer->drawIcon(m_primitives[1], gweni::Rect(bounds.x+check.x, bounds.y+check.y, check.w, check.h), 0,
            0, disabled?colors.Disabled:colors.Check, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//StepperStep
void StepperStep::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    ControlRegister<StepperStep>::generate(renderer, baseControl);

    if(!m_hasText)
    {
        renderer->generateTextPrimitive(m_textId);
        m_hasText=true;
        m_textShown=true;
    }
}

void StepperStep::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2 || !m_hasText)
        return;

    controls::StepperStep *step=static_cast<controls::StepperStep *>(baseControl);
    const controls::StepLook look=step->getLook();
    const bool clickable=step->getMouseInputEnabled() && !step->isDisabled();
    const bool hovered=clickable && (step->isHovered() || step->isDepressed());
    const tokyonight::Surface *surface=&tokyonight::StepperIndicator;

    switch(look)
    {
    case controls::StepLook::Current:
        surface=hovered?&tokyonight::StepperIndicatorCurrentHover:&tokyonight::StepperIndicatorCurrent;
        break;
    case controls::StepLook::Done:
        surface=hovered?&tokyonight::StepperIndicatorDoneHover:&tokyonight::StepperIndicatorDone;
        break;
    case controls::StepLook::Error:
        surface=hovered?&tokyonight::StepperIndicatorErrorHover:&tokyonight::StepperIndicatorError;
        break;
    case controls::StepLook::Disabled:
        surface=&tokyonight::StepperIndicatorDisabled;
        break;
    default:
        surface=hovered?&tokyonight::StepperIndicatorHover:&tokyonight::StepperIndicator;
        break;
    }

    const Rect &bounds=step->getRenderBounds();
    const Rect indicator=step->getIndicatorRect();
    const Rect circle(bounds.x+indicator.x, bounds.y+indicator.y, indicator.w, indicator.h);
    tokyonight::Surface circleSurface=*surface;

    if(clickable && step->isFocussed())
    {
        circleSurface.border=tokyonight::StepperIndicatorFocus.border;
        circleSurface.borderWidth=tokyonight::StepperIndicatorFocus.borderWidth;
    }
    circleSurface.radius=std::min(circleSurface.radius, 0.5f*float(std::min(circle.w, circle.h)));
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, circleSurface, circle);

    const bool visible=baseControl->visible();
    // a disabled step's number muted as its title is
    const gweni::Color &color=(look == controls::StepLook::Disabled)?
        step->getSkin()->Colors.Stepper.TitleDisabled:step->getSkin()->Colors.Stepper.Number;
    const int z=baseControl->getZIndex()+1;

    if(visible && (look == controls::StepLook::Done))
    {
        // the check in the middle half of the circle
        const int inset=circle.w/4;

        renderer->drawIcon(m_primitives[1], Rect(circle.x+inset, circle.y+inset, circle.w-2*inset,
            circle.h-2*inset), 0, 0, color, z);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);

    const bool textShown=visible && (look != controls::StepLook::Done);

    if(textShown)
    {
        renderer->setDrawColor(color);
        renderer->renderText(m_textId, step->getFont(), step->indicatorTextOrigin(), z, step->getIndicatorText());
    }
    const unsigned int stateChange=baseControl->getStateChange();

    if((textShown != m_textShown) || (stateChange & controls::StateChange_Visibility)
        || (stateChange & controls::StateChange_Created))
    {
        if(textShown)
            renderer->showText(m_textId);
        else
            renderer->hideText(m_textId);
        m_textShown=textShown;
    }
}

void StepperStep::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    ControlRegister<StepperStep>::remove(renderer, baseControl);

    if(m_hasText)
    {
        renderer->releaseTextPrimitive(m_textId);
        m_hasText=false;
    }
}

///////////////////////////////////////////////////////////////////////////
//StepperConnector
void StepperConnector::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::StepperConnector *connector=static_cast<controls::StepperConnector *>(baseControl);
    const Rect &bounds=connector->getRenderBounds();
    const tokyonight::Surface &surface=connector->isDone()?tokyonight::StepperConnectorDone:
        tokyonight::StepperConnector;

    if(connector->visible() && (bounds.w > 0) && (bounds.h > 0))
        renderer->drawIcon(m_primitives[0], bounds, 6, connector->isVertical()?1:0, surface.top,
            connector->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//Calendar
void Calendar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Calendar);
}

void CalendarTitle::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::CalendarTitle *title=static_cast<controls::internal::CalendarTitle *>(baseControl);
    const tokyonight::Surface *surface=nullptr;

    if(!title->isDisabled())
    {
        if(title->isDepressed())
            surface=&tokyonight::CalendarTitleDown;
        else if(title->isHovered())
            surface=&tokyonight::CalendarTitleHover;
    }

    // nothing at rest: a hidden slot, not a transparent rect writing depth
    if(surface && baseControl->visible())
        renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface->radius,
            surface->borderWidth, surface->top, surface->bottom, surface->border, baseControl->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);
}

void CalendarCell::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::CalendarCell *cell=static_cast<controls::internal::CalendarCell *>(baseControl);
    const controls::internal::CalendarCellLook &look=cell->getLook();
    const bool hovered=cell->isHovered();
    const bool ends=look.selected || look.rangeStart || look.rangeEnd;
    const tokyonight::Surface *surface=nullptr;

    if(look.disabled)
    {
        if(ends || look.inRange)
            surface=&tokyonight::CalendarCellDisabled;
    }
    else if(cell->isDepressed())
        surface=&tokyonight::CalendarCellDown;
    else if(ends)
        surface=hovered?&tokyonight::CalendarCellSelectedHover:&tokyonight::CalendarCellSelected;
    else if(look.inRange)
        surface=hovered?&tokyonight::CalendarCellInRangeHover:&tokyonight::CalendarCellInRange;
    else if(hovered)
        surface=&tokyonight::CalendarCellHover;
    else if(look.today)
        surface=&tokyonight::CalendarCellToday;
    else if(look.cursor)
        surface=&tokyonight::CalendarCellFocus;

    if(!surface || !baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    tokyonight::Surface paint=*surface;

    // the rings are the slot's border, over whatever fill it has
    if(look.cursor)
    {
        paint.border=tokyonight::CalendarCellFocus.border;
        paint.borderWidth=std::max(paint.borderWidth, tokyonight::CalendarCellFocus.borderWidth);
    }
    else if(look.today && !ends)
    {
        paint.border=tokyonight::CalendarCellToday.border;
        paint.borderWidth=std::max(paint.borderWidth, tokyonight::CalendarCellToday.borderWidth);
    }

    // A range is one strip along each row: a cell joined to its left or right
    // neighbour is square and reaches the cell's edge on that side; every
    // other side is a unit in, rounded.
    const bool joinLeft=look.inRange && !look.rangeStart && (cell->getColumn() > 0);
    const bool joinRight=look.inRange && !look.rangeEnd && (cell->getColumn() < cell->getColumns()-1);
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    gweni::Rect rect(bounds.x+(joinLeft?0:1), bounds.y+1, bounds.w-(joinLeft?0:1)-(joinRight?0:1), bounds.h-2);
    uint8_t edges=0;

    // an end's border (the selection's) stops where it joins the strip, so
    // the strip is one piece; the cursor's ring stays whole
    const bool openJoins=ends && !look.cursor;

    if(joinLeft)
        edges|=renderer::SquareTopLeft|renderer::SquareBottomLeft|(openJoins?renderer::NoBorderLeft:0);
    if(joinRight)
        edges|=renderer::SquareTopRight|renderer::SquareBottomRight|(openJoins?renderer::NoBorderRight:0);

    if(edges)
        renderer->drawRoundedRect(m_primitives[0], rect, paint.radius, paint.borderWidth, paint.top, paint.bottom,
            paint.border, baseControl->getZIndex(), edges);
    else
        renderer->drawRoundedRect(m_primitives[0], rect, paint.radius, paint.borderWidth, paint.top, paint.bottom,
            paint.border, baseControl->getZIndex());
}

///////////////////////////////////////////////////////////////////////////
//ChartLegendRow
void ChartLegendRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::ChartLegendRow *row=static_cast<controls::internal::ChartLegendRow *>(baseControl);
    const tokyonight::Surface *surface=nullptr;

    if(!row->isDisabled())
    {
        if(row->isDepressed())
            surface=&tokyonight::SelectableDown;
        else if(row->isHovered())
            surface=&tokyonight::SelectableHover;
    }

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const int z=baseControl->getZIndex();

    // an idle row draws nothing: its slot is hidden, as a Selectable's
    if(surface)
        renderer->drawRoundedRect(m_primitives[0], bounds, surface->radius, surface->borderWidth, surface->top,
            surface->bottom, surface->border, z);
    else
        renderer->hidePrimitive(m_primitives[0]);

    tokyonight::Surface swatch=tokyonight::chartSeries(row->getColorIndex());

    if(!row->isSeriesShown())
    {
        swatch.top.a=static_cast<unsigned char>(swatch.top.a/4);
        swatch.bottom.a=static_cast<unsigned char>(swatch.bottom.a/4);
        swatch.border.a=static_cast<unsigned char>(swatch.border.a/4);
    }

    gweni::Rect rect=row->getSwatchRect();

    rect.x+=bounds.x;
    rect.y+=bounds.y;
    renderer->drawRoundedRect(m_primitives[1], rect, std::min(swatch.radius, 2.0f), swatch.borderWidth,
        swatch.top, swatch.bottom, swatch.border, z+1);
}

///////////////////////////////////////////////////////////////////////////
//TreeNodeText
void TreeNodeText::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // the label is a private Button subclass in treeNode.cpp
    controls::Button *label=static_cast<controls::Button *>(baseControl);
    const tokyonight::Surface *surface=nullptr;

    // a press selects at once (TreeNode::onClickName), so there is no pressed look
    if(!label->isDisabled())
    {
        if(label->getToggleState())
            surface=&tokyonight::ListItemSel;
        else if(label->isHovered())
            surface=&tokyonight::ListItemHover;
    }

    // at rest the slot is hidden, as a Selectable's: a transparent rect would
    // still write depth over the tree's lines and the band behind it
    if(surface && baseControl->visible())
        renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface->radius,
            surface->borderWidth, surface->top, surface->bottom, surface->border, baseControl->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//PropertyGrid
void PropertyGrid::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::PanelDark);
}

///////////////////////////////////////////////////////////////////////////
//PropertyRow
void PropertyRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 4)
        return;

    controls::PropertyRow *row=dynamic_cast<controls::PropertyRow *>(baseControl);
    const gweni::Rect bounds=baseControl->getRenderBounds();

    if(!row || !baseControl->visible() || bounds.w < 2 || bounds.h < 2)
    {
        for(size_t primitive : m_primitives)
            renderer->hidePrimitive(primitive);
        return;
    }

    const auto &colors=baseControl->getSkin()->Colors.Properties;
    const tokyonight::Surface *surface=&tokyonight::PropertyColumn;
    gweni::Color line=colors.Line_Normal;

    if(row->isEditing())
    {
        surface=&tokyonight::PropertyColumnEditing;
        line=colors.Line_Selected;
    }
    else if(row->isHovered())
    {
        surface=&tokyonight::PropertyColumnHover;
        line=colors.Line_Hover;
    }

    // the label is placed in the row; its bounds are in the row's
    const gweni::Rect label=row->getLabel()->getBounds();
    const int separatorX=std::min(bounds.x+label.x+label.w, bounds.x+bounds.w)-1;
    const int fillWidth=separatorX-bounds.x;
    const int z=baseControl->getZIndex();

    if(fillWidth > 0)
        renderer->drawRoundedRect(m_primitives[0], gweni::Rect(bounds.x, bounds.y, fillWidth, bounds.h-1),
            surface->radius, surface->borderWidth, surface->top, surface->bottom, surface->border, z);
    else
        renderer->hidePrimitive(m_primitives[0]);

    // as a Separator's rule: each quad reaches one unit past its line on both
    // sides across it, and the stroke is drawn through its middle
    if(separatorX >= bounds.x)
        renderer->drawIcon(m_primitives[1], gweni::Rect(separatorX-1, bounds.y, 3, bounds.h), 6, 1, line, z+1);
    else
        renderer->hidePrimitive(m_primitives[1]);

    renderer->drawIcon(m_primitives[2], gweni::Rect(bounds.x, bounds.y+bounds.h-2, bounds.w, 3), 6, 0, line, z+1);

    if(row->isOverridden())
    {
        const tokyonight::Surface &marker=tokyonight::PropertyOverride;

        renderer->drawRoundedRect(m_primitives[3], gweni::Rect(bounds.x, bounds.y, 2, bounds.h-1),
            marker.radius, marker.borderWidth, marker.top, marker.bottom, marker.border, z+1);
    }
    else
        renderer->hidePrimitive(m_primitives[3]);
}

///////////////////////////////////////////////////////////////////////////
//DataTable
void DataTable::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::PanelDark);
}

///////////////////////////////////////////////////////////////////////////
//DataTableHeader
void DataTableHeader::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    const gweni::Rect bounds=baseControl->getRenderBounds();

    if(!baseControl->visible() || bounds.w <= 0 || bounds.h <= 0)
    {
        for(size_t primitive : m_primitives)
            renderer->hidePrimitive(primitive);
        return;
    }

    const tokyonight::Surface &surface=tokyonight::DataTableHeader;
    const int z=baseControl->getZIndex();

    renderer->drawRoundedRect(m_primitives[0], bounds, surface.radius, surface.borderWidth,
        surface.top, surface.bottom, surface.border, z);
    // as a Separator's rule: the quad reaches one unit past the line on both
    // sides across it, and the stroke is drawn through its middle
    renderer->drawIcon(m_primitives[1], gweni::Rect(bounds.x, bounds.y+bounds.h-2, bounds.w, 3), 6, 0,
        tokyonight::Separator.top, z+1);
}

///////////////////////////////////////////////////////////////////////////
//DataTableHeaderCell
void DataTableHeaderCell::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::DataTableHeaderCell *cell=
        static_cast<controls::internal::DataTableHeaderCell *>(baseControl);
    const gweni::Rect r=baseControl->getRenderBounds();
    const bool visible=baseControl->visible() && r.w > 0 && r.h > 0;
    const tokyonight::Surface *surface=nullptr;

    if(!cell->isDisabled())
    {
        if(cell->isDepressed())
            surface=&tokyonight::DataTableHeaderDown;
        else if(cell->isHovered())
            surface=&tokyonight::DataTableHeaderHover;
    }

    // at rest the header's fill shows: a hidden slot, not a transparent rect
    // that would write depth over it
    if(visible && surface)
        renderer->drawRoundedRect(m_primitives[0], r, surface->radius, surface->borderWidth,
            surface->top, surface->bottom, surface->border, baseControl->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);

    const controls::SortDirection sort=cell->getSortDirection();

    if(visible && sort != controls::SortDirection::None)
    {
        // kind 1's directions: 0 down, 1 up
        const int size=controls::internal::DataTableHeaderCell::ChevronSize;
        const int inset=controls::internal::DataTableHeaderCell::ChevronInset;
        const gweni::Rect chevron{ r.x+r.w-size-inset, r.y+(r.h-size)/2, size, size };

        renderer->drawIcon(m_primitives[1], chevron, 1, sort == controls::SortDirection::Ascending?1:0,
            tokyonight::FgDark, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//DataTableColumnGrip
void DataTableColumnGrip::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::DataTableColumnGrip *grip=
        static_cast<controls::internal::DataTableColumnGrip *>(baseControl);
    const gweni::Rect bounds=baseControl->getRenderBounds();
    // the rule a few units in from the cell's top and bottom
    const int inset=std::min(4, bounds.h/4);

    if(!baseControl->visible() || bounds.w <= 0 || bounds.h-2*inset <= 0)
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const gweni::Color color=(grip->isDragging() || grip->isHovered())?
        tokyonight::Blue:tokyonight::Separator.top;
    const int x=bounds.x+bounds.w-1;

    // the stroke through the middle of a quad one unit past the line on both
    // sides; the cell clips the unit past its right edge
    renderer->drawIcon(m_primitives[0], gweni::Rect(x-1, bounds.y+inset, 3, bounds.h-2*inset), 6, 1,
        color, baseControl->getZIndex());
}

///////////////////////////////////////////////////////////////////////////
//DataTableRow
void DataTableRow::resizePrimitives(renderer::Base *renderer, size_t count)
{
    while(m_primitives.size() > count)
    {
        renderer->releasePrimitive(m_primitives.back());
        m_primitives.pop_back();
    }

    while(m_primitives.size() < count)
    {
        size_t id;

        renderer->generatePrimitive(id);
        m_primitives.push_back(id);
    }
}

void DataTableRow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::DataTableRow *row=static_cast<controls::DataTableRow *>(baseControl);
    const controls::DataTable *table=row->getTable();
    const bool columnRules=table && table->hasColumnBorders();
    const int cells=row->getCellCount();
    const size_t rules=(columnRules && cells > 1)?size_t(cells-1):0;
    // a table with cell editors keeps four more slots, its cell focus ring
    // (one rule a side, opaque, so it puts nothing in the sorted pass)
    const size_t ring=(table && table->hasCellEditors())?4:0;
    const size_t first=2+ring;

    resizePrimitives(renderer, first+rules);

    const gweni::Rect bounds=baseControl->getRenderBounds();

    if(!baseControl->visible() || bounds.w <= 0 || bounds.h <= 0)
    {
        for(size_t primitive : m_primitives)
            renderer->hidePrimitive(primitive);
        return;
    }

    const tokyonight::Surface *surface=nullptr;

    if(row->isDisabled())
    {
        if(row->isSelected())
            surface=&tokyonight::SelectableSelectedDisabled;
    }
    else if(row->isDepressed())
        surface=&tokyonight::SelectableDown;
    else if(row->isSelected())
        surface=row->isHovered()?&tokyonight::SelectableSelectedHover:&tokyonight::SelectableSelected;
    else if(row->isHovered())
        surface=&tokyonight::SelectableHover;

    if(!surface && row->isStriped())
        surface=&tokyonight::DataTableStripe;

    const int z=baseControl->getZIndex();

    // an idle row that is not striped draws nothing: the slot is hidden, not
    // drawn transparent (it would write depth over the backdrop)
    if(surface)
        renderer->drawRoundedRect(m_primitives[0], bounds, surface->radius, surface->borderWidth,
            surface->top, surface->bottom, surface->border, z);
    else
        renderer->hidePrimitive(m_primitives[0]);

    const gweni::Color line=tokyonight::Separator.top;

    // as a Separator's rule: each quad reaches one unit past its line on both
    // sides across it, and the stroke is drawn through its middle
    if(table && table->hasRowBorders())
        renderer->drawIcon(m_primitives[1], gweni::Rect(bounds.x, bounds.y+bounds.h-2, bounds.w, 3), 6, 0,
            line, z+1);
    else
        renderer->hidePrimitive(m_primitives[1]);

    // the focused cell's ring, its border only, in front of the fill
    if(ring)
    {
        const controls::Label *focused=row->getCell(row->getFocusedCell());

        if(focused)
        {
            const gweni::Rect cell=focused->getBounds();
            const gweni::Color colour=tokyonight::ButtonFocus.border;
            const int x=bounds.x+cell.x;
            const int y=bounds.y;
            const int w=cell.w;
            const int h=bounds.h;

            // as the column rules: each quad reaches one unit past its line
            // on both sides across it, the stroke drawn through its middle.
            // Every side is one unit inside the cell, so none lies on the
            // row's border rule or a column rule (drawn at the same z from
            // another slot, which would win where they meet)
            renderer->drawIcon(m_primitives[2], gweni::Rect(x, y, w, 3), 6, 0, colour, z+1);
            renderer->drawIcon(m_primitives[3], gweni::Rect(x, y+h-3, w, 3), 6, 0, colour, z+1);
            renderer->drawIcon(m_primitives[4], gweni::Rect(x, y, 3, h), 6, 1, colour, z+1);
            renderer->drawIcon(m_primitives[5], gweni::Rect(x+w-3, y, 3, h), 6, 1, colour, z+1);
        }
        else
        {
            for(size_t i=0; i < ring; ++i)
                renderer->hidePrimitive(m_primitives[2+i]);
        }
    }

    for(size_t i=0; i < rules; ++i)
    {
        // the cells are placed in the row, in the table's display order (a
        // rule at each one's right edge but the last displayed); their bounds
        // are in the row
        const controls::Label *label=row->getCell(table->getColumnAt(int(i)));

        if(!label)
        {
            renderer->hidePrimitive(m_primitives[first+i]);
            continue;
        }

        const gweni::Rect cell=label->getBounds();
        const int x=bounds.x+cell.x+cell.w-1;

        renderer->drawIcon(m_primitives[first+i], gweni::Rect(x-1, bounds.y, 3, bounds.h), 6, 1, line, z+1);
    }
}

///////////////////////////////////////////////////////////////////////////
//TreeTableExpander
void TreeTableExpander::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::TreeTableExpander *expander=
        static_cast<controls::internal::TreeTableExpander *>(baseControl);
    const auto &colors=baseControl->getSkin()->Colors.TreeTable;
    const gweni::Rect r=baseControl->getRenderBounds();
    const bool visible=baseControl->visible() && r.w > 0 && r.h > 0;
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=colors.Expander;

    if(expander->isDisabled())
        glyph=colors.ExpanderDisabled;
    else if(expander->isDepressed())
    {
        surface=&tokyonight::TreeTableExpanderDown;
        glyph=colors.ExpanderHover;
    }
    else if(expander->isHovered())
    {
        surface=&tokyonight::TreeTableExpanderHover;
        glyph=colors.ExpanderHover;
    }

    // at rest there is no surface: a hidden slot, not a transparent rect
    // that would write depth over the row's fill
    if(visible && surface)
        tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, *surface);
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(visible)
    {
        // kind 1's directions: 0 down, 3 right
        const int sz=std::min(r.w, r.h)*6/10;
        const gweni::Rect chevron{ r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz };

        renderer->drawIcon(m_primitives[1], chevron, 1, expander->isExpanded()?0:3, glyph,
            baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//DateEditButton
void DateEditButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::DateEditButton *button=static_cast<controls::internal::DateEditButton *>(baseControl);
    const auto &colors=baseControl->getSkin()->Colors.DateEdit;
    const gweni::Rect r=baseControl->getRenderBounds();
    const bool visible=baseControl->visible() && r.w > 0 && r.h > 0;
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=colors.Button;

    if(button->isDisabled())
        glyph=colors.ButtonDisabled;
    else if(button->isDepressed())
    {
        surface=&tokyonight::DateEditButtonDown;
        glyph=colors.ButtonHover;
    }
    else if(button->isHovered())
    {
        surface=&tokyonight::DateEditButtonHover;
        glyph=colors.ButtonHover;
    }

    // at rest there is no surface: a hidden slot, the field's fill showing
    if(visible && surface)
        tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, *surface);
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(visible)
    {
        // kind 1, direction 0: down
        const int sz=std::min(r.w, r.h)*6/10;
        const gweni::Rect chevron{ r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz };

        renderer->drawIcon(m_primitives[1], chevron, 1, 0, glyph, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//FilePathBrowseButton
void FilePathBrowseButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 4)
        return;

    controls::internal::FilePathBrowseButton *button=static_cast<controls::internal::FilePathBrowseButton *>(baseControl);
    const auto &colors=baseControl->getSkin()->Colors.DateEdit;
    const gweni::Rect r=baseControl->getRenderBounds();
    const bool visible=baseControl->visible() && r.w > 0 && r.h > 0;
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=colors.Button;

    if(button->isDisabled())
        glyph=colors.ButtonDisabled;
    else if(button->isDepressed())
    {
        surface=&tokyonight::DateEditButtonDown;
        glyph=colors.ButtonHover;
    }
    else if(button->isHovered())
    {
        surface=&tokyonight::DateEditButtonHover;
        glyph=colors.ButtonHover;
    }

    // at rest there is no surface: a hidden slot, the field's fill showing
    if(visible && surface)
        tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, *surface);
    else
        renderer->hidePrimitive(m_primitives[0]);

    // three round 2-unit dots, 2 apart, centred
    const int dot=2;
    const int gap=2;
    const int x0=r.x+(r.w-(3*dot+2*gap))/2;
    const int y=r.y+(r.h-dot)/2;

    for(size_t i=0; i < 3; ++i)
    {
        if(!visible)
        {
            renderer->hidePrimitive(m_primitives[1+i]);
            continue;
        }

        const gweni::Rect rect{x0+static_cast<int>(i)*(dot+gap), y, dot, dot};

        renderer->drawRoundedRect(m_primitives[1+i], rect, dot*0.5f, 0.0f, glyph, glyph, glyph,
            baseControl->getZIndex()+1);
    }
}

///////////////////////////////////////////////////////////////////////////
//Separator
void Separator::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::Separator *separator=static_cast<controls::Separator *>(baseControl);
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const bool horizontal=separator->isHorizontal();
    gweni::Rect parts[2];
    size_t count=1;

    // one unit past the separator across the rule, on both sides: the stroke is
    // centred in the quad, which then always has room for it
    if(horizontal)
    {
        const int y=bounds.y-1;
        const int h=bounds.h+2;

        if(separator->captionShown())
        {
            // the caption is placed in the separator; the bounds are in its parent
            gweni::Rect caption=separator->getCaption()->getBounds();

            caption.x+=bounds.x;
            const int leftEnd=caption.x-separator->captionGap();
            const int rightStart=caption.x+caption.w+separator->captionGap();

            parts[0]=gweni::Rect(bounds.x, y, leftEnd-bounds.x, h);
            parts[1]=gweni::Rect(rightStart, y, bounds.x+bounds.w-rightStart, h);
            count=2;
        }
        else
            parts[0]=gweni::Rect(bounds.x, y, bounds.w, h);
    }
    else
        parts[0]=gweni::Rect(bounds.x-1, bounds.y, bounds.w+2, bounds.h);

    const bool visible=baseControl->visible();

    for(size_t i=0; i < 2; ++i)
    {
        if(visible && i < count && parts[i].w > 0 && parts[i].h > 0)
            renderer->drawIcon(m_primitives[i], parts[i], 6, horizontal?0:1,
                tokyonight::Separator.top, baseControl->getZIndex());
        else
            renderer->hidePrimitive(m_primitives[i]);
    }
}


///////////////////////////////////////////////////////////////////////////
//InspectorHighlight
void InspectorHighlight::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if((m_primitives.size() < 4) || (baseControl->getStateChange() == controls::StateChange_Nothing))
        return;

    if(!baseControl->visible())
    {
        for(size_t id : m_primitives)
            renderer->hidePrimitive(id);
        return;
    }

    const gweni::Rect &r=baseControl->getRenderBounds();
    const int e=tools::InspectorHighlight::Edge;
    const int z=baseControl->getZIndex();

    renderer->setDrawColor(tokyonight::Orange);
    renderer->drawFilledRect(m_primitives[0], gweni::Rect(r.x, r.y, r.w, e), z);
    renderer->drawFilledRect(m_primitives[1], gweni::Rect(r.x, r.y+r.h-e, r.w, e), z);
    renderer->drawFilledRect(m_primitives[2], gweni::Rect(r.x, r.y+e, e, r.h-2*e), z);
    renderer->drawFilledRect(m_primitives[3], gweni::Rect(r.x+r.w-e, r.y+e, e, r.h-2*e), z);
}

///////////////////////////////////////////////////////////////////////////
//DropIndicator
void DropIndicator::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void DropIndicator::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // Cancellation during layout clears the drawing before the posted hide.
    if(!baseControl->shouldDrawBackground())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const auto *indicator=static_cast<controls::internal::DropIndicator *>(baseControl);

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl,
        indicator->framesItem() ? tokyonight::DropIndicatorInto : tokyonight::DropIndicator);
}

void DropIndicator::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//DragSourceVeil
void DragSourceVeil::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void DragSourceVeil::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // Cancellation during layout clears the drawing before the posted hide.
    if(!baseControl->shouldDrawBackground())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::DragSource);
}

void DragSourceVeil::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//StatsOverlay
void StatsOverlay::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void StatsOverlay::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::StatsOverlay);
}

void StatsOverlay::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//ModalScrim
void ModalScrim::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void ModalScrim::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::ModalScrim);
}

void ModalScrim::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

//Bullet
void Bullet::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::Bullet *bullet=static_cast<controls::Bullet *>(baseControl);
    const bool visible=baseControl->visible();

    if(visible)
    {
        // bulletRect() is in the bullet; its render bounds are in its parent
        const gweni::Rect &bounds=baseControl->getRenderBounds();
        gweni::Rect circle=bullet->bulletRect();

        circle.x+=bounds.x;
        circle.y+=bounds.y;
        const gweni::Color color=bullet->bulletColor();

        renderer->drawRoundedRect(m_primitives[0], circle, circle.w*0.5f, 0.0f,
            color, color, color, baseControl->getZIndex());
    }

    const unsigned int stateChange=baseControl->getStateChange();

    if((stateChange&controls::StateChange_Visibility) || (stateChange&controls::StateChange_Created))
        renderer->showPrimitive(visible?4:0, m_primitives[0]);
}


///////////////////////////////////////////////////////////////////////////
//RadioButton
size_t RadioButton::ActiveNormal;
size_t RadioButton::ActiveChecked;

BorderedPrimitive RadioButton::NormalPrimitive;

void RadioButton::staticInit(TexturedSkin *skin)
{
    ActiveNormal=skin->getTextureEntryId("RadioButton.Active.Normal");
    ActiveChecked=skin->getTextureEntryId("RadioButton.Active.Checked");

    m_staticInit=true;
}

void RadioButton::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void RadioButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    // RadioButton derives from CheckBox, so isChecked() applies. A very large
    // radius is clamped to half the box by the SDF shader -> a perfect circle.
    controls::CheckBox *control=static_cast<controls::CheckBox *>(baseControl);

    tokyonight::Surface ring=checkSurface(control);
    ring.radius=1000.0f;
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, ring);

    // Inner blue dot when selected (a small centered circle), muted when
    // disabled.
    const gweni::Rect r=baseControl->getRenderBounds();
    if(baseControl->visible() && control->isChecked())
    {
        const int dw=r.w*4/10, dh=r.h*4/10;
        const gweni::Rect dot{ r.x+(r.w-dw)/2, r.y+(r.h-dh)/2, dw, dh };
        if(control->isDisabled())
            renderer->drawRoundedRect(m_primitives[1], dot, 1000.0f, 0.0f,
                tokyonight::Muted, tokyonight::Muted, tokyonight::Muted, baseControl->getZIndex()+1);
        else
            renderer->drawRoundedRect(m_primitives[1], dot, 1000.0f, 0.0f,
                tokyonight::Blue, tokyonight::DarkBlue, tokyonight::Blue, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

void RadioButton::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//ScrollBarButton
void ScrollBarButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::ScrollBarButton *control=static_cast<controls::internal::ScrollBarButton *>(baseControl);
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=tokyonight::FgDark;

    if(control->isDisabled())
        glyph=tokyonight::Muted;
    else if(control->isDepressed())
        surface=&tokyonight::ScrollThumbDown;
    else if(control->isHovered())
        surface=&tokyonight::ScrollThumbHover;

    const bool visible=baseControl->visible();

    // at rest there is no surface: a hidden slot, not a transparent rect that
    // would write depth over the track behind it
    if(visible && surface)
        tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, *surface);
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(visible)
    {
        // kind 1's directions: 0 down, 1 up, 2 left, 3 right
        const Alignment direction=control->getDirection();
        int dir=0;
        if(direction == Alignment::Left)       dir=2;
        else if(direction == Alignment::Right) dir=3;
        else if(direction == Alignment::Top)   dir=1;

        const gweni::Rect r=baseControl->getRenderBounds();
        const int sz=((r.w<r.h)?r.w:r.h)*6/10;
        const gweni::Rect arrow{ r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz };

        renderer->drawIcon(m_primitives[1], arrow, 1, dir, glyph, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//BaseScrollBar
void BaseScrollBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::ScrollTrack);
}

///////////////////////////////////////////////////////////////////////////
//ScrollBarBar
void ScrollBarBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::ScrollBarBar *bar=static_cast<controls::internal::ScrollBarBar *>(baseControl);
    const tokyonight::Surface *surface=&tokyonight::ScrollThumb;

    if(bar->isDepressed())
        surface=&tokyonight::ScrollThumbDown;
    else if(bar->isHovered())
        surface=&tokyonight::ScrollThumbHover;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, *surface);
}


///////////////////////////////////////////////////////////////////////////
//Shadow
size_t Shadow::Background;
BorderedPrimitive Shadow::BackgroundPrimitive;

void Shadow::staticInit(TexturedSkin *skin)
{
    Background=skin->getTextureEntryId("Shadow.Background");

    BackgroundPrimitive.init(skin, Background);

    m_staticInit=true;
}

void Shadow::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Shadow::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // Soft translucent dark drop shadow behind elevated controls.
    static const tokyonight::Surface shadow{ Color(0,0,0,90), Color(0,0,0,90),
        Color(0,0,0,0), tokyonight::RadiusLg, 0.0f };
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, shadow);
}

void Shadow::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//Slider
void Slider::resizePrimitives(renderer::Base *renderer, size_t count)
{
    while(m_primitives.size() > count)
    {
        renderer->releasePrimitive(m_primitives.back());
        m_primitives.pop_back();
    }

    while(m_primitives.size() < count)
    {
        size_t id;

        renderer->generatePrimitive(id);
        m_primitives.push_back(id);
    }
}

// The track of a slider whose track bounds are `r` and whose thumb is `bar`:
// between the thumb's centre at either end of its travel, or with a value
// text a horizontal field the thumb's height (shared with RangeSlider).
gweni::Rect Slider::trackRect(const gweni::Rect &r, const gweni::Rect &bar, bool horizontal, bool field,
    size_t ticks)
{
    const int tickLength=TickLength;
    gweni::Rect track;

    if(field)
    {
        int h=std::min(r.h, ThumbThickness);

        // the ticks go below the field, never at its depth inside it
        if(ticks > 0)
            h=std::min(h, r.h-2*(tickLength+1));

        h=std::max(h, 0);
        track=gweni::Rect(r.x, r.y+(r.h-h)/2, r.w, h);
    }
    else if(horizontal)
    {
        track=gweni::Rect(r.x+bar.w/2, r.y+(r.h-TrackThickness)/2, r.w-bar.w, TrackThickness);
        track.w=std::max(track.w, 0);
    }
    else
    {
        track=gweni::Rect(r.x+(r.w-TrackThickness)/2, r.y+bar.h/2, TrackThickness, r.h-bar.h);
        track.h=std::max(track.h, 0);
    }

    return track;
}

// Ticks beside the thumb (below it, or right of it), clear of the track so
// they never share its depth, and pulled in to stay inside a thin slider:
// `ticks` of them in `ids`, at the control's z (shared with RangeSlider).
void Slider::paintTicks(renderer::Base *renderer, const size_t *ids, controls::Base *baseControl,
    const gweni::Rect &r, const gweni::Rect &track, const gweni::Rect &bar, bool horizontal, bool field,
    int notches, size_t ticks)
{
    const int tickLength=TickLength;
    const bool visible=baseControl->visible();
    const tokyonight::Surface &notch=tokyonight::SliderNotch;
    const int crossSize=horizontal?r.h:r.w;
    int offset=std::min(std::min(crossSize, ThumbThickness)/2+2, crossSize/2-tickLength);

    offset=std::max(offset, TrackThickness/2+1);

    // In a field they run along the thumb's travel, its centre at either end.
    const int tickStart=field?r.x+bar.w/2:(horizontal?track.x:track.y);
    const int tickSpan=field?std::max(r.w-bar.w, 0):(horizontal?track.w:track.h);

    for(size_t i=0; i<ticks; ++i)
    {
        const size_t id=ids[i];

        if(!visible)
        {
            renderer->hidePrimitive(id);
            continue;
        }

        gweni::Rect tick;

        if(horizontal)
        {
            const int x=tickStart+int(i)*tickSpan/notches;
            const int y=field?track.y+track.h+1:r.y+r.h/2+offset;

            tick=gweni::Rect(x-1, y, 2, tickLength);
        }
        else
        {
            const int y=tickStart+int(i)*tickSpan/notches;
            tick=gweni::Rect(r.x+r.w/2+offset, y-1, tickLength, 2);
        }

        renderer->drawRoundedRect(id, tick, notch.radius, notch.borderWidth,
            notch.top, notch.bottom, notch.border, baseControl->getZIndex());
    }
}


void Slider::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::Slider *slider=static_cast<controls::Slider *>(baseControl);
    const int notches=slider->getClampToNotches()?slider->getNotchCount():0;
    const size_t ticks=(notches > 0)?size_t(notches)+1:0;

    const bool marker=slider->hasDefaultValue();
    resizePrimitives(renderer, 1+ticks+size_t(marker));

    // The track runs between the thumb's centre at either end of its travel,
    // in the slider's track column (all of it but a vertical value text's).
    const gweni::Rect r=slider->getTrackBounds();
    const gweni::Rect bar=slider->getSliderBar()->getBounds();
    const bool horizontal=slider->isHorizontal();
    // With a value text a horizontal track is a field the thumb's height and
    // the slider's length, the text centred in it (imgui's SliderFloat).
    const bool field=horizontal && slider->getValueTextControl();
    const gweni::Rect track=trackRect(r, bar, horizontal, field, ticks+size_t(marker));

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::SliderTrack, track);

    paintTicks(renderer, m_primitives.data()+1, baseControl, r, track, bar, horizontal, field, notches, ticks);

    if(marker)
    {
        const size_t id=m_primitives[1+ticks];
        if(!slider->visible())
            renderer->hidePrimitive(id);
        else
        {
            // Opposite the notch ticks, clear of the track's depth. Its
            // centre uses exactly the thumb's rounded value/position map.
            const float position=slider->positionForValue(slider->getDefaultValue());
            const int span=std::max(0, horizontal?r.w-bar.w:r.h-bar.h);
            const int at=controls::Slider::thumbOffset(span, horizontal?position:1.0f-position);
            const gweni::Rect tick=horizontal?
                gweni::Rect(r.x+bar.w/2+at-1, std::max(r.y, track.y-TickLength-1), 2, TickLength):
                gweni::Rect(std::max(r.x, track.x-TickLength-1), r.y+bar.h/2+at-1, TickLength, 2);
            const Color color=slider->isDisabled()?tokyonight::SliderNotch.top:tokyonight::SliderThumb.border;
            renderer->drawRoundedRect(id, tick, 0, 0, color, color, color, slider->getZIndex());
        }
    }
}

///////////////////////////////////////////////////////////////////////////
//RangeSlider
static void resizePlotPrimitives(renderer::Base *renderer, std::vector<size_t> &primitives, size_t count);

void RangeSlider::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::RangeSlider *slider=static_cast<controls::RangeSlider *>(baseControl);
    const int notches=slider->getClampToNotches()?slider->getNotchCount():0;
    const size_t ticks=(notches > 0)?size_t(notches)+1:0;

    resizePlotPrimitives(renderer, m_primitives, 2+ticks);

    const gweni::Rect r=slider->getTrackBounds();
    // only its length along the track is read
    const gweni::Rect bar=slider->getThumbRect(0);
    const bool horizontal=slider->isHorizontal();
    const bool field=horizontal && slider->getValueTextControl(0);
    const gweni::Rect track=Slider::trackRect(r, bar, horizontal, field, ticks);

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::SliderTrack, track);

    // The fill between the thumbs' centres, across the track. In a field it
    // spans the field's whole height and draws the track's own border on its
    // top and bottom (square, no border at its ends), so those rows are the
    // track's at any scale: a logical inset would miss the border's
    // max(1, snap(width)) device rows at a fractional one.
    const gweni::Rect between=slider->getFillBounds();
    tokyonight::Surface surface=slider->isDisabled()?tokyonight::RangeSliderFillDisabled
        :tokyonight::RangeSliderFill;
    gweni::Rect fill;
    uint8_t edges=0;

    if(horizontal)
    {
        fill=gweni::Rect(between.x, track.y, between.w, track.h);

        if(field)
        {
            surface.border=tokyonight::SliderTrack.border;
            surface.borderWidth=tokyonight::SliderTrack.borderWidth;
            edges=renderer::SquareTopLeft|renderer::SquareTopRight|renderer::SquareBottomLeft
                |renderer::SquareBottomRight|renderer::NoBorderLeft|renderer::NoBorderRight;
        }
    }
    else
        fill=gweni::Rect(track.x, between.y, track.w, between.h);

    tokyonight::paintSurface(renderer, &m_primitives[1], baseControl, surface, fill, edges, 0.0f, 1);

    Slider::paintTicks(renderer, m_primitives.data()+2, baseControl, r, track, bar, horizontal, field, notches,
        ticks);
}


///////////////////////////////////////////////////////////////////////////
//RangeSliderThumb
void RangeSliderThumb::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::internal::RangeSliderThumb *bar=static_cast<controls::internal::RangeSliderThumb *>(baseControl);
    controls::RangeSlider *slider=bar->getRangeSlider();
    tokyonight::Surface surface=SliderBar::thumbSurface(bar);

    if(!bar->isDisabled() && bar->isFocussed())
    {
        surface.border=tokyonight::RangeSliderThumbFocus.border;
        surface.borderWidth=tokyonight::RangeSliderThumbFocus.borderWidth;
    }

    // At its rect in its slider (the thumb control is the track's column, at
    // the slider's origin), as a SliderBar at most Slider::ThumbThickness
    // thick, centred.
    const gweni::Rect thumb=SliderBar::thumbRect(
        slider?slider->getThumbRect(bar->getIndex()):baseControl->getRenderBounds(), bar->isHorizontal());

    const int z=slider?slider->getZIndex()+2+(slider->getFrontThumb() == bar->getIndex()?1:0)
        :baseControl->getZIndex();

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface, thumb, 0, 0.0f,
        z-baseControl->getZIndex());
}


///////////////////////////////////////////////////////////////////////////
//PlotHistogram
// A plot's slot list, grown or shrunk to \p count: the slots past it given
// back, new ones taken (shared by PlotHistogram and PlotLines).
static void resizePlotPrimitives(renderer::Base *renderer, std::vector<size_t> &primitives, size_t count)
{
    while(primitives.size() > count)
    {
        renderer->releasePrimitive(primitives.back());
        primitives.pop_back();
    }

    while(primitives.size() < count)
    {
        size_t id;

        renderer->generatePrimitive(id);
        primitives.push_back(id);
    }
}

void PlotHistogram::resizePrimitives(renderer::Base *renderer, size_t count)
{
    resizePlotPrimitives(renderer, m_primitives, count);

    // a slot new to the list holds nothing known
    m_drawn.resize(count);
}

static bool sameSurface(const tokyonight::Surface &a, const tokyonight::Surface &b)
{
    return (a.top == b.top) && (a.bottom == b.bottom) && (a.border == b.border)
        && (a.radius == b.radius) && (a.borderWidth == b.borderWidth);
}

void PlotHistogram::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::PlotHistogram *plot=static_cast<controls::PlotHistogram *>(baseControl);
    const size_t bars=plot->getValueCount();

    resizePrimitives(renderer, 1+bars);

    // A new rect, z, clip region or visibility reaches every slot: such a
    // frame marks the control's geometry (a move, a resize, a renumber or an
    // ancestor's bounds), its visibility or its creation. Any other draws only
    // what differs from what the slot holds.
    const unsigned int sc=baseControl->getStateChange();
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;

    if(!baseControl->visible())
    {
        if(all)
        {
            for(size_t i=0; i<m_primitives.size(); ++i)
            {
                renderer->hidePrimitive(m_primitives[i]);
                m_drawn[i].valid=true;
                m_drawn[i].shown=false;
            }
        }
        else
        {
            // drawn again once shown, which marks the visibility
            for(Drawn &drawn : m_drawn)
                drawn.valid=false;
        }
        return;
    }

    const int z=baseControl->getZIndex();
    // a slot is drawn again unless it holds this already
    auto draw=[&](size_t i, const gweni::Rect &rect, const tokyonight::Surface &surface, int zIndex)
    {
        Drawn &drawn=m_drawn[i];

        if(!all && drawn.valid && drawn.shown && (drawn.rect == rect) && (drawn.zIndex == zIndex)
            && sameSurface(drawn.surface, surface))
            return;

        renderer->drawRoundedRect(m_primitives[i], rect, surface.radius, surface.borderWidth,
            surface.top, surface.bottom, surface.border, zIndex);
        drawn.valid=true;
        drawn.shown=true;
        drawn.rect=rect;
        drawn.surface=surface;
        drawn.zIndex=zIndex;
    };

    draw(0, baseControl->getRenderBounds(), tokyonight::PlotFrame, z);

    const int hovered=plot->getHoveredBar();
    // the bars are in the plot's own coordinates, drawn at its render origin
    const gweni::Rect &origin=baseControl->getRenderBounds();

    for(size_t i=0; i<bars; ++i)
    {
        gweni::Rect rect=plot->getBarRect(i);

        rect.x+=origin.x;
        rect.y+=origin.y;

        if((rect.w <= 0) || (rect.h <= 0))
        {
            Drawn &drawn=m_drawn[1+i];

            if(all || !drawn.valid || drawn.shown)
                renderer->hidePrimitive(m_primitives[1+i]);
            drawn.valid=true;
            drawn.shown=false;
            continue;
        }

        draw(1+i, rect, (int(i) == hovered)?tokyonight::PlotBarHover:tokyonight::PlotBar, z+1);
    }
}


///////////////////////////////////////////////////////////////////////////
//GradientBar
void GradientBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::internal::GradientBar *bar=static_cast<controls::internal::GradientBar *>(baseControl);
    const Gradient *gradient=bar->getShownGradient();
    const size_t stops=gradient?gradient->stopCount():0;

    resizePlotPrimitives(renderer, m_primitives, 3+((stops > 0)?stops-1:0));

    if(!baseControl->visible() || !gradient)
    {
        for(size_t id : m_primitives)
            renderer->hidePrimitive(id);
        return;
    }

    const tokyonight::Surface &frame=tokyonight::GradientBarFrame;
    const tokyonight::Surface &cells=tokyonight::ColorChecker;
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const int z=baseControl->getZIndex();

    renderer->drawCheckerRect(m_primitives[0], bounds, z, gweni::Color(0, 0, 0, 0), cells.top, cells.bottom,
        frame.radius, frame.borderWidth, frame.border);

    // A stop's column: where its handle is centred, inside the bar.
    auto column=[&](float t)
    {
        const int x=bounds.x+(int)std::lround(t*(float)bounds.w);

        return std::min(std::max(x, bounds.x), bounds.x+bounds.w);
    };
    // Each span is the bar's whole height and draws the frame's border on its
    // top and bottom, and on the side where it meets the bar's edge (rounded
    // there with the frame), none where it meets another span: its border rows
    // are the frame's max(1, snap(width)) device rows at any scale, which a
    // logical inset is not at a fractional one (1 or 2 rows by position).
    auto span=[&](size_t slot, int left, int right, const gweni::Color &a, const gweni::Color &b)
    {
        if((right <= left) || (bounds.h <= 0))
        {
            renderer->hidePrimitive(m_primitives[slot]);
            return;
        }

        uint8_t edges=0;

        if(left > bounds.x)
            edges|=renderer::SquareTopLeft|renderer::SquareBottomLeft|renderer::NoBorderLeft;
        if(right < bounds.x+bounds.w)
            edges|=renderer::SquareTopRight|renderer::SquareBottomRight|renderer::NoBorderRight;
        renderer->drawBilinearRect(m_primitives[slot], gweni::Rect(left, bounds.y, right-left, bounds.h), z+1,
            a, b, a, b, frame.radius, frame.borderWidth, frame.border, edges);
    };

    const GradientStop &first=gradient->stop(0);
    const GradientStop &last=gradient->stop(stops-1);
    const bool constant=(gradient->interpolation() == Gradient::Interpolation::Constant);

    span(1, bounds.x, column(first.position), first.color, first.color);
    span(2, column(last.position), bounds.x+bounds.w, last.color, last.color);
    for(size_t i=0; i+1 < stops; ++i)
    {
        const GradientStop &a=gradient->stop(i);
        const GradientStop &b=gradient->stop(i+1);

        span(3+i, column(a.position), column(b.position), a.color, constant?a.color:b.color);
    }
}


///////////////////////////////////////////////////////////////////////////
//GradientStopHandle
void GradientStopHandle::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::GradientStopHandle *handle=static_cast<controls::internal::GradientStopHandle *>(baseControl);

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    controls::GradientEditor *editor=handle->getEditor();
    const tokyonight::Surface *surface=&tokyonight::GradientStop;

    if(editor && editor->isDisabled())
        surface=&tokyonight::GradientStopDisabled;
    else if(handle->isFocussed())
        surface=&tokyonight::GradientStopFocus;
    else if(handle->isSelected() || handle->isDepressed())
        surface=&tokyonight::GradientStopSelected;
    else if(handle->isHovered())
        surface=&tokyonight::GradientStopHover;

    const tokyonight::Surface &cells=tokyonight::ColorChecker;
    const gweni::Rect r=baseControl->getRenderBounds();
    const int marker=std::min(r.h, controls::GradientEditor::MarkerHeight);
    const int z=baseControl->getZIndex();

    renderer->drawIcon(m_primitives[0], gweni::Rect(r.x, r.y, r.w, marker), 7, 1, surface->top, z);
    renderer->drawCheckerRect(m_primitives[1], gweni::Rect(r.x, r.y+marker, r.w, r.h-marker), z,
        handle->getStopColor(), cells.top, cells.bottom, surface->radius, surface->borderWidth, surface->border);
}


///////////////////////////////////////////////////////////////////////////
//RichText
void RichText::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::RichText *rich=static_cast<controls::RichText *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;

    // hidden, only what is shown is hidden: a hidden control is not laid out,
    // so its pieces can name spans setSpans has since taken away. Shown again
    // it is marked StateChange_Visibility, laid out first and drawn whole.
    if(!baseControl->visible())
    {
        for(size_t i=0; i < m_texts.size(); ++i)
        {
            if(all || m_runs[i].shown)
                renderer->hideText(m_texts[i]);
            m_runs[i].shown=false;
        }
        for(size_t i=0; i < m_drawn.size(); ++i)
        {
            if(all || m_drawn[i].shown)
                renderer->hidePrimitive(m_primitives[i]);
            m_drawn[i].shown=false;
            m_drawn[i].valid=false;
        }
        return;
    }

    const std::vector<text::RichPiece> &pieces=rich->getLayout().pieces();
    const std::vector<controls::RichSpan> &spans=rich->getSpans();
    const int z=baseControl->getZIndex();
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const gweni::Point origin(bounds.x+rich->contentOrigin().x, bounds.y+rich->contentOrigin().y);

    // a run per piece: the ones past the pieces given back, new ones taken
    while(m_texts.size() > pieces.size())
    {
        renderer->releaseTextPrimitive(m_texts.back());
        m_texts.pop_back();
        m_runs.pop_back();
    }
    while(m_texts.size() < pieces.size())
    {
        size_t id;

        renderer->generateTextPrimitive(id);
        m_texts.push_back(id);
        m_runs.emplace_back();
    }

    for(size_t i=0; i < pieces.size(); ++i)
    {
        const text::RichPiece &piece=pieces[i];
        Run &run=m_runs[i];
        const gweni::Color color=rich->spanColor(piece.span);
        const gweni::Font font=rich->spanFont(piece.span);
        const gweni::Point pos(origin.x+piece.pos.x, origin.y+piece.pos.y);

        if(all || !run.valid || (run.text != piece.text) || (run.font != font) || !(run.color == color)
            || (run.pos.x != pos.x) || (run.pos.y != pos.y) || (run.zIndex != z+1))
        {
            renderer->setDrawColor(color);
            renderer->renderText(m_texts[i], font, pos, z+1, piece.text);
            run.text=piece.text;
            run.font=font;
            run.color=color;
            run.pos=pos;
            run.zIndex=z+1;
        }
        // a new run is drawn shown: told it is
        if(all || !run.valid || !run.shown)
        {
            renderer->showText(m_texts[i]);
            run.shown=true;
        }
        run.valid=true;
    }

    // the slots wanted: the code backgrounds, the lines, the selection
    struct Want
    {
        bool rule;
        gweni::Rect rect;
        tokyonight::Surface surface;
        gweni::Color color;
        int zIndex;
    };
    std::vector<Want> wants;
    // a Markdown block's inline code is the theme's MarkdownCode
    const tokyonight::Surface &codeSurface=dynamic_cast<const controls::internal::MarkdownText *>(rich)?
        tokyonight::MarkdownCode:tokyonight::RichTextCode;

    for(const text::RichPiece &piece:pieces)
    {
        const unsigned style=spans[piece.span].style;

        if(style&(controls::RichSpan::Code|controls::RichSpan::Placeholder))
        {
            gweni::Rect box=piece.box();

            box.x+=origin.x;
            box.y+=origin.y;
            wants.push_back({ false, box, (style&controls::RichSpan::Placeholder)?
                tokyonight::MarkdownImagePlaceholder:codeSurface, gweni::Color(), z });
        }
    }
    for(const text::RichPiece &piece:pieces)
    {
        const controls::RichSpan &span=spans[piece.span];
        const int baseline=origin.y+piece.pos.y+piece.metrics.ascender;
        const gweni::Color color=rich->spanColor(piece.span);

        // a rule runs through the middle of its rect: one unit under the
        // baseline, and a third of the ascender above it
        if(span.isLink() || (span.style&controls::RichSpan::Underline))
            wants.push_back({ true, gweni::Rect(origin.x+piece.pos.x, baseline, piece.width, 2),
                tokyonight::Surface{}, color, z+2 });
        if(span.style&controls::RichSpan::Strike)
        {
            const int y=baseline-std::max(1, (piece.metrics.ascender+1)/3);

            wants.push_back({ true, gweni::Rect(origin.x+piece.pos.x, y-1, piece.width, 2),
                tokyonight::Surface{}, color, z+2 });
        }
    }
    // the selection last, so a new selection writes its own slots alone: behind
    // the glyphs (a run's glyphs are over its z), over a code background
    for(const gweni::Rect &rect:rich->selectionRects())
        wants.push_back({ false, gweni::Rect(origin.x+rect.x, origin.y+rect.y, rect.w, rect.h),
            tokyonight::RichTextSelection, gweni::Color(), z+1 });

    resizePlotPrimitives(renderer, m_primitives, wants.size());
    m_drawn.resize(wants.size());

    for(size_t i=0; i < wants.size(); ++i)
    {
        const Want &want=wants[i];
        Drawn &drawn=m_drawn[i];

        if(!all && drawn.valid && drawn.shown && (drawn.rule == want.rule) && (drawn.rect == want.rect)
            && (drawn.zIndex == want.zIndex) && (want.rule?(drawn.color == want.color)
                :sameSurface(drawn.surface, want.surface)))
            continue;

        if(want.rule)
            renderer->drawIcon(m_primitives[i], want.rect, 6, 0, want.color, want.zIndex);
        else
            renderer->drawRoundedRect(m_primitives[i], want.rect, want.surface.radius, want.surface.borderWidth,
                want.surface.top, want.surface.bottom, want.surface.border, want.zIndex);
        drawn.valid=true;
        drawn.shown=true;
        drawn.rule=want.rule;
        drawn.rect=want.rect;
        drawn.surface=want.surface;
        drawn.color=want.color;
        drawn.zIndex=want.zIndex;
    }
}

void RichText::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    for(size_t id:m_texts)
        renderer->releaseTextPrimitive(id);
    m_texts.clear();
    m_runs.clear();
    m_drawn.clear();
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//MarkdownRule, MarkdownQuote
void MarkdownRule::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    const Rect bounds=baseControl->getRenderBounds();
    const bool visible=baseControl->visible() && (bounds.w > 0) && (bounds.h > 0);

    if(visible)
        renderer->drawIcon(m_primitives[0], bounds, 6, 0, tokyonight::MarkdownRule.top,
            baseControl->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);
}

void MarkdownQuote::update(renderer::Base *renderer, controls::Base *baseControl)
{
    Rect bar=baseControl->getRenderBounds();

    bar.w=std::min(bar.w, controls::internal::MarkdownQuote::BarWidth);
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::MarkdownQuoteBar, bar);
}

void MarkdownCodeBlock::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::MarkdownCodeBlock);
}

void MarkdownImage::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::MarkdownImage *image=static_cast<controls::internal::MarkdownImage *>(baseControl);
    const Size box=image->getBoxSize();
    const bool visible=image->visible() && (image->getLook() == controls::internal::MarkdownImage::Look::Box)
        && (box.width > 0) && (box.height > 0);

    if(visible)
    {
        const Rect bounds=image->getRenderBounds();
        const tokyonight::Surface &surface=tokyonight::MarkdownImagePlaceholder;

        renderer->drawRoundedRect(m_primitives[0], Rect(bounds.x, bounds.y, box.width, box.height), surface.radius,
            surface.borderWidth, surface.top, surface.bottom, surface.border, image->getZIndex());
    }
    else
        renderer->hidePrimitive(m_primitives[0]);
}

void MarkdownTable::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::internal::MarkdownTable *table=static_cast<controls::internal::MarkdownTable *>(baseControl);
    const std::vector<int> &columns=table->getColumnEdges();
    const std::vector<int> &rows=table->getRowEdges();
    const bool visible=table->visible() && (columns.size() > 1) && (rows.size() > 1);
    const unsigned int stateChange=table->getStateChange();
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (stateChange&(controls::StateChange_Geometry|controls::StateChange_Visibility
        |controls::StateChange_Created)) != 0;
    const Rect &bounds=table->getRenderBounds();
    const int z=table->getZIndex();
    const int border=controls::internal::MarkdownTable::Border;

    struct Want
    {
        bool rule;
        bool vertical;
        Rect rect;
    };
    std::vector<Want> wants;

    if(visible)
    {
        const int left=bounds.x+columns.front();
        const int right=bounds.x+columns.back()+border;
        const int top=bounds.y+rows.front();
        const int bottom=bounds.y+rows.back()+border;

        // the header row inside its lines
        wants.push_back({ false, false, Rect(left+border, top+border, right-left-2*border,
            rows[1]-rows[0]-border) });
        // a rule runs through the middle of its quad, which reaches one unit
        // past its line on both sides (as a Separator's)
        for(int y:rows)
            wants.push_back({ true, false, Rect(left, bounds.y+y-1, right-left, border+2) });
        for(int x:columns)
            wants.push_back({ true, true, Rect(bounds.x+x-1, top, border+2, bottom-top) });
    }

    resizePlotPrimitives(renderer, m_primitives, wants.size());
    m_drawn.resize(wants.size());

    const tokyonight::Surface &header=tokyonight::MarkdownTableHeader;
    const Color line=tokyonight::MarkdownTableBorder.top;

    for(size_t i=0; i < wants.size(); ++i)
    {
        const Want &want=wants[i];
        Drawn &drawn=m_drawn[i];
        const int wantZ=want.rule?z+1:z;

        if(!all && drawn.valid && drawn.shown && (drawn.rule == want.rule) && (drawn.vertical == want.vertical)
            && (drawn.rect == want.rect) && (drawn.zIndex == wantZ)
            && (want.rule?(drawn.color == line):sameSurface(drawn.surface, header)))
            continue;

        if(want.rule)
            renderer->drawIcon(m_primitives[i], want.rect, 6, want.vertical?1:0, line, wantZ);
        else
            renderer->drawRoundedRect(m_primitives[i], want.rect, header.radius, header.borderWidth,
                header.top, header.bottom, header.border, wantZ);
        drawn.valid=true;
        drawn.shown=true;
        drawn.rule=want.rule;
        drawn.vertical=want.vertical;
        drawn.rect=want.rect;
        drawn.surface=header;
        drawn.color=line;
        drawn.zIndex=wantZ;
    }
}

void MarkdownTable::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    m_drawn.clear();
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//PlotLines
void PlotLines::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::PlotLines *plot=static_cast<controls::PlotLines *>(baseControl);
    const size_t segments=plot->getSegmentCount();

    resizePlotPrimitives(renderer, m_primitives, 1+segments);
    // a slot new to the list holds nothing known
    m_segments.resize(segments);

    // As PlotHistogram's: a new rect, z, clip region or visibility reaches
    // every slot, and such a frame marks the control's geometry, its
    // visibility or its creation. Any other draws only what differs.
    const unsigned int sc=baseControl->getStateChange();
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;

    if(!baseControl->visible())
    {
        if(all)
        {
            for(size_t id : m_primitives)
                renderer->hidePrimitive(id);
            m_frame.valid=true;
            m_frame.shown=false;
            for(Segment &segment : m_segments)
            {
                segment.valid=true;
                segment.shown=false;
            }
        }
        else
        {
            // drawn again once shown, which marks the visibility
            m_frame.valid=false;
            for(Segment &segment : m_segments)
                segment.valid=false;
        }
        return;
    }

    const int z=baseControl->getZIndex();
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const tokyonight::Surface &frame=tokyonight::PlotFrame;

    if(all || !m_frame.valid || !m_frame.shown || !(m_frame.rect == bounds) || (m_frame.zIndex != z)
        || !sameSurface(m_frame.surface, frame))
    {
        renderer->drawRoundedRect(m_primitives[0], bounds, frame.radius, frame.borderWidth,
            frame.top, frame.bottom, frame.border, z);
        m_frame.valid=true;
        m_frame.shown=true;
        m_frame.rect=bounds;
        m_frame.surface=frame;
        m_frame.zIndex=z;
    }

    const Color color=tokyonight::PlotLine.top;
    const float thickness=plot->getLineThickness();
    // the points are in the plot's own coordinates, drawn at its render origin
    const PointF origin(float(bounds.x), float(bounds.y));
    bool colorSet=false;

    // the sample points at the render origin, a NaN one a gap
    std::vector<PointF> points(segments > 0 ? segments+1 : 0);
    std::vector<char> shown(points.size());

    for(size_t i=0; i<points.size(); ++i)
    {
        const PointF point=plot->getSamplePoint(i);

        points[i]=PointF(origin.x+point.x, origin.y+point.y);
        shown[i]=!std::isnan(point.y);
    }

    for(size_t i=0; i<segments; ++i)
    {
        Segment &drawn=m_segments[i];

        if(!shown[i] || !shown[i+1])
        {
            if(all || !drawn.valid || drawn.shown)
                renderer->hidePrimitive(m_primitives[1+i]);
            drawn.valid=true;
            drawn.shown=false;
            continue;
        }

        const PointF &p0=points[i];
        const PointF &p1=points[i+1];
        // the segments before and after it, where they are drawn
        const bool hasPrev=(i > 0) && shown[i-1];
        const bool hasNext=(i+2 < points.size()) && shown[i+2];
        const PointF prev=hasPrev ? points[i-1] : PointF();
        const PointF next=hasNext ? points[i+2] : PointF();

        if(!all && drawn.valid && drawn.shown && (drawn.p0 == p0) && (drawn.p1 == p1)
            && (drawn.hasPrev == hasPrev) && (drawn.prev == prev) && (drawn.hasNext == hasNext)
            && (drawn.next == next) && (drawn.thickness == thickness) && (drawn.color == color)
            && (drawn.zIndex == z+1))
            continue;

        if(!colorSet)
        {
            renderer->setDrawColor(color);
            colorSet=true;
        }
        renderer->drawLine(m_primitives[1+i], p0, p1, thickness, z+1, hasPrev ? &prev : nullptr,
            hasNext ? &next : nullptr);
        drawn.valid=true;
        drawn.shown=true;
        drawn.p0=p0;
        drawn.p1=p1;
        drawn.hasPrev=hasPrev;
        drawn.prev=prev;
        drawn.hasNext=hasNext;
        drawn.next=next;
        drawn.thickness=thickness;
        drawn.color=color;
        drawn.zIndex=z+1;
    }
}


///////////////////////////////////////////////////////////////////////////
//Knob
void Knob::drawLine(renderer::Base *renderer, size_t index, bool all, const PointF &p0,
    const PointF &p1, const PointF *prev, const PointF *next, float thickness, const Color &color,
    int z)
{
    LineSlot &drawn=m_lines[index];
    const PointF none;

    if(!all && drawn.valid && drawn.shown && (drawn.p0 == p0) && (drawn.p1 == p1)
        && (drawn.hasPrev == (prev != nullptr)) && (drawn.prev == (prev?*prev:none))
        && (drawn.hasNext == (next != nullptr)) && (drawn.next == (next?*next:none))
        && (drawn.thickness == thickness) && (drawn.color == color) && (drawn.zIndex == z))
        return;

    renderer->setDrawColor(color);
    renderer->drawLine(m_primitives[3+index], p0, p1, thickness, z, prev, next);
    drawn.valid=true;
    drawn.shown=true;
    drawn.p0=p0;
    drawn.p1=p1;
    drawn.hasPrev=(prev != nullptr);
    drawn.prev=prev?*prev:none;
    drawn.hasNext=(next != nullptr);
    drawn.next=next?*next:none;
    drawn.thickness=thickness;
    drawn.color=color;
    drawn.zIndex=z;
}

void Knob::hideArc(renderer::Base *renderer, size_t index, bool all)
{
    ArcSlot &drawn=m_arcs[index];

    if(all || !drawn.valid || drawn.shown)
        renderer->hidePrimitive(m_primitives[1+index]);
    drawn.valid=true;
    drawn.shown=false;
}

void Knob::hideLine(renderer::Base *renderer, size_t index, bool all)
{
    LineSlot &drawn=m_lines[index];

    if(all || !drawn.valid || drawn.shown)
        renderer->hidePrimitive(m_primitives[3+index]);
    drawn.valid=true;
    drawn.shown=false;
}

void Knob::drawArc(renderer::Base *renderer, size_t index, bool all, const Rect &rect, float startTurns,
    float sweepTurns, float thickness, const Color &color, int z)
{
    ArcSlot &drawn=m_arcs[index];
    const uint16_t start=renderer::arcStartBits(startTurns);
    const uint16_t sweep=renderer::arcSweepBits(sweepTurns);

    if(!all && drawn.valid && drawn.shown && (drawn.rect == rect) && (drawn.start == start)
        && (drawn.sweep == sweep) && (drawn.thickness == thickness) && (drawn.color == color)
        && (drawn.zIndex == z))
        return;

    renderer->drawArc(m_primitives[1+index], rect, startTurns, sweepTurns, thickness, color, z);
    drawn.valid=true;
    drawn.shown=true;
    drawn.rect=rect;
    drawn.start=start;
    drawn.sweep=sweep;
    drawn.thickness=thickness;
    drawn.color=color;
    drawn.zIndex=z;
}

void Knob::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::Knob *knob=static_cast<controls::Knob *>(baseControl);
    const size_t ticks=static_cast<size_t>(knob->getTickCount());
    // the indicator, the ticks
    const size_t indicator=0;
    const size_t tickFirst=1;
    const size_t lines=tickFirst+ticks;

    resizePlotPrimitives(renderer, m_primitives, 3+lines);
    // a slot new to the list holds nothing known
    m_lines.resize(lines);

    // As PlotLines': a new rect, z, clip region or visibility reaches every
    // slot, and such a frame marks the control's geometry, its visibility or
    // its creation. Any other draws only what differs.
    const unsigned int sc=baseControl->getStateChange();
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;

    if(!baseControl->visible())
    {
        if(all)
        {
            for(size_t id : m_primitives)
                renderer->hidePrimitive(id);
            m_body.valid=true;
            m_body.shown=false;
            for(ArcSlot &arc : m_arcs)
            {
                arc.valid=true;
                arc.shown=false;
            }
            for(LineSlot &line : m_lines)
            {
                line.valid=true;
                line.shown=false;
            }
        }
        else
        {
            // drawn again once shown, which marks the visibility
            m_body.valid=false;
            for(ArcSlot &arc : m_arcs)
                arc.valid=false;
            for(LineSlot &line : m_lines)
                line.valid=false;
        }
        return;
    }

    const int z=baseControl->getZIndex();
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const controls::Knob::Geometry geometry=knob->getGeometry();
    // the parts are in the knob's own coordinates, drawn at its render origin
    const PointF centre(bounds.x+geometry.centre.x, bounds.y+geometry.centre.y);
    const bool disabled=knob->isDisabled();

    // the body
    const tokyonight::Surface *surface=&tokyonight::KnobBody;

    if(disabled)
        surface=&tokyonight::KnobBodyDisabled;
    else if(knob->isDepressed())
        surface=&tokyonight::KnobBodyPressed;
    else if(knob->isFocussed())
        surface=&tokyonight::KnobBodyFocus;
    else if(knob->isHovered())
        surface=&tokyonight::KnobBodyHover;

    // its left edge rounded, its side twice that edge's distance from the
    // centre (the centre on a whole or half unit), so it stays centred
    // whichever way the edges round
    const int left=int(std::lround(centre.x-geometry.bodyRadius));
    const int top=int(std::lround(centre.y-geometry.bodyRadius));
    const int side=std::max(0, int(std::lround(2.0f*(centre.x-float(left)))));
    const Rect body(left, top, side, side);

    if(all || !m_body.valid || !m_body.shown || !(m_body.rect == body) || (m_body.zIndex != z)
        || !sameSurface(m_body.surface, *surface))
    {
        renderer->drawRoundedRect(m_primitives[0], body, side*0.5f, surface->borderWidth,
            surface->top, surface->bottom, surface->border, z);
        m_body.valid=true;
        m_body.shown=true;
        m_body.rect=body;
        m_body.surface=*surface;
        m_body.zIndex=z;
    }

    // the arcs: drawArc's turns run from the top clockwise, the knob's
    // degrees from the right anticlockwise
    const double start=knob->getStartAngle();
    const double sweep=knob->getEndAngle()-start;
    const Rect arcRect(bounds.x+geometry.arcRect.x, bounds.y+geometry.arcRect.y, geometry.arcRect.w,
        geometry.arcRect.h);
    const float thickness=geometry.arcThickness;
    // the arc between two shares of the sweep, drawn clockwise
    auto arcBetween=[&](size_t index, double from, double to, const Color &color, int zIndex)
    {
        double first=(90.0-(start+from*sweep))/360.0;
        double last=(90.0-(start+to*sweep))/360.0;

        if(last < first)
            std::swap(first, last);
        drawArc(renderer, index, all, arcRect, float(first), float(last-first), thickness, color, zIndex);
    };

    arcBetween(0, 0.0, 1.0, tokyonight::KnobTrack.top, z+1);

    // the value arc, from the origin to the value
    const double origin=knob->sweepShare(knob->getArcOrigin());
    const double value=knob->sweepShare(knob->getNumber());
    const Color &valueColor=(disabled?tokyonight::KnobValueDisabled:tokyonight::KnobValue).top;
    // mixed, the dial shows no value: neither arc nor indicator
    const controls::ValueEditor *edits=knob->asValueEditor();
    const bool mixed=edits->isMixed();

    if(value == origin || mixed)
        hideArc(renderer, 1, all);
    else
        arcBetween(1, origin, value, valueColor, z+2);

    // the indicator, across the body at the value's angle
    if(mixed)
        hideLine(renderer, indicator, all);
    else
    {
        const double angle=knob->angleForValue(knob->getNumber());
        const Color &color=(disabled?tokyonight::KnobValueDisabled:tokyonight::KnobIndicator).top;

        drawLine(renderer, indicator, all, controls::Knob::pointAt(centre, angle, geometry.indicatorInner),
            controls::Knob::pointAt(centre, angle, geometry.indicatorOuter), nullptr, nullptr,
            geometry.indicatorThickness, color, z+1);
    }

    // the ticks, at both ends and evenly between
    const Color &tick=tokyonight::KnobTick.top;

    for(size_t i=0; i < ticks; ++i)
    {
        const double angle=start+sweep*double(i)/double(ticks-1);

        drawLine(renderer, tickFirst+i, all, controls::Knob::pointAt(centre, angle, geometry.tickInner),
            controls::Knob::pointAt(centre, angle, geometry.tickOuter), nullptr, nullptr,
            geometry.tickThickness, tick, z+1);
    }
}


///////////////////////////////////////////////////////////////////////////
//NodeGraph
void NodeGraph::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    controls::NodeGraph *graph=static_cast<controls::NodeGraph *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();

    if(!baseControl->visible())
    {
        if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
        {
            renderer->hidePrimitive(m_primitives[0]);
            renderer->hidePrimitive(m_primitives[1]);
        }
        return;
    }

    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const tokyonight::Surface &backdrop=tokyonight::GraphGrid;
    const int z=baseControl->getZIndex();

    renderer->drawRoundedRect(m_primitives[0], bounds, 0.0f, 0.0f, backdrop.top, backdrop.bottom,
        backdrop.border, z);

    // the graph's origin is drawn at pan() from the graph's, the lines a step apart
    const PointF &pan=graph->pan();

    renderer->drawGrid(m_primitives[1], bounds, PointF(bounds.x+pan.x, bounds.y+pan.y),
        graph->gridStep()*graph->zoom(), controls::NodeGraph::GridMajorEvery, backdrop.border,
        tokyonight::GraphGridMajor.top, z+1);
}


///////////////////////////////////////////////////////////////////////////
//Link
size_t Link::slotsFor(controls::LinkStyle style)
{
    switch(style)
    {
    case controls::LinkStyle::Straight:
        return 1;
    case controls::LinkStyle::Orthogonal:
        return 5;
    case controls::LinkStyle::Bezier:
        break;
    }
    return controls::Link::MaxSegments;
}

void Link::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    const controls::Link *link=static_cast<const controls::Link *>(baseControl);

    generatePrimitives(renderer, slotsFor(link->getStyle()));
    m_segments.assign(m_primitives.size(), Segment());
}

namespace
{
//! A rect in fractional units: a link's view.
struct ViewBox
{
    float x, y, w, h;
};
}

// The part of the segment a-b inside \p box (Liang-Barsky): false if none, else
// the parameters t0 <= t1 of its ends, 0 and 1 where it is not cut.
static bool clipSegment(const PointF &a, const PointF &b, const ViewBox &box, float &t0, float &t1)
{
    const float dx=b.x-a.x;
    const float dy=b.y-a.y;
    const float p[4]={-dx, dx, -dy, dy};
    const float q[4]={a.x-box.x, box.x+box.w-a.x, a.y-box.y, box.y+box.h-a.y};

    t0=0.0f;
    t1=1.0f;
    for(int i=0; i<4; ++i)
    {
        if(p[i] == 0.0f)
        {
            if(q[i] < 0.0f)
                return false;
            continue;
        }

        const float t=q[i]/p[i];

        if(p[i] < 0.0f)
            t0=std::max(t0, t);
        else
            t1=std::min(t1, t);
    }
    return t0 <= t1;
}

void Link::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    controls::Link *link=static_cast<controls::Link *>(baseControl);
    const size_t slots=slotsFor(link->getStyle());

    resizePlotPrimitives(renderer, m_primitives, slots);
    m_segments.resize(slots);

    const unsigned int sc=baseControl->getStateChange();
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;
    auto hide=[&](size_t i)
    {
        Segment &drawn=m_segments[i];

        if(all || !drawn.valid || drawn.shown)
            renderer->hidePrimitive(m_primitives[i]);
        drawn.valid=true;
        drawn.shown=false;
    };

    controls::NodeGraph *graph=link->getGraph();
    std::vector<PointF> points;

    if(baseControl->visible() && graph)
        link->getPoints(points);

    if(points.size() < 2)
    {
        for(size_t i=0; i<slots; ++i)
            hide(i);
        return;
    }

    // graph units to the link's own: the link's top-left in the graph, whose
    // content space the graph's inner panel is placed in
    PointF origin(0.0f, 0.0f);

    for(const controls::Base *control=link; control && (control != graph);
        control=control->getActualParent())
    {
        origin.x+=float(control->getX());
        origin.y+=float(control->getY());
    }

    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const float thickness=link->getThickness();
    const float zoom=graph->zoom();

    // the graph's view in the link's units, wider by the stroke and a few
    // canvas units, so a cut end is off screen
    const PointF viewMin=graph->localToGraph(PointF(0.0f, 0.0f));
    const PointF viewMax=graph->localToGraph(PointF(float(graph->getWidth()), float(graph->getHeight())));
    const float margin=thickness+4.0f/std::max(zoom, controls::ZoomPanel::MinZoomLimit);
    const ViewBox view{viewMin.x-origin.x-margin, viewMin.y-origin.y-margin,
        viewMax.x-viewMin.x+2.0f*margin, viewMax.y-viewMin.y+2.0f*margin};

    for(PointF &point : points)
        point=PointF(point.x-origin.x, point.y-origin.y);

    const size_t segments=std::min(points.size()-1, slots);

    struct Cut
    {
        bool shown=false;
        float t0=0.0f;
        float t1=1.0f;
        PointF p0;
        PointF p1;
    };
    std::vector<Cut> cuts(segments);

    for(size_t i=0; i<segments; ++i)
    {
        Cut &cut=cuts[i];
        const PointF &a=points[i];
        const PointF &b=points[i+1];

        cut.shown=clipSegment(a, b, view, cut.t0, cut.t1);
        // the original points where it is not cut, so joints are exact
        cut.p0=(cut.t0 == 0.0f)?a:PointF(a.x+(b.x-a.x)*cut.t0, a.y+(b.y-a.y)*cut.t0);
        cut.p1=(cut.t1 == 1.0f)?b:PointF(a.x+(b.x-a.x)*cut.t1, a.y+(b.y-a.y)*cut.t1);
    }

    Color color;

    if(link->isHovered())
        color=tokyonight::LinkHover.top;
    else if(link->isSelected())
        color=tokyonight::NodeSelected.border;
    else if(link->hasColor())
        color=link->getColor();
    else if(controls::Pin *from=link->getFrom())
        color=from->hasColor()?from->getColor():((from->getDirection() == controls::PinDirection::Input)?
            tokyonight::PinIn.top:tokyonight::PinOut.top);

    const int z=baseControl->getZIndex();
    const PointF at(float(bounds.x), float(bounds.y));
    bool colorSet=false;

    for(size_t i=0; i<slots; ++i)
    {
        if((i >= segments) || !cuts[i].shown)
        {
            hide(i);
            continue;
        }

        const Cut &cut=cuts[i];
        // a neighbour shares the joint only where neither is cut there
        const bool hasPrev=(i > 0) && cuts[i-1].shown && (cuts[i-1].t1 == 1.0f) && (cut.t0 == 0.0f);
        const bool hasNext=(i+1 < segments) && cuts[i+1].shown && (cuts[i+1].t0 == 0.0f) && (cut.t1 == 1.0f);
        const PointF p0(at.x+cut.p0.x, at.y+cut.p0.y);
        const PointF p1(at.x+cut.p1.x, at.y+cut.p1.y);
        const PointF prev=hasPrev?PointF(at.x+cuts[i-1].p0.x, at.y+cuts[i-1].p0.y):PointF();
        const PointF next=hasNext?PointF(at.x+cuts[i+1].p1.x, at.y+cuts[i+1].p1.y):PointF();
        Segment &drawn=m_segments[i];

        if(!all && drawn.valid && drawn.shown && (drawn.p0 == p0) && (drawn.p1 == p1)
            && (drawn.hasPrev == hasPrev) && (drawn.prev == prev) && (drawn.hasNext == hasNext)
            && (drawn.next == next) && (drawn.thickness == thickness) && (drawn.color == color)
            && (drawn.zIndex == z))
            continue;

        if(!colorSet)
        {
            renderer->setDrawColor(color);
            colorSet=true;
        }
        renderer->drawLine(m_primitives[i], p0, p1, thickness, z, hasPrev?&prev:nullptr,
            hasNext?&next:nullptr);
        drawn.valid=true;
        drawn.shown=true;
        drawn.p0=p0;
        drawn.p1=p1;
        drawn.hasPrev=hasPrev;
        drawn.prev=prev;
        drawn.hasNext=hasNext;
        drawn.next=next;
        drawn.thickness=thickness;
        drawn.color=color;
        drawn.zIndex=z;
    }
}


///////////////////////////////////////////////////////////////////////////
//lanes: what a LaneView's renderers share
namespace lanes
{

std::vector<size_t> inUse(const SlotList &list)
{
    return std::vector<size_t>(list.ids.begin(), list.ids.begin()+std::min(list.used, list.ids.size()));
}

void releaseList(renderer::Base *renderer, SlotList &list)
{
    for(size_t id : list.ids)
        renderer->releasePrimitive(id);
    list.ids.clear();
    list.drawn.clear();
    list.used=0;
    list.taken=0;
}

void Taker::take(SlotList &list, size_t used, size_t count)
{
    list.taken=used;
    list.ids.resize(count);
    // a slot new to the list holds nothing known
    list.drawn.assign(count, Slot());
    for(size_t &id : list.ids)
    {
        m_renderer->generatePrimitive(id);
        while(m_hasAbove && (id <= m_above))
        {
            m_below.push_back(id);
            m_renderer->generatePrimitive(id);
        }
    }
}

void Taker::finish()
{
    for(size_t id : m_below)
        m_renderer->releasePrimitive(id);
    m_below.clear();
}

void Painter::hide(size_t id, Slot &slot)
{
    if(m_all || !slot.valid || slot.shown)
        m_renderer->hidePrimitive(id);
    slot.valid=true;
    slot.shown=false;
}

void Painter::hideSpare(SlotList &list)
{
    for(size_t i=list.used; i<list.ids.size(); ++i)
        hide(list.ids[i], list.drawn[i]);
}

void Painter::drawRect(size_t id, Slot &slot, const Rect &rect, const tokyonight::Surface &surface, int zIndex,
    const Rect &clip)
{
    if(!m_all && slot.valid && slot.shown && !slot.line && (slot.rect == rect) && (slot.zIndex == zIndex)
        && sameSurface(slot.surface, surface) && (slot.clip == clip))
        return;

    m_renderer->setClipRegion(clip);
    m_renderer->drawRoundedRect(id, rect, surface.radius, surface.borderWidth, surface.top, surface.bottom,
        surface.border, zIndex);
    slot=Slot();
    slot.valid=true;
    slot.shown=true;
    slot.rect=rect;
    slot.surface=surface;
    slot.zIndex=zIndex;
    slot.clip=clip;
}

void Painter::drawSegment(size_t id, Slot &slot, const PointF &p0, const PointF &p1, const Color &color,
    int zIndex, const Rect &clip, float thickness)
{
    if(!m_all && slot.valid && slot.shown && slot.line && (slot.p0 == p0) && (slot.p1 == p1)
        && (slot.color == color) && (slot.thickness == thickness) && (slot.zIndex == zIndex) && (slot.clip == clip))
        return;

    m_renderer->setClipRegion(clip);
    m_renderer->setDrawColor(color);
    m_renderer->drawLine(id, p0, p1, thickness, zIndex);
    slot=Slot();
    slot.valid=true;
    slot.shown=true;
    slot.line=true;
    slot.p0=p0;
    slot.p1=p1;
    slot.color=color;
    slot.thickness=thickness;
    slot.zIndex=zIndex;
    slot.clip=clip;
}

void Painter::paintLanes(const controls::LaneView &view, const Rect &bounds, int z, int laneLayer, int gridLayer,
    const Rect &areaClip, const Rect &viewClip, SlotList &stripes, SlotList &grid)
{
    const Rect area=view.getBarArea();
    const Rect column=view.getCaptionColumnBounds();
    const PointF origin(float(bounds.x), float(bounds.y));
    const std::vector<controls::axis::Tick> &ticks=view.getTicks();
    const size_t laneCount=view.getLaneCount();

    for(size_t i=0; i<laneCount; ++i)
    {
        Rect lane;

        if((i%2 == 0) || !view.getLaneRect(i, lane))
        {
            hide(stripes.ids[i], stripes.drawn[i]);
            continue;
        }

        // across the caption column too
        const Rect stripe(bounds.x+column.x, bounds.y+lane.y, area.x+area.w-column.x, lane.h);

        drawRect(stripes.ids[i], stripes.drawn[i], stripe, tokyonight::TimelineLane, z+laneLayer, viewClip);
    }
    hideSpare(stripes);

    const float left=origin.x+float(area.x);
    const float top=origin.y+float(area.y);
    const float right=left+float(area.w);
    const float bottom=top+float(area.h);

    for(size_t i=0; i<ticks.size(); ++i)
    {
        const float x=origin.x+std::min(std::max(float(ticks[i].position), float(area.x)+0.5f),
            float(area.x+area.w)-0.5f);

        drawSegment(grid.ids[i], grid.drawn[i], PointF(x, top), PointF(x, bottom),
            tokyonight::TimelineGrid.top, z+gridLayer, areaClip);
    }
    drawSegment(grid.ids[ticks.size()], grid.drawn[ticks.size()],
        PointF(origin.x+float(column.x), top+0.5f), PointF(right, top+0.5f),
        tokyonight::TimelineAxis.top, z+gridLayer, viewClip);
    drawSegment(grid.ids[ticks.size()+1], grid.drawn[ticks.size()+1],
        PointF(left+0.5f, top), PointF(left+0.5f, bottom), tokyonight::TimelineAxis.top, z+gridLayer, areaClip);
    hideSpare(grid);
}

Rect clipTo(renderer::Base *renderer, const Rect &bounds, const Rect &rect)
{
    const Rect region=renderer->clipRegion();
    const Point &offset=renderer->getRenderOffset();
    const int x0=std::max(region.x, offset.x+bounds.x+rect.x);
    const int y0=std::max(region.y, offset.y+bounds.y+rect.y);
    const int x1=std::min(region.x+region.w, offset.x+bounds.x+rect.x+rect.w);
    const int y1=std::min(region.y+region.h, offset.y+bounds.y+rect.y+rect.h);

    return Rect(x0, y0, std::max(0, x1-x0), std::max(0, y1-y0));
}

}//namespace lanes

///////////////////////////////////////////////////////////////////////////
//Timeline
tokyonight::Surface Timeline::barSurface(const controls::TimelineBar &bar)
{
    tokyonight::Surface surface=tokyonight::TimelineBar;

    if(bar.hasColor)
    {
        surface.top=bar.color;
        surface.bottom=bar.color;
        return surface;
    }
    if(bar.surface.empty())
        return surface;

    const std::unordered_map<std::string, tokyonight::Surface *> &surfaces=tokyonight::surfaceRegistry();
    const auto found=surfaces.find(bar.surface);

    if(found != surfaces.end())
        return *found->second;

    // a name no theme knows draws as a missing surface
    surface.top=colors::Missing;
    surface.bottom=colors::Missing;
    surface.border=colors::MissingDark;
    return surface;
}

std::vector<size_t> Timeline::barPrimitives(size_t lane) const
{
    return (lane < m_bars.size()) ? inUse(m_bars[lane]) : std::vector<size_t>();
}

void Timeline::takeLists(renderer::Base *renderer, size_t laneCount, size_t grid, const std::vector<size_t> &bars)
{
    lanes::releaseList(renderer, m_lanes);
    lanes::releaseList(renderer, m_grid);
    for(SlotList &list : m_bars)
        lanes::releaseList(renderer, list);
    lanes::releaseList(renderer, m_hover);
    m_bars.resize(bars.size());

    lanes::Taker taker(renderer, !m_primitives.empty(), m_primitives.empty() ? 0 : m_primitives[0]);

    taker.take(m_lanes, laneCount, capacity(laneCount));
    taker.take(m_grid, grid, capacity(grid));
    for(size_t i=0; i<bars.size(); ++i)
        taker.take(m_bars[i], bars[i], capacity(bars[i]));
    // the hover's one slot, in front of every bar
    taker.take(m_hover, 1, 1);
    taker.finish();
}

void Timeline::remove(renderer::Base *renderer, controls::Base * /*baseControl*/)
{
    lanes::releaseList(renderer, m_lanes);
    lanes::releaseList(renderer, m_grid);
    for(SlotList &list : m_bars)
        lanes::releaseList(renderer, list);
    m_bars.clear();
    lanes::releaseList(renderer, m_hover);
    m_frame=Slot();
    m_drawnAll=false;
    releasePrimitives(renderer);
}

void Timeline::appendIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const
{
    ControlRegister<Timeline>::appendIds(primitiveIds, textIds);
    primitiveIds.insert(primitiveIds.end(), m_lanes.ids.begin(), m_lanes.ids.end());
    primitiveIds.insert(primitiveIds.end(), m_grid.ids.begin(), m_grid.ids.end());
    for(const SlotList &list : m_bars)
        primitiveIds.insert(primitiveIds.end(), list.ids.begin(), list.ids.end());
    primitiveIds.insert(primitiveIds.end(), m_hover.ids.begin(), m_hover.ids.end());
}

void Timeline::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::Timeline *timeline=static_cast<controls::Timeline *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();
    // A new rect, z, clip region or visibility reaches every slot: such a
    // frame marks the control's geometry, its visibility or its creation.
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const gweni::Rect area=timeline->getBarArea();
    const gweni::Rect column=timeline->getCaptionColumnBounds();
    const size_t laneCount=timeline->getLaneCount();
    const std::vector<controls::axis::Tick> &ticks=timeline->getTicks();
    // a line per tick, the top and the left axis lines
    const size_t gridCount=ticks.size()+2;

    // Nothing is taken while there is nothing to draw (hidden, or before a
    // layout gave it a bar area): a timeline built hidden takes its slots in
    // the order one built shown does.
    const bool drawing=baseControl->visible() && (area.w > 0) && (area.h > 0);
    bool retaken=false;

    if(drawing)
    {
        std::vector<size_t> barsNeed(laneCount);

        for(size_t i=0; i<laneCount; ++i)
            barsNeed[i]=timeline->getBarCount(i);

        auto outgrown=[](const SlotList &list, size_t count)
        {
            return (count > list.ids.size()) || (count < list.taken);
        };
        // a lane's bars shrink by half before its list is taken again, so a
        // bar removed now and then rewrites nothing else
        auto barsOutgrown=[](const SlotList &list, size_t count)
        {
            return (count > list.ids.size()) || (count*2 < list.taken);
        };
        bool retake=m_hover.ids.empty() || (m_bars.size() != laneCount)
            || outgrown(m_lanes, laneCount) || outgrown(m_grid, gridCount);

        for(size_t i=0; i<laneCount && !retake; ++i)
            retake=barsOutgrown(m_bars[i], barsNeed[i]);

        if(retake)
        {
            takeLists(renderer, laneCount, gridCount, barsNeed);
            retaken=true;
        }

        m_lanes.used=laneCount;
        m_grid.used=gridCount;
        for(size_t i=0; i<laneCount; ++i)
            m_bars[i].used=barsNeed[i];
        m_hover.used=1;
    }

    lanes::Painter painter(renderer, all);
    auto hide=[&](size_t id, Slot &slot) { painter.hide(id, slot); };

    // every slot of the lists, the frame's with \p frame
    auto each=[&](bool frame, auto &&func)
    {
        if(frame)
            func(m_primitives[0], m_frame);
        for(SlotList *list : {&m_lanes, &m_grid, &m_hover})
        {
            for(size_t i=0; i<list->ids.size(); ++i)
                func(list->ids[i], list->drawn[i]);
        }
        for(SlotList &list : m_bars)
        {
            for(size_t i=0; i<list.ids.size(); ++i)
                func(list.ids[i], list.drawn[i]);
        }
    };

    if(!baseControl->visible())
    {
        if(all)
            each(true, hide);
        else
        {
            // drawn again once shown, which marks the visibility
            each(true, [](size_t, Slot &slot) { slot.valid=false; });
        }
        m_drawnAll=false;
        return;
    }

    const gweni::Rect region=renderer->clipRegion();
    const gweni::Rect areaClip=lanes::clipTo(renderer, bounds, area);
    // the caption column and the bar area: the body's viewport
    const gweni::Rect viewClip=lanes::clipTo(renderer, bounds,
        gweni::Rect(column.x, area.y, area.x+area.w-column.x, area.h));

    auto drawRect=[&](size_t id, Slot &slot, const gweni::Rect &rect, const tokyonight::Surface &surface,
        int zIndex, const gweni::Rect &clip) { painter.drawRect(id, slot, rect, surface, zIndex, clip); };

    const int z=baseControl->getZIndex();

    drawRect(m_primitives[0], m_frame, bounds, tokyonight::TimelineFrame, z, region);

    // no bar area (not laid out yet, or too small): the frame alone
    if(!drawing)
    {
        each(false, hide);
        m_drawnAll=false;
        return;
    }

    // The lanes, the grid and the bars move only with what getBarsSerial()
    // counts or with the area's clip, and take new colours only with a theme
    // edit, which marks the text (ThemeEditor::applyToCanvas()): a hover,
    // which marks the background alone, leaves them as they are.
    const bool stale=all || retaken || !m_drawnAll || (timeline->getBarsSerial() != m_drawnSerial)
        || ((sc&controls::StateChange_Text) != 0)
        || !(areaClip == m_drawnAreaClip) || !(viewClip == m_drawnViewClip);

    if(stale)
    {
        painter.paintLanes(*timeline, bounds, z, LaneLayer, GridLayer, areaClip, viewClip, m_lanes, m_grid);

        for(size_t l=0; l<laneCount; ++l)
        {
            SlotList &list=m_bars[l];

            for(size_t i=0; i<list.used; ++i)
            {
                gweni::Rect rect;

                if(!timeline->getBarRect(l, i, rect))
                {
                    hide(list.ids[i], list.drawn[i]);
                    continue;
                }

                rect.x+=bounds.x;
                rect.y+=bounds.y;
                drawRect(list.ids[i], list.drawn[i], rect, barSurface(timeline->getBar(l, i)),
                    z+BarLayer+timeline->getOverlapLevel(l, i), areaClip);
            }
            painter.hideSpare(list);
        }

        m_drawnAll=true;
        m_drawnSerial=timeline->getBarsSerial();
        m_drawnAreaClip=areaClip;
        m_drawnViewClip=viewClip;
    }

    // the hover look over the hovered bar: its fill with the hover's blended
    // over it, as opaque as the bar, and the hover's border
    gweni::Rect hovered;

    if(timeline->getHoverRect(hovered))
    {
        const tokyonight::Surface &tint=tokyonight::TimelineBarHover;
        tokyonight::Surface look=barSurface(timeline->getBar(timeline->getHoverLane(), timeline->getHoverIndex()));
        auto over=[](const Color &under, const Color &top)
        {
            const int a=top.a;
            auto mix=[a](int u, int t) { return static_cast<unsigned char>((u*(255-a)+t*a+127)/255); };

            return Color(mix(under.r, top.r), mix(under.g, top.g), mix(under.b, top.b), under.a);
        };

        look.top=over(look.top, tint.top);
        look.bottom=over(look.bottom, tint.bottom);
        look.border=tint.border;
        look.borderWidth=tint.borderWidth;
        hovered.x+=bounds.x;
        hovered.y+=bounds.y;
        drawRect(m_hover.ids[0], m_hover.drawn[0], hovered, look, z+HoverLayer, areaClip);
    }
    else
        hide(m_hover.ids[0], m_hover.drawn[0]);
}

///////////////////////////////////////////////////////////////////////////
//Sequencer
namespace
{

// \p top's fill blended over \p under's by its alpha, \p under's alpha kept:
// a look as opaque as what it is drawn over.
gweni::Color blendOver(const gweni::Color &under, const gweni::Color &top)
{
    const int a=top.a;
    auto mix=[a](int u, int t) { return static_cast<unsigned char>((u*(255-a)+t*a+127)/255); };

    return gweni::Color(mix(under.r, top.r), mix(under.g, top.g), mix(under.b, top.b), under.a);
}

void tint(tokyonight::Surface &look, const tokyonight::Surface &by)
{
    look.top=blendOver(look.top, by.top);
    look.bottom=blendOver(look.bottom, by.bottom);
    look.border=by.border;
    look.borderWidth=by.borderWidth;
}

}//namespace

tokyonight::Surface Sequencer::clipLook(const controls::SequencerClip &clip, bool hovered)
{
    tokyonight::Surface look=tokyonight::SequencerClip;

    if(!clip.surface.empty())
    {
        const std::unordered_map<std::string, tokyonight::Surface *> &surfaces=tokyonight::surfaceRegistry();
        const auto found=surfaces.find(clip.surface);

        if(found != surfaces.end())
        {
            look=*found->second;
            look.radius=tokyonight::SequencerClip.radius;
        }
        else
        {
            // a name no theme knows draws as a missing surface
            look.top=colors::Missing;
            look.bottom=colors::Missing;
            look.border=colors::MissingDark;
        }
    }
    if(clip.selected)
        tint(look, tokyonight::SequencerClipSelected);
    if(hovered)
    {
        const tokyonight::Surface border=look;

        tint(look, tokyonight::SequencerClipHover);
        // a selected clip keeps its selection's border
        if(clip.selected)
        {
            look.border=border.border;
            look.borderWidth=border.borderWidth;
        }
    }
    return look;
}

tokyonight::Surface Sequencer::keyLook(const controls::SequencerKey &key, bool hovered)
{
    tokyonight::Surface look=key.selected ? tokyonight::SequencerKeySelected : tokyonight::SequencerKey;

    if(hovered)
    {
        const gweni::Color border=look.border;
        const float width=look.borderWidth;

        tint(look, tokyonight::SequencerClipHover);
        look.border=border;
        look.borderWidth=width;
    }
    // a disc: radius half its side
    look.radius=0.5f*float(controls::Sequencer::KeySize);
    return look;
}

std::vector<size_t> Sequencer::clipPrimitives(size_t track) const
{
    return (track < m_clips.size()) ? lanes::inUse(m_clips[track]) : std::vector<size_t>();
}

std::vector<size_t> Sequencer::keyPrimitives(size_t track) const
{
    return (track < m_keys.size()) ? lanes::inUse(m_keys[track]) : std::vector<size_t>();
}

std::vector<size_t> Sequencer::labelTexts() const
{
    std::vector<size_t> ids;

    for(const Label &label : m_labels)
    {
        if(label.shown)
            ids.push_back(label.id);
    }
    return ids;
}

void Sequencer::releaseAll(renderer::Base *renderer)
{
    lanes::releaseList(renderer, m_lanes);
    lanes::releaseList(renderer, m_grid);
    for(SlotList &list : m_clips)
        lanes::releaseList(renderer, list);
    for(SlotList &list : m_keys)
        lanes::releaseList(renderer, list);
    lanes::releaseList(renderer, m_marquee);
    lanes::releaseList(renderer, m_guide);
    lanes::releaseList(renderer, m_playhead);
}

void Sequencer::takeLists(renderer::Base *renderer, size_t laneCount, size_t grid, const std::vector<size_t> &clips,
    const std::vector<size_t> &keys)
{
    releaseAll(renderer);
    m_clips.resize(clips.size());
    m_keys.resize(keys.size());

    lanes::Taker taker(renderer, !m_primitives.empty(), m_primitives.empty() ? 0 : m_primitives[0]);

    taker.take(m_lanes, laneCount, lanes::capacity(laneCount));
    taker.take(m_grid, grid, lanes::capacity(grid));
    for(size_t i=0; i<clips.size(); ++i)
        taker.take(m_clips[i], clips[i], lanes::capacity(clips[i]));
    for(size_t i=0; i<keys.size(); ++i)
    {
        taker.take(m_keys[i], keys[i], lanes::capacity(keys[i]));
        // a track's keys share a layer, where the slot drawn first is what
        // shows: key i takes the list's i-th highest id, so a later key is
        // drawn before the earlier ones and in front of them, as the hit
        // test picks it (a key added later takes a lower id still)
        std::reverse(m_keys[i].ids.begin(), m_keys[i].ids.end());
    }
    // the overlays in front of every item
    taker.take(m_marquee, 1, 1);
    taker.take(m_guide, 1, 1);
    taker.take(m_playhead, 2, 2);
    taker.finish();
}

void Sequencer::remove(renderer::Base *renderer, controls::Base * /*baseControl*/)
{
    releaseAll(renderer);
    m_clips.clear();
    m_keys.clear();
    for(const Label &label : m_labels)
        renderer->releaseTextPrimitive(label.id);
    m_labels.clear();
    m_frame=Slot();
    m_drawnAll=false;
    m_drawnHovering=false;
    releasePrimitives(renderer);
}

void Sequencer::appendIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const
{
    ControlRegister<Sequencer>::appendIds(primitiveIds, textIds);
    for(const SlotList *list : {&m_lanes, &m_grid})
        primitiveIds.insert(primitiveIds.end(), list->ids.begin(), list->ids.end());
    for(const std::vector<SlotList> *lists : {&m_clips, &m_keys})
    {
        for(const SlotList &list : *lists)
            primitiveIds.insert(primitiveIds.end(), list.ids.begin(), list.ids.end());
    }
    for(const SlotList *list : {&m_marquee, &m_guide, &m_playhead})
        primitiveIds.insert(primitiveIds.end(), list->ids.begin(), list->ids.end());
    for(const Label &label : m_labels)
        textIds.push_back(label.id);
}

void Sequencer::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::Sequencer *seq=static_cast<controls::Sequencer *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const gweni::Rect area=seq->getBarArea();
    const gweni::Rect column=seq->getCaptionColumnBounds();
    const size_t trackCount=seq->getLaneCount();
    const std::vector<controls::axis::Tick> &ticks=seq->getTicks();
    const size_t gridCount=ticks.size()+2;
    const bool drawing=baseControl->visible() && (area.w > 0) && (area.h > 0);
    bool retaken=false;
    // the items that changed on their own since the last draw, taken every
    // frame (false: too many, everything drawn again)
    const bool listed=seq->takeChangedItems(m_changed);

    if(drawing)
    {
        std::vector<size_t> clipsNeed(trackCount);
        std::vector<size_t> keysNeed(trackCount);

        for(size_t i=0; i<trackCount; ++i)
        {
            clipsNeed[i]=seq->getClipCount(i);
            keysNeed[i]=seq->getKeyCount(i);
        }

        auto outgrown=[](const SlotList &list, size_t count)
        {
            return (count > list.ids.size()) || (count < list.taken);
        };
        // a track's items shrink by half before its list is taken again
        auto itemsOutgrown=[](const SlotList &list, size_t count)
        {
            return (count > list.ids.size()) || (count*2 < list.taken);
        };
        // the grid's slots are taken for as many ticks as the area's width
        // can show (chooseTicks() asks for a tick per 60 units at most, plus
        // the two axis lines), so a zoom or a pan, whose tick count moves,
        // takes none, and a width back is the slots it had
        const size_t gridRoom=std::max(gridCount, size_t(area.w/60)+4);
        bool retake=m_playhead.ids.empty() || (m_clips.size() != trackCount)
            || outgrown(m_lanes, trackCount) || outgrown(m_grid, gridRoom);

        for(size_t i=0; i<trackCount && !retake; ++i)
            retake=itemsOutgrown(m_clips[i], clipsNeed[i]) || itemsOutgrown(m_keys[i], keysNeed[i]);

        if(retake)
        {
            takeLists(renderer, trackCount, gridRoom, clipsNeed, keysNeed);
            retaken=true;
        }

        m_lanes.used=trackCount;
        m_grid.used=gridCount;
        for(size_t i=0; i<trackCount; ++i)
        {
            m_clips[i].used=clipsNeed[i];
            m_keys[i].used=keysNeed[i];
        }
        m_marquee.used=1;
        m_guide.used=1;
        m_playhead.used=2;
    }

    lanes::Painter painter(renderer, all);
    auto hide=[&](size_t id, Slot &slot) { painter.hide(id, slot); };
    auto hideLabels=[&](size_t from)
    {
        for(size_t i=from; i<m_labels.size(); ++i)
        {
            Label &label=m_labels[i];

            if(all || !label.valid || label.shown)
                renderer->hideText(label.id);
            label.valid=true;
            label.shown=false;
        }
    };
    auto each=[&](bool frame, auto &&func)
    {
        if(frame)
            func(m_primitives[0], m_frame);
        for(SlotList *list : {&m_lanes, &m_grid, &m_marquee, &m_guide, &m_playhead})
        {
            for(size_t i=0; i<list->ids.size(); ++i)
                func(list->ids[i], list->drawn[i]);
        }
        for(std::vector<SlotList> *lists : {&m_clips, &m_keys})
        {
            for(SlotList &list : *lists)
            {
                for(size_t i=0; i<list.ids.size(); ++i)
                    func(list.ids[i], list.drawn[i]);
            }
        }
    };

    if(!baseControl->visible())
    {
        if(all)
        {
            each(true, hide);
            hideLabels(0);
        }
        else
        {
            each(true, [](size_t, Slot &slot) { slot.valid=false; });
            for(Label &label : m_labels)
                label.valid=false;
        }
        m_drawnAll=false;
        return;
    }

    const gweni::Rect region=renderer->clipRegion();
    const gweni::Rect areaClip=lanes::clipTo(renderer, bounds, area);
    const gweni::Rect viewClip=lanes::clipTo(renderer, bounds,
        gweni::Rect(column.x, area.y, area.x+area.w-column.x, area.h));
    const PointF origin(float(bounds.x), float(bounds.y));
    const int z=baseControl->getZIndex();

    painter.drawRect(m_primitives[0], m_frame, bounds, tokyonight::TimelineFrame, z, region);

    if(!drawing)
    {
        each(false, hide);
        hideLabels(0);
        m_drawnAll=false;
        return;
    }

    const bool stale=all || retaken || !listed || !m_drawnAll || (seq->getItemsSerial() != m_drawnSerial)
        || ((sc&controls::StateChange_Text) != 0)
        || !(areaClip == m_drawnAreaClip) || !(viewClip == m_drawnViewClip);
    const bool hovering=seq->isHovering();
    const controls::SequencerItem hover=seq->getHoverItem();
    auto hovered=[&](controls::SequencerItem::Kind kind, size_t track, size_t index)
    {
        return hovering && hover == controls::SequencerItem(kind, track, index);
    };
    auto drawClip=[&](size_t track, size_t index)
    {
        SlotList &list=m_clips[track];
        gweni::Rect rect;

        ++m_itemsVisited;
        if(index >= list.used)
            return;
        if(!seq->getClipRect(track, index, rect))
        {
            hide(list.ids[index], list.drawn[index]);
            return;
        }
        rect.x+=bounds.x;
        rect.y+=bounds.y;
        painter.drawRect(list.ids[index], list.drawn[index], rect,
            clipLook(seq->getClip(track, index), hovered(controls::SequencerItem::Kind::Clip, track, index)),
            z+ClipLayer+seq->getOverlapLevel(track, index), areaClip);
    };
    auto drawKey=[&](size_t track, size_t index)
    {
        SlotList &list=m_keys[track];
        gweni::Rect rect;

        ++m_itemsVisited;
        if(index >= list.used)
            return;
        if(!seq->getKeyRect(track, index, rect))
        {
            hide(list.ids[index], list.drawn[index]);
            return;
        }
        rect.x+=bounds.x;
        rect.y+=bounds.y;
        painter.drawRect(list.ids[index], list.drawn[index], rect,
            keyLook(seq->getKey(track, index), hovered(controls::SequencerItem::Kind::Key, track, index)),
            z+KeyLayer, areaClip);
    };
    auto drawItem=[&](const controls::SequencerItem &item)
    {
        if(item.track >= trackCount)
            return;
        if(item.kind == controls::SequencerItem::Kind::Clip)
            drawClip(item.track, item.index);
        else
            drawKey(item.track, item.index);
    };

    if(stale)
    {
        painter.paintLanes(*seq, bounds, z, LaneLayer, GridLayer, areaClip, viewClip, m_lanes, m_grid);

        for(size_t t=0; t<trackCount; ++t)
        {
            for(size_t i=0; i<m_clips[t].used; ++i)
                drawClip(t, i);
            painter.hideSpare(m_clips[t]);
            for(size_t i=0; i<m_keys[t].used; ++i)
                drawKey(t, i);
            painter.hideSpare(m_keys[t]);
        }

        // the ruler's labels, a run each, taken as more show
        const std::vector<gweni::Rect> &rects=seq->getTickLabelRects();
        const gweni::Font &font=baseControl->getSkin()->getDefaultFont();
        const gweni::Color &color=baseControl->getSkin()->Colors.Timeline.AxisText;

        while(m_labels.size() < ticks.size())
        {
            Label label;

            renderer->generateTextPrimitive(label.id);
            m_labels.push_back(label);
        }
        for(size_t i=0; i<ticks.size() && i<rects.size(); ++i)
        {
            Label &label=m_labels[i];
            const gweni::Point pos(bounds.x+rects[i].x, bounds.y+rects[i].y);

            if(all || !label.valid || (label.text != ticks[i].label) || (label.pos.x != pos.x)
                || (label.pos.y != pos.y) || !(label.color == color) || (label.zIndex != z+1)
                || !(label.clip == region))
            {
                renderer->setClipRegion(region);
                renderer->setDrawColor(color);
                renderer->renderText(label.id, font, pos, z+1, ticks[i].label);
                label.text=ticks[i].label;
                label.pos=pos;
                label.color=color;
                label.zIndex=z+1;
                label.clip=region;
            }
            if(all || !label.valid || !label.shown)
            {
                renderer->showText(label.id);
                label.shown=true;
            }
            label.valid=true;
        }
        // the runs past the ticks given back, so a view or a width back has
        // the runs it had
        while(m_labels.size() > std::min(ticks.size(), rects.size()))
        {
            renderer->releaseTextPrimitive(m_labels.back().id);
            m_labels.pop_back();
        }

        m_drawnAll=true;
        m_drawnSerial=seq->getItemsSerial();
        m_drawnAreaClip=areaClip;
        m_drawnViewClip=viewClip;
    }
    else
    {
        // the items that changed, and the one the hover left and the one it
        // reached: what a drag, a selection or a hover frame writes, at any
        // count of items
        for(const controls::SequencerItem &item : m_changed)
            drawItem(item);
        if(hovering != m_drawnHovering || !(hover == m_drawnHover))
        {
            if(m_drawnHovering)
                drawItem(m_drawnHover);
            if(hovering)
                drawItem(hover);
        }
    }
    m_drawnHovering=hovering;
    m_drawnHover=hover;

    const float top=origin.y+float(area.y);
    const float bottom=top+float(area.h);

    // the marquee, over the clips and keys
    if(seq->marqueeActive() && seq->getMarqueeRect().w > 0 && seq->getMarqueeRect().h > 0)
    {
        gweni::Rect rect=seq->getMarqueeRect();
        const tokyonight::Surface &surface=tokyonight::SequencerMarquee;

        rect.x+=bounds.x;
        rect.y+=bounds.y;
        painter.drawRect(m_marquee.ids[0], m_marquee.drawn[0], rect, surface, z+MarqueeLayer, areaClip);
    }
    else
        hide(m_marquee.ids[0], m_marquee.drawn[0]);

    // the snap guide across the lanes
    double guide=0.0;

    if(seq->getSnapGuide(guide))
    {
        const float x=origin.x+float(std::lround(seq->xPosition(guide)))+0.5f;

        painter.drawSegment(m_guide.ids[0], m_guide.drawn[0], PointF(x, top), PointF(x, bottom),
            tokyonight::SequencerSnapGuide.top, z+GuideLayer, areaClip);
    }
    else
        hide(m_guide.ids[0], m_guide.drawn[0]);

    // the playhead: its line across the lanes and its head in the ruler,
    // while it is in view
    const double playheadX=seq->getPlayheadX();

    if(playheadX >= area.x-0.5 && playheadX <= area.x+area.w+0.5)
    {
        const int centre=static_cast<int>(std::lround(playheadX));
        const float x=origin.x+float(centre)+0.5f;
        const gweni::Color &color=tokyonight::SequencerPlayhead.top;
        const gweni::Rect head(bounds.x+centre-HeadWidth/2, bounds.y+area.y-HeadHeight, HeadWidth, HeadHeight);
        Slot &headSlot=m_playhead.drawn[1];

        painter.drawSegment(m_playhead.ids[0], m_playhead.drawn[0], PointF(x, top), PointF(x, bottom), color,
            z+PlayheadLayer, areaClip);
        if(all || !headSlot.valid || !headSlot.shown || !(headSlot.rect == head) || !(headSlot.color == color)
            || headSlot.zIndex != z+PlayheadLayer || !(headSlot.clip == region))
        {
            renderer->setClipRegion(region);
            renderer->drawIcon(m_playhead.ids[1], head, 7, 0, color, z+PlayheadLayer);
            headSlot=Slot();
            headSlot.valid=true;
            headSlot.shown=true;
            headSlot.rect=head;
            headSlot.color=color;
            headSlot.zIndex=z+PlayheadLayer;
            headSlot.clip=region;
        }
    }
    else
    {
        hide(m_playhead.ids[0], m_playhead.drawn[0]);
        hide(m_playhead.ids[1], m_playhead.drawn[1]);
    }
}

///////////////////////////////////////////////////////////////////////////
//Chart
size_t Chart::depthLayersOf(const controls::Base *control)
{
    const controls::Chart *chart=gweni_cast<controls::Chart>(const_cast<controls::Base *>(control));

    // the frame, the grid, the spans, a layer per series, one per area's
    // line, the markers and the crosshair
    size_t layers=size_t(SeriesLayer)+2;

    if(chart)
    {
        for(size_t i=0; i<chart->getSeriesCount(); ++i)
            layers+=controls::Chart::isAreaType(chart->getSeriesType(i)) ? 2 : 1;
    }
    return layers;
}

std::vector<size_t> Chart::seriesPrimitives(size_t series) const
{
    return (series < m_series.size()) ? inUse(m_series[series]) : std::vector<size_t>();
}

std::vector<size_t> Chart::areaLinePrimitives(size_t series) const
{
    return (series < m_areaLines.size()) ? inUse(m_areaLines[series]) : std::vector<size_t>();
}

std::vector<size_t> Chart::inUse(const SlotList &list)
{
    return std::vector<size_t>(list.ids.begin(), list.ids.begin()+std::min(list.used, list.ids.size()));
}

void Chart::takeLists(renderer::Base *renderer, size_t grid, size_t spans, const std::vector<size_t> &series,
    const std::vector<size_t> &areaLines, size_t markers)
{
    releaseList(renderer, m_grid);
    releaseList(renderer, m_spans);
    for(SlotList &list : m_series)
        releaseList(renderer, list);
    for(SlotList &list : m_areaLines)
        releaseList(renderer, list);
    releaseList(renderer, m_markers);
    releaseList(renderer, m_crosshair);
    m_series.resize(series.size());
    m_areaLines.resize(areaLines.size());

    // The bank hands out the lowest free id first, so what it gives back
    // goes up from list to list; one at or below the frame's is put aside
    // until every list is taken.
    const size_t frame=m_primitives.empty() ? 0 : m_primitives[0];
    std::vector<size_t> below;
    auto take=[&](SlotList &list, size_t used)
    {
        const size_t count=(&list == &m_crosshair) ? 1 : capacity(used);

        list.taken=used;
        list.ids.resize(count);
        // a slot new to the list holds nothing known
        list.drawn.assign(count, Slot());
        for(size_t &id : list.ids)
        {
            renderer->generatePrimitive(id);
            while(!m_primitives.empty() && (id <= frame))
            {
                below.push_back(id);
                renderer->generatePrimitive(id);
            }
        }
    };

    take(m_grid, grid);
    take(m_spans, spans);
    for(size_t i=0; i<series.size(); ++i)
        take(m_series[i], series[i]);
    // the areas' lines, in front of every series' fill
    for(size_t i=0; i<areaLines.size(); ++i)
        take(m_areaLines[i], areaLines[i]);
    take(m_markers, markers);
    // the crosshair's one slot, in front of everything
    take(m_crosshair, 1);

    for(size_t id : below)
        renderer->releasePrimitive(id);
}

void Chart::releaseList(renderer::Base *renderer, SlotList &list)
{
    for(size_t id : list.ids)
        renderer->releasePrimitive(id);
    list.ids.clear();
    list.drawn.clear();
    list.used=0;
    list.taken=0;
}

void Chart::remove(renderer::Base *renderer, controls::Base * /*baseControl*/)
{
    releaseList(renderer, m_grid);
    releaseList(renderer, m_spans);
    for(SlotList &list : m_series)
        releaseList(renderer, list);
    m_series.clear();
    for(SlotList &list : m_areaLines)
        releaseList(renderer, list);
    m_areaLines.clear();
    releaseList(renderer, m_markers);
    releaseList(renderer, m_crosshair);
    m_frame=Slot();
    releasePrimitives(renderer);
}

void Chart::appendIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const
{
    ControlRegister<Chart>::appendIds(primitiveIds, textIds);
    primitiveIds.insert(primitiveIds.end(), m_grid.ids.begin(), m_grid.ids.end());
    primitiveIds.insert(primitiveIds.end(), m_spans.ids.begin(), m_spans.ids.end());
    for(const SlotList &list : m_series)
        primitiveIds.insert(primitiveIds.end(), list.ids.begin(), list.ids.end());
    for(const SlotList &list : m_areaLines)
        primitiveIds.insert(primitiveIds.end(), list.ids.begin(), list.ids.end());
    primitiveIds.insert(primitiveIds.end(), m_markers.ids.begin(), m_markers.ids.end());
    primitiveIds.insert(primitiveIds.end(), m_crosshair.ids.begin(), m_crosshair.ids.end());
}

void Chart::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::Chart *chart=static_cast<controls::Chart *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();
    // A new rect, z, clip region or visibility reaches every slot: such a
    // frame marks the control's geometry, its visibility or its creation.
    // Any other draws only what differs from what the slot holds.
    // drawn at other opacity levels: every slot again
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    const bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry)) != 0;
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const gweni::Rect plot=chart->getPlotBounds();
    const PointF origin(float(bounds.x), float(bounds.y));
    const float left=origin.x+float(plot.x);
    const float top=origin.y+float(plot.y);
    const float right=left+float(plot.w);
    const float bottom=top+float(plot.h);
    const bool hasPlot=(plot.w > 0) && (plot.h > 0);

    // the grid's lines: each shown value axis's ticks with its grid on, the
    // x ticks with the x grid on, then the line along the plot's bottom,
    // each inside the plot's units
    struct GridLine
    {
        PointF p0;
        PointF p1;
        Color color;
    };
    std::vector<GridLine> lines;

    if(hasPlot)
    {
        const Color grid=tokyonight::ChartGrid.top;

        for(controls::ChartAxisSide side : {controls::ChartAxisSide::Left, controls::ChartAxisSide::Right})
        {
            if(!chart->isYAxisShown(side) || !chart->getYGrid(side))
                continue;
            for(const controls::axis::Tick &tick : chart->getYTicks(side))
            {
                const float y=origin.y+std::min(std::max(float(tick.position), float(plot.y)+0.5f),
                    float(plot.y+plot.h)-0.5f);

                // the axis line is there
                if(y > bottom-1.0f)
                    continue;
                lines.push_back({PointF(left, y), PointF(right, y), grid});
            }
        }
        if(chart->getXGrid())
        {
            for(const controls::axis::Tick &tick : chart->getXTicks())
            {
                const float x=origin.x+std::min(std::max(float(tick.position), float(plot.x)+0.5f),
                    float(plot.x+plot.w)-0.5f);

                lines.push_back({PointF(x, top), PointF(x, bottom), grid});
            }
        }
        lines.push_back({PointF(left, bottom-0.5f), PointF(right, bottom-0.5f), tokyonight::ChartAxis.top});
    }

    // the lists follow the chart: the grid's lines, and per series its bars
    // or its segments
    const size_t seriesCount=chart->getSeriesCount();

    // Taken back to front (grid, spans, series, markers, crosshair), so the
    // lists made on the frame the chart is first drawn draw what is behind
    // first: a translucent span over the grid, a line's anti-aliased rim over
    // both. A slot drawn earlier at a higher z writes depth that a slot
    // behind it, drawn later, cannot pass. So nothing is taken while there is
    // nothing to draw (hidden, or before a layout gave it a plot): a chart
    // built hidden takes its slots in the order one built shown does.
    const bool drawing=baseControl->visible() && hasPlot;

    if(drawing)
    {
        std::vector<size_t> &seriesNeed=m_seriesNeed;
        std::vector<size_t> &lineNeed=m_lineNeed;

        seriesNeed.assign(seriesCount, 0);
        lineNeed.assign(seriesCount, 0);

        for(size_t i=0; i<seriesCount; ++i)
        {
            const controls::ChartSeriesType type=chart->getSeriesType(i);
            const bool bars=(type == controls::ChartSeriesType::Bar) || (type == controls::ChartSeriesType::StackedBar);
            const size_t vertices=chart->getVertexCount(i);
            const size_t segments=vertices > 1 ? vertices-1 : 0;

            // an area's fill in its list, its line in its line's
            if(controls::Chart::isAreaType(type))
            {
                seriesNeed[i]=chart->getAreaSegmentCount(i);
                lineNeed[i]=segments;
            }
            else
                seriesNeed[i]=bars ? chart->getSeriesPoints(i).size() : segments;
        }

        // A new series' list, or one slot more than a list has, would come
        // after the lists in front of it; and a list needing fewer than it
        // was taken for (a series gone, a resize back to fewer grid lines)
        // keeps capacity it no longer needs. Either way every list is taken
        // again, as a chart built with what it draws now would take them, so
        // a round trip gives the same slots back. A list growing a slot at a
        // time, or one losing and gaining one (a sliding window), is taken
        // again only once per half again.
        auto outgrown=[](const SlotList &list, size_t count)
        {
            return (count > list.ids.size()) || (count < list.taken);
        };
        bool retake=m_crosshair.ids.empty() || (m_series.size() != seriesCount)
            || outgrown(m_grid, lines.size()) || outgrown(m_spans, chart->getSpanCount())
            || outgrown(m_markers, chart->getMarkerCount());

        for(size_t i=0; i<seriesCount && !retake; ++i)
            retake=outgrown(m_series[i], seriesNeed[i]) || outgrown(m_areaLines[i], lineNeed[i]);

        if(retake)
            takeLists(renderer, lines.size(), chart->getSpanCount(), seriesNeed, lineNeed, chart->getMarkerCount());

        m_grid.used=lines.size();
        m_spans.used=chart->getSpanCount();
        for(size_t i=0; i<seriesCount; ++i)
        {
            m_series[i].used=seriesNeed[i];
            m_areaLines[i].used=lineNeed[i];
        }
        m_markers.used=chart->getMarkerCount();
        m_crosshair.used=1;
    }

    auto hide=[&](size_t id, Slot &slot)
    {
        if(all || !slot.valid || slot.shown)
            renderer->hidePrimitive(id);
        slot.valid=true;
        slot.shown=false;
    };
    // a list's spare slots, past the ones in use
    auto hideSpare=[&](SlotList &list)
    {
        for(size_t i=list.used; i<list.ids.size(); ++i)
            hide(list.ids[i], list.drawn[i]);
    };

    // every slot of the lists, the frame's with \p frame
    auto each=[&](bool frame, auto &&func)
    {
        if(frame)
            func(m_primitives[0], m_frame);
        for(SlotList *list : {&m_grid, &m_spans, &m_markers, &m_crosshair})
        {
            for(size_t i=0; i<list->ids.size(); ++i)
                func(list->ids[i], list->drawn[i]);
        }
        for(std::vector<SlotList> *lists : {&m_series, &m_areaLines})
        {
            for(SlotList &list : *lists)
            {
                for(size_t i=0; i<list.ids.size(); ++i)
                    func(list.ids[i], list.drawn[i]);
            }
        }
    };

    if(!baseControl->visible())
    {
        if(all)
            each(true, hide);
        else
        {
            // drawn again once shown, which marks the visibility
            each(true, [](size_t, Slot &slot) { slot.valid=false; });
        }
        return;
    }

    const gweni::Rect region=renderer->clipRegion();
    const gweni::Point &offset=renderer->getRenderOffset();
    gweni::Rect plotClip;

    // the plot at the render offset, cut to the control's own region
    {
        const int x0=std::max(region.x, offset.x+bounds.x+plot.x);
        const int y0=std::max(region.y, offset.y+bounds.y+plot.y);
        const int x1=std::min(region.x+region.w, offset.x+bounds.x+plot.x+plot.w);
        const int y1=std::min(region.y+region.h, offset.y+bounds.y+plot.y+plot.h);

        plotClip=gweni::Rect(x0, y0, std::max(0, x1-x0), std::max(0, y1-y0));
    }

    auto drawRect=[&](size_t id, Slot &slot, const gweni::Rect &rect, const tokyonight::Surface &surface,
        int zIndex, const gweni::Rect &clip)
    {
        if(!all && slot.valid && slot.shown && !slot.line && !slot.trapezoid && (slot.rect == rect) && (slot.zIndex == zIndex)
            && sameSurface(slot.surface, surface) && (slot.clip == clip))
            return;

        renderer->setClipRegion(clip);
        renderer->drawRoundedRect(id, rect, surface.radius, surface.borderWidth, surface.top, surface.bottom,
            surface.border, zIndex);
        slot=Slot();
        slot.valid=true;
        slot.shown=true;
        slot.rect=rect;
        slot.surface=surface;
        slot.zIndex=zIndex;
        slot.clip=clip;
    };
    auto drawSegment=[&](size_t id, Slot &slot, const PointF &p0, const PointF &p1, const PointF *prev,
        const PointF *next, float thickness, const Color &color, int zIndex, const gweni::Rect &clip)
    {
        const bool hasPrev=(prev != nullptr);
        const bool hasNext=(next != nullptr);
        const PointF prevPoint=hasPrev ? *prev : PointF();
        const PointF nextPoint=hasNext ? *next : PointF();

        if(!all && slot.valid && slot.shown && slot.line && (slot.p0 == p0) && (slot.p1 == p1)
            && (slot.hasPrev == hasPrev) && (slot.prev == prevPoint) && (slot.hasNext == hasNext)
            && (slot.next == nextPoint) && (slot.thickness == thickness) && (slot.color == color)
            && (slot.zIndex == zIndex) && (slot.clip == clip))
            return;

        renderer->setClipRegion(clip);
        renderer->setDrawColor(color);
        renderer->drawLine(id, p0, p1, thickness, zIndex, prev, next);
        slot=Slot();
        slot.valid=true;
        slot.shown=true;
        slot.line=true;
        slot.p0=p0;
        slot.p1=p1;
        slot.hasPrev=hasPrev;
        slot.prev=prevPoint;
        slot.hasNext=hasNext;
        slot.next=nextPoint;
        slot.thickness=thickness;
        slot.color=color;
        slot.zIndex=zIndex;
        slot.clip=clip;
    };

    const int z=baseControl->getZIndex();

    drawRect(m_primitives[0], m_frame, bounds, tokyonight::ChartFrame, z, region);

    // no plot (not laid out yet, or too small): the frame alone
    if(!drawing)
    {
        each(false, hide);
        return;
    }

    for(size_t i=0; i<lines.size(); ++i)
        drawSegment(m_grid.ids[i], m_grid.drawn[i], lines[i].p0, lines[i].p1, nullptr, nullptr, 1.0f,
            lines[i].color, z+GridLayer, plotClip);
    hideSpare(m_grid);

    // the spans, under the series
    for(size_t i=0; i<m_spans.used; ++i)
    {
        gweni::Rect rect;

        if(!chart->getSpanRect(i, rect))
        {
            hide(m_spans.ids[i], m_spans.drawn[i]);
            continue;
        }
        rect.x+=bounds.x;
        rect.y+=bounds.y;
        drawRect(m_spans.ids[i], m_spans.drawn[i], rect, tokyonight::ChartSpan, z+SpanLayer, plotClip);
    }
    hideSpare(m_spans);

    // A line's (or an area's line's) segments in \p list, each drawn with its
    // neighbours, at \p zIndex in the series' colour and thickness.
    auto drawPolyline=[&](size_t s, SlotList &list, int zIndex, const Color &color)
    {
        // a line's segments, each cut to the plot widened by the stroke and a
        // unit, so a cut end lies outside the plot's clip; cut in doubles,
        // which hold a point far out of range exactly enough
        const size_t segments=list.used;
        const float thickness=chart->getSeriesLineThickness(s);
        const double margin=double(thickness)+2.0;
        const double box[4]={double(left)-margin, double(right)+margin, double(top)-margin, double(bottom)+margin};
        std::vector<double> xs(segments+1);
        std::vector<double> ys(segments+1);
        std::vector<char> finite(segments+1);

        for(size_t i=0; i<xs.size(); ++i)
        {
            finite[i]=chart->getVertex(s, i, xs[i], ys[i]) && std::isfinite(xs[i]);
            xs[i]+=origin.x;
            ys[i]+=origin.y;
        }

        struct Cut
        {
            bool shown=false;
            double t0=0.0;
            double t1=1.0;
            PointF p0;
            PointF p1;
        };
        std::vector<Cut> cuts(segments);

        for(size_t i=0; i<segments; ++i)
        {
            Cut &cut=cuts[i];

            if(!finite[i] || !finite[i+1])
                continue;

            // Liang-Barsky, as clipSegment, noting which side cuts each end
            const double dx=xs[i+1]-xs[i];
            const double dy=ys[i+1]-ys[i];
            const double p[4]={-dx, dx, -dy, dy};
            const double q[4]={xs[i]-box[0], box[1]-xs[i], ys[i]-box[2], box[3]-ys[i]};
            int side0=-1;
            int side1=-1;
            bool inside=true;

            for(int k=0; k<4 && inside; ++k)
            {
                if(p[k] == 0.0)
                {
                    inside=(q[k] >= 0.0);
                    continue;
                }

                const double t=q[k]/p[k];

                if(p[k] < 0.0 && t > cut.t0)
                {
                    cut.t0=t;
                    side0=k;
                }
                else if(p[k] > 0.0 && t < cut.t1)
                {
                    cut.t1=t;
                    side1=k;
                }
            }
            cut.shown=inside && (cut.t0 <= cut.t1);

            // A cut end is on its side, the other coordinate worked out from
            // the end nearer the plot: from a point far out of range, a + t*d
            // would cancel what a double holds of it.
            const bool fromFirst=std::max(std::fabs(xs[i]), std::fabs(ys[i]))
                <= std::max(std::fabs(xs[i+1]), std::fabs(ys[i+1]));
            const double ex=fromFirst ? xs[i] : xs[i+1];
            const double ey=fromFirst ? ys[i] : ys[i+1];
            auto onSide=[&](int side) -> PointF
            {
                if(side < 2)
                    return PointF(float(box[side]), float(ey+(box[side]-ex)*dy/dx));
                return PointF(float(ex+(box[side]-ey)*dx/dy), float(box[side]));
            };

            // the original points where it is not cut, so joints are exact
            cut.p0=(side0 < 0) ? PointF(float(xs[i]), float(ys[i])) : onSide(side0);
            cut.p1=(side1 < 0) ? PointF(float(xs[i+1]), float(ys[i+1])) : onSide(side1);
        }

        for(size_t i=0; i<segments; ++i)
        {
            const Cut &cut=cuts[i];

            if(!cut.shown)
            {
                hide(list.ids[i], list.drawn[i]);
                continue;
            }

            // a neighbour shares the joint only where neither is cut there
            const bool hasPrev=(i > 0) && cuts[i-1].shown && (cuts[i-1].t1 == 1.0) && (cut.t0 == 0.0);
            const bool hasNext=(i+1 < segments) && cuts[i+1].shown && (cuts[i+1].t0 == 0.0) && (cut.t1 == 1.0);
            const PointF prev=hasPrev ? cuts[i-1].p0 : PointF();
            const PointF next=hasNext ? cuts[i+1].p1 : PointF();

            drawSegment(list.ids[i], list.drawn[i], cut.p0, cut.p1, hasPrev ? &prev : nullptr,
                hasNext ? &next : nullptr, thickness, color, zIndex, plotClip);
        }
    };

    auto drawTrapezoid=[&](size_t id, Slot &slot, const float edges[6], const Color &color, int zIndex,
        const gweni::Rect &clip)
    {
        if(!all && slot.valid && slot.shown && slot.trapezoid && (slot.p0 == PointF(edges[0], edges[2]))
            && (slot.p1 == PointF(edges[1], edges[3])) && (slot.prev == PointF(edges[4], edges[5]))
            && (slot.color == color) && (slot.zIndex == zIndex) && (slot.clip == clip))
            return;

        renderer->setClipRegion(clip);
        renderer->drawTrapezoid(id, edges[0], edges[1], edges[2], edges[3], edges[4], edges[5], color, zIndex);
        slot=Slot();
        slot.valid=true;
        slot.shown=true;
        slot.trapezoid=true;
        slot.p0=PointF(edges[0], edges[2]);
        slot.p1=PointF(edges[1], edges[3]);
        slot.prev=PointF(edges[4], edges[5]);
        slot.color=color;
        slot.zIndex=zIndex;
        slot.clip=clip;
    };

    // an area's line's layer, in front of every series' fill
    size_t areaRank=0;

    for(size_t s=0; s<seriesCount; ++s)
    {
        SlotList &list=m_series[s];
        const bool shown=chart->isSeriesVisible(s) && hasPlot;
        const int zIndex=z+SeriesLayer+int(s);
        const tokyonight::Surface &surface=tokyonight::chartSeries(chart->getSeriesColorIndex(s));
        const controls::ChartSeriesType type=chart->getSeriesType(s);
        const bool area=controls::Chart::isAreaType(type);
        SlotList &lineList=m_areaLines[s];
        const int lineZ=z+SeriesLayer+int(seriesCount)+int(areaRank);

        if(area)
            ++areaRank;
        hideSpare(list);
        hideSpare(lineList);
        if(!shown)
        {
            for(SlotList *one : {&list, &lineList})
            {
                for(size_t i=0; i<one->used; ++i)
                    hide(one->ids[i], one->drawn[i]);
            }
            continue;
        }

        if((type == controls::ChartSeriesType::Bar) || (type == controls::ChartSeriesType::StackedBar))
        {
            for(size_t i=0; i<list.used; ++i)
            {
                gweni::Rect rect;

                if(!chart->getBarRect(s, i, rect))
                {
                    hide(list.ids[i], list.drawn[i]);
                    continue;
                }
                rect.x+=bounds.x;
                rect.y+=bounds.y;
                drawRect(list.ids[i], list.drawn[i], rect, surface, zIndex, plotClip);
            }
            continue;
        }

        if(!area)
        {
            drawPolyline(s, list, zIndex, surface.top);
            continue;
        }

        // an area's fill, a slot per segment: a step's rect in whole units cut
        // to the plot, or a trapezoid cut along its edges to a box a little
        // wider than the plot (exact: they are straight), its heights held
        // AreaReach units past the plot so its quad stays in range
        const tokyonight::Surface &fill=tokyonight::chartArea(chart->getSeriesColorIndex(s));
        const bool step=controls::Chart::isStepType(type);
        const double boxLeft=double(left)-2.0;
        const double boxRight=double(right)+2.0;
        const double reachTop=double(top)-AreaReach;
        const double reachBottom=double(bottom)+AreaReach;

        for(size_t i=0; i<list.used; ++i)
        {
            double x0, x1, top0, top1, base0, base1;

            if(!chart->getAreaSegment(s, i, x0, x1, top0, top1, base0, base1))
            {
                hide(list.ids[i], list.drawn[i]);
                continue;
            }
            x0+=origin.x;
            x1+=origin.x;
            top0+=origin.y;
            top1+=origin.y;
            base0+=origin.y;
            base1+=origin.y;

            if(step)
            {
                const auto unit=[](double v, double lo, double hi)
                {
                    return int(std::lround(std::min(std::max(v, lo), hi)));
                };
                const int rx0=unit(x0, left, right);
                const int rx1=unit(x1, left, right);
                const int ry0=unit(std::min(top0, base0), top, bottom);
                const int ry1=unit(std::max(top0, base0), top, bottom);

                if(rx1 <= rx0 || ry1 <= ry0)
                {
                    hide(list.ids[i], list.drawn[i]);
                    continue;
                }
                drawRect(list.ids[i], list.drawn[i], gweni::Rect(rx0, ry0, rx1-rx0, ry1-ry0), fill, zIndex,
                    plotClip);
                continue;
            }

            if(!(x1 > x0) || x1 <= boxLeft || x0 >= boxRight)
            {
                hide(list.ids[i], list.drawn[i]);
                continue;
            }

            // an end outside the box is moved to it along both edges
            const double dx=x1-x0;
            const double topSlope=(top1-top0)/dx;
            const double baseSlope=(base1-base0)/dx;

            if(x0 < boxLeft)
            {
                top0+=topSlope*(boxLeft-x0);
                base0+=baseSlope*(boxLeft-x0);
                x0=boxLeft;
            }
            if(x1 > boxRight)
            {
                top1-=topSlope*(x1-boxRight);
                base1-=baseSlope*(x1-boxRight);
                x1=boxRight;
            }

            const auto held=[&](double y) { return float(std::min(std::max(y, reachTop), reachBottom)); };
            const float edges[6]={float(x0), float(x1), held(top0), held(top1), held(base0), held(base1)};

            drawTrapezoid(list.ids[i], list.drawn[i], edges, fill.top, zIndex, plotClip);
        }
        drawPolyline(s, lineList, lineZ, surface.top);
    }

    // the markers, in front of every series
    const int markerZ=z+SeriesLayer+int(seriesCount)+int(areaRank);

    for(size_t i=0; i<m_markers.used; ++i)
    {
        PointF lineTop;
        PointF lineBottom;

        if(!hasPlot || !chart->getMarkerLine(i, lineTop, lineBottom))
        {
            hide(m_markers.ids[i], m_markers.drawn[i]);
            continue;
        }
        drawSegment(m_markers.ids[i], m_markers.drawn[i], PointF(origin.x+lineTop.x, origin.y+lineTop.y),
            PointF(origin.x+lineBottom.x, origin.y+lineBottom.y), nullptr, nullptr, 1.0f,
            tokyonight::ChartMarker.top, markerZ, plotClip);
    }
    hideSpare(m_markers);

    // the crosshair at the hovered x, in front of the markers
    {
        PointF lineTop;
        PointF lineBottom;

        if(!hasPlot || !chart->getCrosshairLine(lineTop, lineBottom))
            hide(m_crosshair.ids[0], m_crosshair.drawn[0]);
        else
            drawSegment(m_crosshair.ids[0], m_crosshair.drawn[0], PointF(origin.x+lineTop.x, origin.y+lineTop.y),
                PointF(origin.x+lineBottom.x, origin.y+lineBottom.y), nullptr, nullptr, 1.0f,
                tokyonight::ChartCrosshair.top, markerZ+1, plotClip);
    }

    renderer->setClipRegion(region);
}


///////////////////////////////////////////////////////////////////////////
//CurvePlot
size_t CurvePlot::slotsForShape(Curve::SpanShape shape)
{
    switch(shape)
    {
    case Curve::SpanShape::Constant:
        return 2;
    case Curve::SpanShape::Linear:
        return 1;
    case Curve::SpanShape::Hermite:
        break;
    }
    return size_t(MaxHermiteSegments);
}

int CurvePlot::segmentsFor(Curve::SpanShape shape, float chord)
{
    switch(shape)
    {
    case Curve::SpanShape::Constant:
        return 2;
    case Curve::SpanShape::Linear:
        return 1;
    case Curve::SpanShape::Hermite:
        break;
    }
    if(!std::isfinite(chord))
        return MaxHermiteSegments;
    return std::min(MaxHermiteSegments, std::max(MinHermiteSegments, int(std::ceil(chord/SegmentLength))));
}

size_t CurvePlot::depthLayersOf(const controls::Base *control)
{
    const auto *plot=gweni_cast<controls::internal::CurvePlot>(const_cast<controls::Base *>(control));
    const controls::CurveEditor *editor=plot?plot->getEditor():nullptr;

    return FixedLayers+(editor?editor->curveCount():0);
}

std::vector<size_t> CurvePlot::spanPrimitives(size_t curve, size_t span) const
{
    if((curve >= m_curves.size()) || (span >= m_curves[curve].spans.size()))
        return {};
    return m_curves[curve].spans[span].ids;
}

std::vector<size_t> CurvePlot::extensionPrimitives(size_t curve) const
{
    if(curve >= m_curves.size())
        return {};
    return {m_curves[curve].ext[0], m_curves[curve].ext[1]};
}

size_t CurvePlot::keyPrimitive(size_t curve, size_t key) const
{
    if((curve >= m_curves.size()) || (key >= m_curves[curve].keys.size()))
        return 0;
    return m_curves[curve].keys[key].id;
}

std::vector<size_t> CurvePlot::handlePrimitives(size_t curve, size_t key) const
{
    if((curve >= m_curves.size()) || (key >= m_curves[curve].keys.size()))
        return {};

    const size_t set=m_curves[curve].keys[key].handles;

    if(set >= m_handles.size())
        return {};
    return std::vector<size_t>(m_handles[set].ids, m_handles[set].ids+4);
}

std::vector<size_t> CurvePlot::marqueePrimitives() const
{
    if(!m_taken)
        return {};
    return {m_fill, m_outline[0], m_outline[1], m_outline[2], m_outline[3]};
}

std::vector<size_t> CurvePlot::labelTexts() const
{
    std::vector<size_t> ids;

    for(const Label &label : m_labels)
        ids.push_back(label.id);
    return ids;
}

std::vector<size_t> CurvePlot::takenOrder() const
{
    return m_order;
}

void CurvePlot::appendIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const
{
    ControlRegister<CurvePlot>::appendIds(primitiveIds, textIds);
    if(m_taken)
    {
        // every id but the background's, which the base appended
        primitiveIds.insert(primitiveIds.end(), m_order.begin()+1, m_order.end());
    }
    for(const Label &label : m_labels)
        textIds.push_back(label.id);
}

void CurvePlot::releaseAll(renderer::Base *renderer)
{
    if(m_taken)
    {
        // m_order holds every id takeAll() took, spare ones included
        for(size_t i=1; i<m_order.size(); ++i)
            renderer->releasePrimitive(m_order[i]);
    }
    m_order.clear();
    m_grid=List();
    m_curves.clear();
    m_guide=0;
    m_guideDrawn=Slot();
    m_handles.clear();
    m_fill=0;
    m_fillDrawn=Slot();
    for(int i=0; i<4; ++i)
    {
        m_outline[i]=0;
        m_outlineDrawn[i]=Slot();
    }
    m_taken=false;
}

void CurvePlot::remove(renderer::Base *renderer, controls::Base * /*baseControl*/)
{
    releaseAll(renderer);
    for(const Label &label : m_labels)
        renderer->releaseTextPrimitive(label.id);
    m_labels.clear();
    m_background=Slot();
    releasePrimitives(renderer);
}

// The most grid lines a plot of this size draws on each axis and step: one
// more than the intervals controls::axis::niceStep() cuts its span into, and one of
// slack.
static size_t curveGridLines(float length, float gap)
{
    return size_t(std::max(1, int(length/gap)))+2;
}

void CurvePlot::takeAll(renderer::Base *renderer, const controls::CurveEditor *editor)
{
    releaseAll(renderer);

    const float width=float(m_plotSize.x);
    const float height=float(m_plotSize.y);
    // the bank hands out the lowest free id first, so what it gives goes up
    // from list to list; one at or below the background's is put aside until
    // every list is taken (Chart's rule)
    const size_t frame=m_primitives[0];
    std::vector<size_t> below;
    // a slot freshly taken is all zero bytes: hidden
    Slot hidden;

    hidden.valid=true;
    m_order.push_back(frame);

    auto take=[&]()
    {
        size_t id;

        renderer->generatePrimitive(id);
        while(id <= frame)
        {
            below.push_back(id);
            renderer->generatePrimitive(id);
        }
        m_order.push_back(id);
        return id;
    };

    const size_t grid=curveGridLines(width, GridMinGap)+curveGridLines(width, LabelGapX)
        +curveGridLines(height, GridMinGap)+curveGridLines(height, LabelGapY);

    for(size_t i=0; i<grid; ++i)
        m_grid.ids.push_back(take());
    m_grid.drawn.assign(grid, hidden);
    m_fill=take();
    m_fillDrawn=hidden;

    const size_t curves=editor->curveCount();

    m_curves.assign(curves, CurveSlots());
    for(size_t c=0; c<curves; ++c)
    {
        const Curve &curve=*editor->getCurve(c);
        CurveSlots &slots=m_curves[c];
        size_t need=0;

        slots.ext[0]=take();
        slots.ext[1]=take();
        slots.extDrawn[0]=hidden;
        slots.extDrawn[1]=hidden;
        slots.spans.resize(curve.spanCount());
        for(size_t k=0; k<curve.spanCount(); ++k)
        {
            Span &span=slots.spans[k];
            const size_t count=slotsForShape(curve.spanShape(k));

            for(size_t i=0; i<count; ++i)
                span.ids.push_back(take());
            span.drawn.assign(count, hidden);
            need+=count;
        }
        // spare for the spans a few edits add or reshape
        for(size_t i=0, spare=std::max<size_t>(need/8, 4*MaxHermiteSegments); i<spare; ++i)
            slots.segmentSpare.push_back(take());
    }
    m_guide=take();
    m_guideDrawn=hidden;
    for(size_t c=0; c<curves; ++c)
    {
        const Curve &curve=*editor->getCurve(c);
        CurveSlots &slots=m_curves[c];

        slots.keys.resize(curve.keyCount());
        for(Key &key : slots.keys)
        {
            key.id=take();
            key.drawn=hidden;
        }
        for(size_t i=0, spare=std::max<size_t>(curve.keyCount()/8, 16); i<spare; ++i)
            slots.keySpare.push_back(take());
    }

    // the handle sets: every set's stems, then every set's discs, in front
    const size_t shown=editor->shownHandleCount();

    m_handles.assign(std::max<size_t>(4, shown+shown/2), HandleSet());
    for(HandleSet &set : m_handles)
    {
        set.ids[0]=take();
        set.ids[1]=take();
    }
    for(HandleSet &set : m_handles)
    {
        set.ids[2]=take();
        set.ids[3]=take();
        for(Slot &slot : set.drawn)
            slot=hidden;
    }
    for(int i=0; i<4; ++i)
    {
        m_outline[i]=take();
        m_outlineDrawn[i]=hidden;
    }

    for(size_t id : below)
        renderer->releasePrimitive(id);
    m_taken=true;
    ++m_takes;
}

bool CurvePlot::fitSpan(renderer::Base *renderer, CurveSlots &slots, const Curve &curve, size_t index)
{
    Span &span=slots.spans[index];
    const size_t need=slotsForShape(curve.spanShape(index));

    while(span.ids.size() > need)
    {
        if(span.drawn.back().shown || !span.drawn.back().valid)
            renderer->hidePrimitive(span.ids.back());
        slots.segmentSpare.push_back(span.ids.back());
        span.ids.pop_back();
        span.drawn.pop_back();
    }
    while(span.ids.size() < need)
    {
        if(slots.segmentSpare.empty())
            return false;

        Slot hidden;

        hidden.valid=true;
        span.ids.push_back(slots.segmentSpare.back());
        span.drawn.push_back(hidden);
        slots.segmentSpare.pop_back();
    }
    return true;
}

// A splice's effect on the indices of what was marked before it: kept before
// it, shifted after it, kept where an entry is reused in place, dropped where
// one was erased.
static void curveRemap(std::vector<size_t> &marked, const controls::CurveEditorEdit &edit)
{
    const size_t keep=std::min(edit.removed, edit.inserted);
    std::vector<size_t> out;

    for(size_t index : marked)
    {
        if(index < edit.first+keep)
            out.push_back(index);
        else if(index >= edit.first+edit.removed)
            out.push_back(index-edit.removed+edit.inserted);
    }
    marked.swap(out);
}

bool CurvePlot::replay(renderer::Base *renderer, const controls::CurveEditor *editor, size_t index,
    std::vector<size_t> &spans, std::vector<size_t> &keys)
{
    CurveSlots &slots=m_curves[index];
    const Curve &curve=*editor->getCurve(index);
    // a slot given back was hidden as it went
    Slot hidden;

    hidden.valid=true;

    for(const controls::CurveEditorEdit &edit : editor->pendingEdits(index))
    {
        using Kind=controls::CurveEditorEdit::Kind;

        if(edit.kind == Kind::KeyLook)
        {
            keys.push_back(edit.first);
            continue;
        }

        const size_t keep=std::min(edit.removed, edit.inserted);

        if(edit.kind == Kind::Spans)
        {
            if(edit.first+edit.removed > slots.spans.size())
                return false;
            for(size_t k=edit.first+keep; k<edit.first+edit.removed; ++k)
            {
                Span &span=slots.spans[k];

                for(size_t i=0; i<span.ids.size(); ++i)
                {
                    if(span.drawn[i].shown || !span.drawn[i].valid)
                        renderer->hidePrimitive(span.ids[i]);
                    slots.segmentSpare.push_back(span.ids[i]);
                }
            }
            slots.spans.erase(slots.spans.begin()+std::ptrdiff_t(edit.first+keep),
                slots.spans.begin()+std::ptrdiff_t(edit.first+edit.removed));
            slots.spans.insert(slots.spans.begin()+std::ptrdiff_t(edit.first+keep), edit.inserted-keep, Span());
            curveRemap(spans, edit);
            // what it put in, and the spans either side, whose end segment has
            // a new neighbour
            for(size_t k=edit.first; k<edit.first+edit.inserted; ++k)
                spans.push_back(k);
            if(edit.first > 0)
                spans.push_back(edit.first-1);
            spans.push_back(edit.first+edit.inserted);
        }
        else
        {
            if(edit.first+edit.removed > slots.keys.size())
                return false;
            for(size_t k=edit.first+keep; k<edit.first+edit.removed; ++k)
            {
                Key &key=slots.keys[k];

                // A key inserted and removed in this log never took a slot.
                if(key.id != 0)
                {
                    if(key.drawn.shown || !key.drawn.valid)
                        renderer->hidePrimitive(key.id);
                    slots.keySpare.push_back(key.id);
                }
                if(key.handles < m_handles.size())
                {
                    HandleSet &set=m_handles[key.handles];

                    for(int i=0; i<4; ++i)
                    {
                        if(set.drawn[i].shown || !set.drawn[i].valid)
                            renderer->hidePrimitive(set.ids[i]);
                        set.drawn[i]=hidden;
                    }
                    set.used=false;
                }
            }
            slots.keys.erase(slots.keys.begin()+std::ptrdiff_t(edit.first+keep),
                slots.keys.begin()+std::ptrdiff_t(edit.first+edit.removed));
            slots.keys.insert(slots.keys.begin()+std::ptrdiff_t(edit.first+keep), edit.inserted-keep, Key());
            curveRemap(keys, edit);
            for(size_t k=edit.first; k<edit.first+edit.inserted; ++k)
                keys.push_back(k);
        }
    }

    if((slots.spans.size() != curve.spanCount()) || (slots.keys.size() != curve.keyCount()))
        return false;

    std::sort(spans.begin(), spans.end());
    spans.erase(std::unique(spans.begin(), spans.end()), spans.end());
    while(!spans.empty() && (spans.back() >= slots.spans.size()))
        spans.pop_back();
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    while(!keys.empty() && (keys.back() >= slots.keys.size()))
        keys.pop_back();

    for(size_t k : spans)
    {
        if(!fitSpan(renderer, slots, curve, k))
            return false;
    }
    for(size_t k : keys)
    {
        Key &key=slots.keys[k];

        if(key.id != 0)
            continue;
        if(slots.keySpare.empty())
            return false;
        key.id=slots.keySpare.back();
        key.drawn=hidden;
        slots.keySpare.pop_back();
    }
    return true;
}

void CurvePlot::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::CurvePlot *plot=static_cast<controls::internal::CurvePlot *>(baseControl);
    controls::CurveEditor *editor=plot->getEditor();

    if(!editor)
        return;

    const unsigned int sc=baseControl->getStateChange();
    const bool levelsMoved=m_drawnOpacity.moved(renderer);
    bool all=levelsMoved || (sc&(controls::StateChange_Created|controls::StateChange_Visibility
        |controls::StateChange_Geometry|controls::StateChange_Text)) != 0;
    const gweni::Rect &bounds=baseControl->getRenderBounds();
    const size_t curves=editor->curveCount();

    // what changed, onto the lists: every list again when one ran out of
    // spare slots, the plot's size or the curve count changed, or a curve
    // was changed by the app
    // the frame's scratch lists, kept from frame to frame with their room
    std::vector<std::vector<size_t>> &dirtySpans=m_dirtySpans;
    std::vector<std::vector<size_t>> &dirtyKeys=m_dirtyKeys;

    dirtySpans.resize(curves);
    dirtyKeys.resize(curves);
    for(size_t c=0; c<curves; ++c)
    {
        dirtySpans[c].clear();
        dirtyKeys[c].clear();
    }
    bool retake=!m_taken || (m_curves.size() != curves) || (m_plotSize.x != bounds.w)
        || (m_plotSize.y != bounds.h);

    for(size_t c=0; c<curves && !retake; ++c)
        retake=editor->pendingAll(c) || !replay(renderer, editor, c, dirtySpans[c], dirtyKeys[c]);
    if(!retake)
    {
        retake=(editor->shownHandleCount() > m_handles.size());
    }
    if(retake)
    {
        m_plotSize=Point(bounds.w, bounds.h);
        takeAll(renderer, editor);
        all=true;
    }

    const bool viewMoved=all || (editor->viewSerial() != m_viewSerial);
    const int z=baseControl->getZIndex();
    const int curveZ=z+3;
    const int guideZ=z+3+int(curves);
    const int keyZ=guideZ+1;
    const int stemZ=keyZ+1;
    const int discZ=keyZ+2;
    const int outlineZ=keyZ+3;
    const gweni::Rect region=renderer->clipRegion();
    const gweni::Point &offset=renderer->getRenderOffset();
    gweni::Rect plotClip;

    // the plot at the render offset, cut to the control's own region
    {
        const int x0=std::max(region.x, offset.x+bounds.x);
        const int y0=std::max(region.y, offset.y+bounds.y);
        const int x1=std::min(region.x+region.w, offset.x+bounds.x+bounds.w);
        const int y1=std::min(region.y+region.h, offset.y+bounds.y+bounds.h);

        plotClip=gweni::Rect(x0, y0, std::max(0, x1-x0), std::max(0, y1-y0));
    }

    auto hide=[&](size_t id, Slot &slot)
    {
        if(all || !slot.valid || slot.shown)
            renderer->hidePrimitive(id);
        slot=Slot();
        slot.valid=true;
    };
    auto drawRect=[&](size_t id, Slot &slot, const gweni::Rect &rect, const tokyonight::Surface &surface,
        float radius, int zIndex)
    {
        if(!all && slot.valid && slot.shown && !slot.line && (slot.rect == rect) && (slot.zIndex == zIndex)
            && sameSurface(slot.surface, surface) && (slot.thickness == radius) && (slot.clip == plotClip))
            return;

        renderer->setClipRegion(plotClip);
        renderer->drawRoundedRect(id, rect, radius, surface.borderWidth, surface.top, surface.bottom,
            surface.border, zIndex);
        slot=Slot();
        slot.valid=true;
        slot.shown=true;
        slot.rect=rect;
        slot.surface=surface;
        slot.thickness=radius;
        slot.zIndex=zIndex;
        slot.clip=plotClip;
    };

    const bool visible=baseControl->visible();

    if(!visible)
    {
        // every slot hidden; shown again, the visibility mark draws them all
        hide(m_primitives[0], m_background);
        for(size_t i=0; i<m_grid.ids.size(); ++i)
            hide(m_grid.ids[i], m_grid.drawn[i]);
        hide(m_fill, m_fillDrawn);
        hide(m_guide, m_guideDrawn);
        for(CurveSlots &slots : m_curves)
        {
            hide(slots.ext[0], slots.extDrawn[0]);
            hide(slots.ext[1], slots.extDrawn[1]);
            for(Span &span : slots.spans)
            {
                for(size_t i=0; i<span.ids.size(); ++i)
                    hide(span.ids[i], span.drawn[i]);
            }
            for(Key &key : slots.keys)
                hide(key.id, key.drawn);
        }
        for(HandleSet &set : m_handles)
        {
            for(int i=0; i<4; ++i)
                hide(set.ids[i], set.drawn[i]);
        }
        for(int i=0; i<4; ++i)
            hide(m_outline[i], m_outlineDrawn[i]);
        for(Label &label : m_labels)
        {
            if(label.shown)
                renderer->hideText(label.id);
            label.shown=false;
            label.valid=false;
        }
        editor->clearPendingEdits();
        return;
    }

    const PointF origin(float(bounds.x), float(bounds.y));
    const float width=float(bounds.w);
    const float height=float(bounds.h);
    const float margin=LineThickness+4.0f;
    // the plot, a few units wider, in its own units: a cut end is off it
    const ViewBox view{-margin, -margin, width+2.0f*margin, height+2.0f*margin};

    drawRect(m_primitives[0], m_background, bounds, tokyonight::CurveEditorBackground,
        tokyonight::CurveEditorBackground.radius, z);

    //--- the segments
    struct Cut
    {
        bool shown=false;
        PointF p0;
        PointF p1;
        bool start=false; //!< not cut at p0
        bool end=false;   //!< not cut at p1
    };
    auto cutOf=[&](const PointF &a, const PointF &b)
    {
        Cut cut;
        float t0, t1;

        cut.shown=clipSegment(a, b, view, t0, t1);
        if(!cut.shown)
            return cut;
        cut.start=(t0 == 0.0f);
        cut.end=(t1 == 1.0f);
        cut.p0=cut.start?a:PointF(a.x+(b.x-a.x)*t0, a.y+(b.y-a.y)*t0);
        cut.p1=cut.end?b:PointF(a.x+(b.x-a.x)*t1, a.y+(b.y-a.y)*t1);
        return cut;
    };
    // one segment a-b with its neighbours along the curve, the one before
    // ending at a and the one after starting at b (either may be absent)
    auto drawSegment=[&](size_t id, Slot &slot, const PointF &a, const PointF &b, const PointF *before,
        const PointF *after, const Color &color, int zIndex)
    {
        const Cut cut=cutOf(a, b);

        if(!cut.shown)
        {
            hide(id, slot);
            return;
        }

        // a neighbour shares the joint only where neither is cut there
        bool hasPrev=false;
        bool hasNext=false;
        PointF prev, next;

        if(before && cut.start)
        {
            const Cut neighbour=cutOf(*before, a);

            hasPrev=neighbour.shown && neighbour.end;
            if(hasPrev)
                prev=PointF(origin.x+neighbour.p0.x, origin.y+neighbour.p0.y);
        }
        if(after && cut.end)
        {
            const Cut neighbour=cutOf(b, *after);

            hasNext=neighbour.shown && neighbour.start;
            if(hasNext)
                next=PointF(origin.x+neighbour.p1.x, origin.y+neighbour.p1.y);
        }

        const PointF p0(origin.x+cut.p0.x, origin.y+cut.p0.y);
        const PointF p1(origin.x+cut.p1.x, origin.y+cut.p1.y);

        if(!all && slot.valid && slot.shown && slot.line && (slot.p0 == p0) && (slot.p1 == p1)
            && (slot.hasPrev == hasPrev) && (!hasPrev || (slot.prev == prev)) && (slot.hasNext == hasNext)
            && (!hasNext || (slot.next == next)) && (slot.color == color) && (slot.zIndex == zIndex)
            && (slot.clip == plotClip))
            return;

        renderer->setClipRegion(plotClip);
        renderer->setDrawColor(color);
        renderer->drawLine(id, p0, p1, LineThickness, zIndex, hasPrev?&prev:nullptr, hasNext?&next:nullptr);
        slot=Slot();
        slot.valid=true;
        slot.shown=true;
        slot.line=true;
        slot.p0=p0;
        slot.p1=p1;
        slot.hasPrev=hasPrev;
        slot.prev=prev;
        slot.hasNext=hasNext;
        slot.next=next;
        slot.thickness=LineThickness;
        slot.color=color;
        slot.zIndex=zIndex;
        slot.clip=plotClip;
    };
    auto local=[&](double x, double y)
    {
        return editor->curveToLocal(CurvePoint{x, y});
    };
    // Release obsolete handle owners before assigning any new ones. A key
    // reordered into an earlier slot may need the set a later slot is holding,
    // and the pool can be completely full. Walk only this frame's dirty keys.
    for(size_t c=0; c<curves; ++c)
    {
        auto releaseHandles=[&](size_t k)
        {
            Key &key=m_curves[c].keys[k];
            if(editor->showsHandles(c, k) || (key.handles >= m_handles.size()))
                return;
            HandleSet &set=m_handles[key.handles];
            for(int i=0; i<4; ++i)
                hide(set.ids[i], set.drawn[i]);
            set.used=false;
            key.handles=SIZE_MAX;
        };
        if(viewMoved)
        {
            for(size_t k=0; k<m_curves[c].keys.size(); ++k)
                releaseHandles(k);
        }
        else
        {
            for(size_t k : dirtyKeys[c])
                releaseHandles(k);
        }
    }
    // a span's points on the plot, at the segments its length asks for
    auto spanPoints=[&](const Curve &curve, size_t k, std::vector<PointF> &points)
    {
        const Curve::Key &a=curve.key(k);
        const Curve::Key &b=curve.key(k+1);
        const PointF from=local(a.time, a.value);
        const PointF to=local(b.time, b.value);
        std::vector<CurvePoint> &samples=m_samples;

        samples.clear();
        curve.tessellate(k, segmentsFor(curve.spanShape(k), std::hypot(to.x-from.x, to.y-from.y)), samples);
        points.clear();
        for(const CurvePoint &sample : samples)
            points.push_back(local(sample.x, sample.y));
    };
    auto surfaceOf=[&](size_t c)
    {
        const std::unordered_map<std::string, tokyonight::Surface *> &surfaces=tokyonight::surfaceRegistry();
        const auto found=surfaces.find(editor->getCurveSurface(c));

        if(found != surfaces.end())
            return *found->second;

        // a name no theme knows draws as a missing surface
        tokyonight::Surface surface{};

        surface.top=colors::Missing;
        surface.bottom=colors::Missing;
        surface.border=colors::MissingDark;
        return surface;
    };

    std::vector<PointF> &points=m_points;
    std::vector<PointF> &before=m_before;
    std::vector<PointF> &after=m_after;

    for(size_t c=0; c<curves; ++c)
    {
        const Curve &curve=*editor->getCurve(c);
        CurveSlots &slots=m_curves[c];
        const Color color=surfaceOf(c).top;
        const int lineZ=curveZ+int(c);
        const bool whole=viewMoved;
        const size_t spanCount=curve.spanCount();

        // the extensions: flat from the plot's left edge to the first key and
        // from the last key to its right edge
        if(curve.keyCount() == 0)
        {
            hide(slots.ext[0], slots.extDrawn[0]);
            hide(slots.ext[1], slots.extDrawn[1]);
        }
        else
        {
            const PointF first=local(curve.keys().front().time, curve.keys().front().value);
            const PointF last=local(curve.keys().back().time, curve.keys().back().value);
            const PointF left(std::min(-margin, first.x), first.y);
            const PointF right(std::max(width+margin, last.x), last.y);
            PointF firstNext=right;
            PointF lastPrev=left;

            if(spanCount > 0)
            {
                spanPoints(curve, 0, points);
                firstNext=points[1];
                spanPoints(curve, spanCount-1, points);
                lastPrev=points[points.size()-2];
            }
            drawSegment(slots.ext[0], slots.extDrawn[0], left, first, nullptr, &firstNext, color, lineZ);
            drawSegment(slots.ext[1], slots.extDrawn[1], last, right, &lastPrev, nullptr, color, lineZ);
        }

        // the spans: every one on a new view, else the ones the log marked
        auto drawSpan=[&](size_t k)
        {
            Span &span=slots.spans[k];

            spanPoints(curve, k, points);

            const size_t segments=points.size()-1;
            PointF first, last;

            // the neighbours across the span's ends: the span or extension
            // before it and after it
            if(k > 0)
            {
                spanPoints(curve, k-1, before);
                first=before[before.size()-2];
            }
            else
                first=PointF(std::min(-margin, points.front().x), points.front().y);
            if(k+1 < spanCount)
            {
                spanPoints(curve, k+1, after);
                last=after[1];
            }
            else
                last=PointF(std::max(width+margin, points.back().x), points.back().y);

            for(size_t i=0; i<span.ids.size(); ++i)
            {
                if(i >= segments)
                {
                    hide(span.ids[i], span.drawn[i]);
                    continue;
                }

                const PointF &prev=(i > 0)?points[i-1]:first;
                const PointF &next=(i+1 < segments)?points[i+2]:last;

                drawSegment(span.ids[i], span.drawn[i], points[i], points[i+1], &prev, &next, color, lineZ);
            }
        };

        if(whole)
        {
            for(size_t k=0; k<spanCount; ++k)
                drawSpan(k);
        }
        else
        {
            for(size_t k : dirtySpans[c])
                drawSpan(k);
        }
        if(all)
        {
            for(size_t id : slots.segmentSpare)
                renderer->hidePrimitive(id);
            for(size_t id : slots.keySpare)
                renderer->hidePrimitive(id);
        }

        // the keys and their handles
        auto drawKey=[&](size_t k)
        {
            Key &key=slots.keys[k];
            const Curve::Key &value=curve.key(k);
            const PointF at=local(value.time, value.value);
            const bool inside=(at.x >= -float(controls::CurveEditor::KeySize))
                && (at.x <= width+float(controls::CurveEditor::KeySize))
                && (at.y >= -float(controls::CurveEditor::KeySize))
                && (at.y <= height+float(controls::CurveEditor::KeySize));

            if(!inside)
                hide(key.id, key.drawn);
            else
            {
                controls::CurveKeyRef hovered;
                const bool isHovered=editor->getHoveredKey(hovered) && (hovered == controls::CurveKeyRef{c, k});
                const tokyonight::Surface &surface=editor->isSelected(c, k)?tokyonight::CurveKeySelected:
                    (isHovered?tokyonight::CurveKeyHover:tokyonight::CurveKey);
                const int size=controls::CurveEditor::KeySize;
                const gweni::Rect rect(int(bounds.x+std::lround(at.x))-size/2, int(bounds.y+std::lround(at.y))-size/2,
                    size, size);

                drawRect(key.id, key.drawn, rect, surface, 0.5f*float(size), keyZ);
            }

            const bool handles=editor->showsHandles(c, k);

            if(!handles && (key.handles >= m_handles.size()))
                return;
            if(!handles)
            {
                HandleSet &set=m_handles[key.handles];

                for(int i=0; i<4; ++i)
                    hide(set.ids[i], set.drawn[i]);
                set.used=false;
                key.handles=SIZE_MAX;
                return;
            }
            if(key.handles >= m_handles.size())
            {
                // a free set (there is one: update() counted them)
                for(size_t i=0; i<m_handles.size(); ++i)
                {
                    if(!m_handles[i].used)
                    {
                        m_handles[i].used=true;
                        key.handles=i;
                        break;
                    }
                }
                if(key.handles >= m_handles.size())
                    return;
            }

            HandleSet &set=m_handles[key.handles];
            PointF in, out;

            editor->handlePositions(c, k, in, out);

            const PointF ends[2]={in, out};
            const int size=controls::CurveEditor::HandleSize;

            for(int i=0; i<2; ++i)
            {
                drawSegment(set.ids[i], set.drawn[i], at, ends[i], nullptr, nullptr,
                    tokyonight::CurveTangent.top, stemZ);

                const gweni::Rect rect(int(bounds.x+std::lround(ends[i].x))-size/2,
                    int(bounds.y+std::lround(ends[i].y))-size/2, size, size);

                drawRect(set.ids[2+i], set.drawn[2+i], rect, tokyonight::CurveTangent, 0.5f*float(size), discZ);
            }
        };

        if(whole)
        {
            for(size_t k=0; k<slots.keys.size(); ++k)
                drawKey(k);
        }
        else
        {
            for(size_t k : dirtyKeys[c])
                drawKey(k);
        }
    }
    if(all)
    {
        // the handle sets no key holds
        for(HandleSet &set : m_handles)
        {
            if(set.used)
                continue;
            for(int i=0; i<4; ++i)
                hide(set.ids[i], set.drawn[i]);
        }
    }

    //--- one guide, in front of every curve and behind the key discs
    {
        Dim dim=Dim::X;
        double value=0.0;

        if(editor->getSnapGuide(dim, value))
        {
            const PointF p=local(dim == Dim::X?value:editor->viewX0(),
                dim == Dim::Y?value:editor->viewY0());

            drawSegment(m_guide, m_guideDrawn,
                dim == Dim::X?PointF(p.x, 0.0f):PointF(0.0f, p.y),
                dim == Dim::X?PointF(p.x, height):PointF(width, p.y),
                nullptr, nullptr, tokyonight::CurveSnapGuide.top, guideZ);
        }
        else
            hide(m_guide, m_guideDrawn);
    }

    //--- the marquee: its fill under the curves, its outline over the keys
    {
        const gweni::Rect marquee=editor->getMarqueeRect();

        if((marquee.w <= 0) || (marquee.h <= 0))
        {
            hide(m_fill, m_fillDrawn);
            for(int i=0; i<4; ++i)
                hide(m_outline[i], m_outlineDrawn[i]);
        }
        else
        {
            const gweni::Rect rect(bounds.x+marquee.x, bounds.y+marquee.y, marquee.w, marquee.h);
            tokyonight::Surface fill=tokyonight::CurveMarquee;

            fill.border=Color(0, 0, 0, 0);
            fill.borderWidth=0.0f;
            drawRect(m_fill, m_fillDrawn, rect, fill, 0.0f, z+2);

            const PointF corners[4]={PointF(float(marquee.x), float(marquee.y)),
                PointF(float(marquee.x+marquee.w), float(marquee.y)),
                PointF(float(marquee.x+marquee.w), float(marquee.y+marquee.h)),
                PointF(float(marquee.x), float(marquee.y+marquee.h))};

            for(int i=0; i<4; ++i)
            {
                drawSegment(m_outline[i], m_outlineDrawn[i], corners[i], corners[(i+1)%4], &corners[(i+3)%4],
                    &corners[(i+2)%4], tokyonight::CurveMarquee.border, outlineZ);
            }
        }
    }

    //--- the grid and the labels, on a new view
    if(viewMoved)
    {
        const double x0=editor->viewX0();
        const double x1=editor->viewX1();
        const double y0=editor->viewY0();
        const double y1=editor->viewY1();
        size_t line=0;
        auto gridLine=[&](const PointF &a, const PointF &b, bool major)
        {
            if(line >= m_grid.ids.size())
                return;
            drawSegment(m_grid.ids[line], m_grid.drawn[line], a, b, nullptr, nullptr,
                major?tokyonight::CurveEditorGridMajor.top:tokyonight::CurveEditorGrid.top, z+1);
            ++line;
        };
        // the minor lines that are not major ones, then the major ones
        auto axisLines=[&](double lo, double hi, float length, float labelGap, bool vertical,
            std::vector<double> &majors, double &majorStep)
        {
            const double minorStep=editor->minorStep(vertical?Dim::X:Dim::Y);

            majorStep=controls::axis::niceStep(hi-lo, std::max(1, int(length/labelGap)));
            majors=controls::axis::valueTicks(lo, hi, majorStep);
            for(double v : controls::axis::valueTicks(lo, hi, minorStep))
            {
                const double k=v/majorStep;

                if(std::fabs(k-std::round(k)) < 1e-6)
                    continue;

                const PointF p=local(vertical?v:x0, vertical?y0:v);

                gridLine(vertical?PointF(p.x, 0.0f):PointF(0.0f, p.y),
                    vertical?PointF(p.x, height):PointF(width, p.y), false);
            }
            for(double v : majors)
            {
                const PointF p=local(vertical?v:x0, vertical?y0:v);

                gridLine(vertical?PointF(p.x, 0.0f):PointF(0.0f, p.y),
                    vertical?PointF(p.x, height):PointF(width, p.y), true);
            }
        };

        std::vector<double> timeTicks, valueTicks;
        double timeStep=1.0, valueStep=1.0;

        axisLines(x0, x1, width, LabelGapX, true, timeTicks, timeStep);
        axisLines(y0, y1, height, LabelGapY, false, valueTicks, valueStep);
        for(; line<m_grid.ids.size(); ++line)
            hide(m_grid.ids[line], m_grid.drawn[line]);

        // a label per major tick: the times along the bottom, the values along
        // the left, each its own run, drawn again only when it changed
        const gweni::Font &font=baseControl->getSkin()->getDefaultFont();
        const int lineHeight=renderer->lineHeight(font);
        const Color color=baseControl->getSkin()->Colors.CurveEditor.TickText;
        size_t used=0;
        auto label=[&](const String &text, const Point &pos)
        {
            if(used >= m_labels.size())
            {
                Label added;

                renderer->generateTextPrimitive(added.id);
                m_labels.push_back(added);
            }

            Label &slot=m_labels[used++];

            if(!all && slot.valid && slot.shown && (slot.text == text) && (slot.pos.x == pos.x) && (slot.pos.y == pos.y)
                && (slot.clip == plotClip) && (slot.color == color))
                return;

            renderer->setClipRegion(plotClip);
            renderer->setDrawColor(color);
            renderer->renderText(slot.id, font, pos, z+1, text);
            if(!slot.shown || all)
                renderer->showText(slot.id);
            slot.valid=true;
            slot.shown=true;
            slot.text=text;
            slot.pos=pos;
            slot.clip=plotClip;
            slot.color=color;
        };

        for(double v : timeTicks)
        {
            const PointF p=local(v, y0);

            label(controls::axis::formatValue(v, timeStep), Point(bounds.x+int(std::lround(p.x))+3,
                bounds.y+bounds.h-lineHeight-2));
        }
        for(double v : valueTicks)
        {
            const PointF p=local(x0, v);

            // none in the time labels' row along the bottom
            if(p.y > height-float(2*lineHeight))
                continue;
            label(controls::axis::formatValue(v, valueStep), Point(bounds.x+3, bounds.y+int(std::lround(p.y))-lineHeight));
        }
        for(size_t i=used; i<m_labels.size(); ++i)
        {
            if(m_labels[i].shown)
                renderer->hideText(m_labels[i].id);
            m_labels[i].shown=false;
            m_labels[i].valid=false;
        }
    }

    renderer->setClipRegion(region);
    editor->clearPendingEdits();
    m_viewSerial=editor->viewSerial();
}


///////////////////////////////////////////////////////////////////////////
//NodeGraphMarquee
void NodeGraphMarquee::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    const controls::internal::NodeGraphMarquee *marquee=
        static_cast<const controls::internal::NodeGraphMarquee *>(baseControl);
    const gweni::Rect &rect=marquee->getRect();
    const controls::NodeGraph *graph=nullptr;

    for(controls::Base *parent=baseControl->getParent(); parent && !graph; parent=parent->getParent())
        graph=gweni_cast<controls::NodeGraph>(parent);

    // hidden between marquees: its slots hidden once, when it is hidden
    const unsigned int sc=baseControl->getStateChange();

    if(!baseControl->visible())
    {
        if(sc&(controls::StateChange_Visibility|controls::StateChange_Created))
        {
            for(size_t id : m_primitives)
                renderer->hidePrimitive(id);
        }
        return;
    }
    if(!graph || (rect.w <= 0) || (rect.h <= 0))
    {
        for(size_t id : m_primitives)
            renderer->hidePrimitive(id);
        return;
    }

    const gweni::Rect &origin=baseControl->getRenderBounds();
    const float x0=float(origin.x+rect.x);
    const float y0=float(origin.y+rect.y);
    const float x1=x0+float(rect.w);
    const float y1=y0+float(rect.h);
    // the corners round the rect, each side drawn with the ones it meets
    const PointF corners[4]={PointF(x0, y0), PointF(x1, y0), PointF(x1, y1), PointF(x0, y1)};
    // a canvas unit on screen at the graph's zoom
    const float thickness=1.0f/graph->zoom();
    const int z=baseControl->getZIndex();

    renderer->setDrawColor(tokyonight::Marquee.border);
    for(size_t i=0; i<4; ++i)
    {
        const PointF &prev=corners[(i+3)%4];
        const PointF &next=corners[(i+2)%4];

        renderer->drawLine(m_primitives[i], corners[i], corners[(i+1)%4], thickness, z, &prev, &next);
    }
}


///////////////////////////////////////////////////////////////////////////
//NodeGraphMarqueeFill
void NodeGraphMarqueeFill::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    const controls::internal::NodeGraphMarquee *marquee=
        static_cast<const controls::internal::NodeGraphMarquee *>(baseControl);
    gweni::Rect rect=marquee->getRect();
    const unsigned int sc=baseControl->getStateChange();

    if(!baseControl->visible())
    {
        if(sc&(controls::StateChange_Visibility|controls::StateChange_Created))
            renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    if((rect.w <= 0) || (rect.h <= 0))
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const gweni::Rect &origin=baseControl->getRenderBounds();
    const tokyonight::Surface &surface=tokyonight::Marquee;

    rect.x+=origin.x;
    rect.y+=origin.y;
    renderer->drawRoundedRect(m_primitives[0], rect, 0.0f, 0.0f, surface.top, surface.bottom, surface.border,
        baseControl->getZIndex());
}


///////////////////////////////////////////////////////////////////////////
//Node
void Node::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    controls::Node *node=static_cast<controls::Node *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();

    if(!baseControl->visible())
    {
        if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
        {
            renderer->hidePrimitive(m_primitives[0]);
            renderer->hidePrimitive(m_primitives[1]);
        }
        return;
    }

    const gweni::Rect &origin=baseControl->getRenderBounds();
    gweni::Rect frame=node->getFrameRect();

    frame.x+=origin.x;
    frame.y+=origin.y;

    const tokyonight::Surface &body=node->isSelected()?tokyonight::NodeSelected:tokyonight::NodeBody;
    const int z=baseControl->getZIndex();

    renderer->drawRoundedRect(m_primitives[0], frame, body.radius, body.borderWidth,
        body.top, body.bottom, body.border, z);

    Color top=tokyonight::NodeTitle.top;
    Color bottom=tokyonight::NodeTitle.bottom;

    if(node->hasTitleColor())
    {
        top=node->getTitleColor();
        bottom=top;
        bottom.r=static_cast<unsigned char>(bottom.r*0.8f);
        bottom.g=static_cast<unsigned char>(bottom.g*0.8f);
        bottom.b=static_cast<unsigned char>(bottom.b*0.8f);
    }

    const gweni::Rect title(frame.x, frame.y, frame.w, std::min(frame.h, controls::Node::TitleHeight));

    renderer->drawRoundedRect(m_primitives[1], title, body.radius, body.borderWidth, top, bottom,
        body.border, z+1, renderer::SquareBottomLeft|renderer::SquareBottomRight|renderer::NoBorderBottom);
}


///////////////////////////////////////////////////////////////////////////
//Pin
void Pin::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    controls::Pin *pin=static_cast<controls::Pin *>(baseControl);
    const unsigned int sc=baseControl->getStateChange();

    if(!baseControl->visible())
    {
        if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
            renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const tokyonight::Surface &surface=(pin->getDirection() == controls::PinDirection::Input)?
        tokyonight::PinIn:tokyonight::PinOut;
    Color color=pin->hasColor()?pin->getColor():surface.top;
    const gweni::Rect &origin=baseControl->getRenderBounds();
    gweni::Rect marker=pin->getMarkerRect();
    const int z=baseControl->getZIndex();

    marker.x+=origin.x;
    marker.y+=origin.y;

    // hovered: a unit larger each way, a third of the way to white
    if(pin->isHovered())
    {
        marker=gweni::Rect(marker.x-1, marker.y-1, marker.w+2, marker.h+2);
        color=Color(static_cast<unsigned char>(color.r+(255-color.r)/3),
            static_cast<unsigned char>(color.g+(255-color.g)/3),
            static_cast<unsigned char>(color.b+(255-color.b)/3), color.a);
    }

    if(pin->getShape() == controls::PinShape::Triangle)
    {
        // pointing right, the way a graph flows
        renderer->drawIcon(m_primitives[0], marker, pin->isConnected()?7:8, 3, color, z);
        return;
    }

    const float radius=(pin->getShape() == controls::PinShape::Circle)?marker.w*0.5f:surface.radius;

    if(pin->isConnected())
        renderer->drawRoundedRect(m_primitives[0], marker, radius, 0.0f, color, color, color, z);
    else
        renderer->drawRoundedRect(m_primitives[0], marker, radius, surface.borderWidth,
            surface.bottom, surface.bottom, color, z);
}


///////////////////////////////////////////////////////////////////////////
//SliderBar
void SliderBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::internal::SliderBar *bar=static_cast<controls::internal::SliderBar *>(baseControl);

    // a mixed slider shows no value: no thumb
    if(controls::Slider *slider=gweni_cast<controls::Slider>(bar->getParent()))
    {
        if(slider->asValueEditor()->isMixed())
        {
            renderer->hidePrimitive(m_primitives[0]);
            return;
        }
    }

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, thumbSurface(bar),
        thumbRect(baseControl->getRenderBounds(), bar->isHorizontal()));
}

const tokyonight::Surface &SliderBar::thumbSurface(controls::internal::SliderBar *bar)
{
    if(bar->isDisabled())
        return tokyonight::SliderThumbDisabled;
    if(bar->isDepressed())
        return tokyonight::SliderThumbDown;
    if(bar->isHovered())
        return tokyonight::SliderThumbHover;
    return tokyonight::SliderThumb;
}

Rect SliderBar::thumbRect(Rect thumb, bool horizontal)
{
    // The bar spans the whole slider across its axis (that is its hit area);
    // the thumb drawn in it is at most Slider::ThumbThickness thick, centred.
    if(horizontal)
    {
        const int h=std::min(thumb.h, Slider::ThumbThickness);
        thumb.y+=(thumb.h-h)/2;
        thumb.h=h;
    }
    else
    {
        const int w=std::min(thumb.w, Slider::ThumbThickness);
        thumb.x+=(thumb.w-w)/2;
        thumb.w=w;
    }

    return thumb;
}


///////////////////////////////////////////////////////////////////////////
//ColorLerpBox
void ColorLerpBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::ColorLerpBox *box=static_cast<controls::ColorLerpBox *>(baseControl);
    const gweni::Rect r=baseControl->getRenderBounds();
    const bool visible=baseControl->visible();
    // OpenGLCore draws one buffer in slot order. The field takes the lower
    // slot so it is drawn first: the marker's partly covered AA rim, at z+1,
    // then blends over the field, while a field drawn after it would be
    // rejected by the GL_LESS depth test under the rim, which would blend
    // over the background instead.
    const size_t field=std::min(m_primitives[0], m_primitives[1]);
    const size_t cursorMarker=std::max(m_primitives[0], m_primitives[1]);

    if(visible)
    {
        const tokyonight::Surface &surface=tokyonight::ColorField;
        const tokyonight::Surface &marker=tokyonight::ColorMarker;
        const gweni::Color white(255, 255, 255, 255);
        const gweni::Color black(0, 0, 0, 255);

        renderer->drawBilinearRect(field, r, baseControl->getZIndex(), white, box->getHueColor(),
            black, black, surface.radius, surface.borderWidth, surface.border);

        // centred on the cursor, kept inside the box
        const gweni::Point &cursor=box->getCursorPos();
        const int size=std::max(std::min({MarkerSize, r.w, r.h}), 0);
        const gweni::Rect rect(r.x+clamp(cursor.x-size/2, 0, r.w-size),
            r.y+clamp(cursor.y-size/2, 0, r.h-size), size, size);

        renderer->drawRoundedRect(cursorMarker, rect, marker.radius, marker.borderWidth,
            marker.top, marker.bottom, marker.border, baseControl->getZIndex()+1);
    }

    const unsigned int sc=baseControl->getStateChange();
    if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
    {
        renderer->showPrimitive(visible?6:0, field);
        renderer->showPrimitive(visible?4:0, cursorMarker);
    }
}


///////////////////////////////////////////////////////////////////////////
//ColorSlider
void ColorSlider::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 7)
        return;

    controls::ColorSlider *slider=static_cast<controls::ColorSlider *>(baseControl);
    const gweni::Rect r=baseControl->getRenderBounds();
    const bool visible=baseControl->visible();

    // the six segments top to bottom in the lowest slots, the marker in the
    // highest, so it is drawn after the strip (see ColorLerpBox::update)
    size_t slots[7];

    std::copy(m_primitives.begin(), m_primitives.begin()+7, slots);
    std::sort(slots, slots+7);

    // getColorAtHeight() divides by the height
    if(visible && r.h > 0)
    {
        const int x=r.x+Inset;
        const int w=std::max(r.w-2*Inset, 0);
        const int z=baseControl->getZIndex();

        // Segment i is hue arc i, rows i*h/6 .. (i+1)*h/6, edge to edge with
        // its neighbours. Each stop is the strip's own colour at that edge,
        // the one a click there selects.
        for(int i=0; i<6; ++i)
        {
            const int top=i*r.h/6;
            const int bottom=(i+1)*r.h/6;

            renderer->drawRoundedRect(slots[i], gweni::Rect(x, r.y+top, w, bottom-top), 0.0f, 0.0f,
                slider->getColorAtHeight(top), slider->getColorAtHeight(bottom),
                gweni::Color(0, 0, 0, 0), z);
        }

        // the selection bar across the whole width, centred on the selected
        // row, in front of the strip
        const tokyonight::Surface &marker=tokyonight::ColorMarker;
        const int height=std::max(std::min(MarkerHeight, r.h), 0);
        const gweni::Rect rect(r.x, r.y+clamp(slider->getSelectedDist()-height/2, 0, r.h-height),
            r.w, height);

        renderer->drawRoundedRect(slots[6], rect, marker.radius, marker.borderWidth,
            marker.top, marker.bottom, marker.border, z+1);
    }

    const unsigned int sc=baseControl->getStateChange();
    if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
    {
        for(size_t i=0; i<7; ++i)
            renderer->showPrimitive(visible?4:0, slots[i]);
    }
}


///////////////////////////////////////////////////////////////////////////
//ColorDisplay
void ColorDisplay::paint(renderer::Base *renderer, size_t slot, controls::Base *baseControl,
    const gweni::Color &color, bool checker, const tokyonight::Surface &frame)
{
    checker=checker && color.a < 255;
    const bool visible=baseControl->visible();
    // the two draws write styles 4 and 7 into the same slot, so a switch
    // between them changes the slot's style; showPrimitive below must give
    // back the one drawn, not always 4
    const int style=checker?7:4;

    if(visible)
    {
        const gweni::Rect r=baseControl->getRenderBounds();

        if(checker)
        {
            const tokyonight::Surface &cells=tokyonight::ColorChecker;

            renderer->drawCheckerRect(slot, r, baseControl->getZIndex(), color,
                cells.top, cells.bottom, frame.radius, frame.borderWidth, frame.border);
        }
        else
            renderer->drawRoundedRect(slot, r, frame.radius, frame.borderWidth,
                color, color, frame.border, baseControl->getZIndex());
    }

    const unsigned int sc=baseControl->getStateChange();
    if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
        renderer->showPrimitive(visible?style:0, slot);
}

void ColorDisplay::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::ColorDisplay *display=static_cast<controls::internal::ColorDisplay *>(baseControl);

    paint(renderer, m_primitives[0], baseControl, display->getColor(), display->getDrawCheckers(),
        tokyonight::ColorSwatch);
}

///////////////////////////////////////////////////////////////////////////
//ColorButton
void ColorButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::ColorButton *button=static_cast<controls::ColorButton *>(baseControl);
    const tokyonight::Surface *frame=&tokyonight::ColorSwatch;

    if(button->isDisabled())
        frame=&tokyonight::ColorButtonDisabled;
    else if(button->isDepressed())
        frame=&tokyonight::ColorButtonDown;
    else if(button->isHovered())
        frame=&tokyonight::ColorButtonHover;

    // mixed: the neutral fill, no colour
    const gweni::Color color=button->isMixed()?tokyonight::ColorSwatchMixed.top:button->getColor();

    ColorDisplay::paint(renderer, m_primitives[0], baseControl, color, true, *frame);
}


///////////////////////////////////////////////////////////////////////////
//ColorHdrMark
void ColorHdrMark::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    const bool visible=baseControl->visible();

    if(visible)
    {
        const gweni::Rect r=baseControl->getRenderBounds();
        const float left=(float)r.x, right=(float)(r.x+r.w);
        const float top=(float)r.y, bottom=(float)(r.y+r.h);

        // the left side no height at the top, the right side the whole height
        renderer->drawTrapezoid(m_primitives[0], left, right, top, top, top, bottom,
            tokyonight::ColorSwatchHdr.top, baseControl->getZIndex());
    }

    const unsigned int sc=baseControl->getStateChange();
    if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
        renderer->showPrimitive(visible?9:0, m_primitives[0]);
}


///////////////////////////////////////////////////////////////////////////
//DragNumber
void DragNumber::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::DragNumber *field=static_cast<controls::DragNumber *>(baseControl);

    // the edit box draws its own field over this one
    if(!baseControl->visible() || field->isEditing())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const tokyonight::Surface *surface=&tokyonight::DragNumber;

    if(field->isDisabled())
        surface=&tokyonight::DragNumberDisabled;
    else if(field->isDepressed())
        surface=&tokyonight::DragNumberDown;
    else if(field->isFocussed())
        surface=&tokyonight::DragNumberFocus;
    else if(field->isHovered())
        surface=&tokyonight::DragNumberHover;

    renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface->radius,
        surface->borderWidth, surface->top, surface->bottom, surface->border, baseControl->getZIndex());
}


///////////////////////////////////////////////////////////////////////////
//VectorFieldTag
void VectorFieldTag::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    static const tokyonight::Surface *const axes[]=
    {
        &tokyonight::VectorTagX, &tokyonight::VectorTagY, &tokyonight::VectorTagZ, &tokyonight::VectorTagW
    };
    controls::internal::VectorFieldTag *tag=static_cast<controls::internal::VectorFieldTag *>(baseControl);
    const tokyonight::Surface *surface=tag->isDisabled()?&tokyonight::DragNumberDisabled:axes[tag->getAxis()];

    renderer->drawRoundedRect(m_primitives[0], baseControl->getRenderBounds(), surface->radius,
        surface->borderWidth, surface->top, surface->bottom, surface->border, baseControl->getZIndex());
}


///////////////////////////////////////////////////////////////////////////
//VectorFieldLinkToggle
void VectorFieldLinkToggle::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 3)
        return;

    if(!baseControl->visible())
    {
        for(size_t id:m_primitives)
            renderer->hidePrimitive(id);
        return;
    }

    controls::Button *button=static_cast<controls::Button *>(baseControl);
    const bool linked=button->getToggleState();
    const tokyonight::Surface *surface=&tokyonight::DragNumber;

    if(button->isDisabled())
        surface=&tokyonight::DragNumberDisabled;
    else if(button->isDepressed())
        surface=&tokyonight::DragNumberDown;
    else if(linked)
        surface=&tokyonight::ToolButtonOn;
    else if(button->isHovered())
        surface=&tokyonight::DragNumberHover;

    const gweni::Rect r=baseControl->getRenderBounds();
    const int z=baseControl->getZIndex();

    renderer->drawRoundedRect(m_primitives[0], r, surface->radius, surface->borderWidth,
        surface->top, surface->bottom, surface->border, z);

    // two links one above the other, joined (overlapping) while linked
    const int cx=r.x+r.w/2;
    const int cy=r.y+r.h/2;
    const gweni::Rect upper=linked?gweni::Rect(cx-3, cy-7, 6, 8):gweni::Rect(cx-3, cy-8, 6, 6);
    const gweni::Rect lower=linked?gweni::Rect(cx-3, cy-1, 6, 8):gweni::Rect(cx-3, cy+2, 6, 6);
    const gweni::Color ink=button->getTextColor();

    renderer->drawRoundedRect(m_primitives[1], upper, 3.0f, 1.0f, surface->top, surface->top, ink, z+1);
    renderer->drawRoundedRect(m_primitives[2], lower, 3.0f, 1.0f, surface->top, surface->top, ink, z+2);
}


///////////////////////////////////////////////////////////////////////////
//Chip
namespace
{
// \p a moved toward \p b by \p t (0..1), channel by channel, alpha included.
gweni::Color towards(const gweni::Color &a, const gweni::Color &b, float t)
{
    const auto mix=[t](unsigned char from, unsigned char to)
        {
            return static_cast<unsigned char>(float(from)+(float(to)-float(from))*t+0.5f);
        };

    return gweni::Color(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a));
}
}//namespace

void Chip::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    static const tokyonight::Surface *const tones[]=
    {
        &tokyonight::ChipNeutral, &tokyonight::ChipAccent, &tokyonight::ChipSuccess,
        &tokyonight::ChipWarning, &tokyonight::ChipDanger
    };
    static const tokyonight::Surface *const palette[controls::Chip::PaletteSize]=
    {
        &tokyonight::ChipPalette0, &tokyonight::ChipPalette1, &tokyonight::ChipPalette2,
        &tokyonight::ChipPalette3, &tokyonight::ChipPalette4, &tokyonight::ChipPalette5,
        &tokyonight::ChipPalette6, &tokyonight::ChipPalette7
    };
    controls::Chip *chip=static_cast<controls::Chip *>(baseControl);
    const int index=chip->getPaletteIndex();
    tokyonight::Surface surface=(index >= 0)?*palette[index]:*tones[static_cast<int>(chip->getTone())];

    if(chip->isDisabled())
    {
        // the disabled colours in the chip's own shape (ButtonDisabled's
        // radius is a button's)
        surface.top=tokyonight::ButtonDisabled.top;
        surface.bottom=tokyonight::ButtonDisabled.bottom;
        surface.border=tokyonight::ButtonDisabled.border;
    }
    else if(chip->showsInteraction() && (chip->isDepressed() || chip->isHovered()))
    {
        const float t=chip->isDepressed()?0.6f:0.35f;

        surface.top=towards(surface.top, surface.border, t);
        surface.bottom=towards(surface.bottom, surface.border, t);
    }

    const Rect &bounds=chip->getRenderBounds();

    surface.radius=std::min(surface.radius, 0.5f*float(std::min(bounds.w, bounds.h)));
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface);
}


///////////////////////////////////////////////////////////////////////////
//MultiStateButton
void MultiStateButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::MultiStateButton *control=static_cast<controls::MultiStateButton *>(baseControl);
    const String name=control->getStateSurface();
    const auto &registry=tokyonight::surfaceRegistry();
    const auto found=name.empty()?registry.end():registry.find(name);

    if(found == registry.end())
    {
        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, buttonSurface(control));
        return;
    }

    tokyonight::Surface surface=*found->second;

    if(control->isDisabled())
    {
        // the disabled colours in the state's own shape
        surface.top=tokyonight::ButtonDisabled.top;
        surface.bottom=tokyonight::ButtonDisabled.bottom;
        surface.border=tokyonight::ButtonDisabled.border;
    }
    else
    {
        if(control->isDepressed() || control->isHovered())
        {
            const float t=control->isDepressed()?0.6f:0.35f;

            surface.top=towards(surface.top, surface.border, t);
            surface.bottom=towards(surface.bottom, surface.border, t);
        }
        // the focus ring stays on through a hover
        if(control->isFocussed())
            surface.border=tokyonight::ButtonFocus.border;
    }
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface);
}


///////////////////////////////////////////////////////////////////////////
//Switch
void Switch::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::Switch *control=static_cast<controls::Switch *>(baseControl);
    // mixed, the off look (the thumb at the centre)
    const bool on=control->isOn() && !control->asValueEditor()->isMixed();
    const tokyonight::Surface *track;
    const tokyonight::Surface *thumb;

    if(control->isDisabled())
    {
        track=on?&tokyonight::SwitchTrackOnDisabled:&tokyonight::SwitchTrackDisabled;
        thumb=&tokyonight::SwitchThumbDisabled;
    }
    else
    {
        if(control->isHovered() || control->isDepressed())
            track=on?&tokyonight::SwitchTrackOnHover:&tokyonight::SwitchTrackOffHover;
        else if(on)
            track=control->asValueEditor()->isInherited()?&tokyonight::SwitchInherited:&tokyonight::SwitchTrackOn;
        else
            track=&tokyonight::SwitchTrackOff;
        thumb=on?&tokyonight::SwitchThumbOn:&tokyonight::SwitchThumbOff;
    }

    const Rect &bounds=control->getRenderBounds();
    Rect trackRect=control->getTrackRect();
    Rect thumbRect=control->getThumbRect();

    trackRect.x+=bounds.x;
    trackRect.y+=bounds.y;
    thumbRect.x+=bounds.x;
    thumbRect.y+=bounds.y;

    tokyonight::Surface trackSurface=*track;

    if(!control->isDisabled() && control->isFocussed())
    {
        trackSurface.border=tokyonight::SwitchFocus.border;
        trackSurface.borderWidth=tokyonight::SwitchFocus.borderWidth;
    }
    trackSurface.radius=std::min(trackSurface.radius, 0.5f*float(std::min(trackRect.w, trackRect.h)));
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, trackSurface, trackRect);

    if(baseControl->visible())
    {
        const float radius=std::min(thumb->radius, 0.5f*float(std::min(thumbRect.w, thumbRect.h)));

        renderer->drawRoundedRect(m_primitives[1], thumbRect, radius, thumb->borderWidth,
            thumb->top, thumb->bottom, thumb->border, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}


///////////////////////////////////////////////////////////////////////////
//CollapsiblePanelHeader
void CollapsiblePanelHeader::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::internal::CollapsiblePanelHeader *header=
        static_cast<controls::internal::CollapsiblePanelHeader *>(baseControl);
    const auto &colors=baseControl->getSkin()->Colors.CollapsiblePanel;
    const tokyonight::Surface *state;
    gweni::Color glyph=colors.Chevron;

    if(header->isDisabled())
    {
        state=&tokyonight::CollapsiblePanelHeaderDisabled;
        glyph=colors.ChevronDisabled;
    }
    else if(header->isDepressed())
        state=&tokyonight::CollapsiblePanelHeaderDown;
    else if(header->isHovered())
        state=&tokyonight::CollapsiblePanelHeaderHover;
    else
        state=&tokyonight::CollapsiblePanelHeader;

    tokyonight::Surface surface=*state;

    if(!header->isDisabled() && header->isFocussed())
    {
        surface.border=tokyonight::CollapsiblePanelHeaderFocus.border;
        surface.borderWidth=tokyonight::CollapsiblePanelHeaderFocus.borderWidth;
    }
    tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, surface);

    const gweni::Rect r=baseControl->getRenderBounds();

    if(baseControl->visible() && r.w > 0 && r.h > 0)
    {
        // kind 1's directions: 0 down, 3 right
        gweni::Rect chevron=header->getChevronRect();

        chevron.x+=r.x;
        chevron.y+=r.y;

        renderer->drawIcon(m_primitives[1], chevron, 1, header->isExpanded()?0:3, glyph,
            baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}
///////////////////////////////////////////////////////////////////////////
//Spinner
void Spinner::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    if(!baseControl->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        renderer->hidePrimitive(m_primitives[1]);
        return;
    }

    controls::Spinner *control=static_cast<controls::Spinner *>(baseControl);
    const Rect &bounds=control->getRenderBounds();
    const float thickness=control->getThickness();
    const int z=baseControl->getZIndex();

    // stopped, the still ring covers the track: two rings on one circle would
    // show the track's edge round it
    if(control->showsTrack() && control->isSpinning())
        renderer->drawArc(m_primitives[0], bounds, 0.0f, 1.0f, thickness, tokyonight::SpinnerTrack.top, z);
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(control->isSpinning())
        renderer->drawArc(m_primitives[1], bounds, control->getArcStart(), control->getArcSweep(), thickness,
            tokyonight::SpinnerArc.top, z+1);
    else
        renderer->drawArc(m_primitives[1], bounds, 0.0f, 1.0f, thickness, tokyonight::SpinnerStopped.top, z+1);
}


///////////////////////////////////////////////////////////////////////////
//Badge
void Badge::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    ControlRegister<Badge>::generate(renderer, baseControl);

    if(!m_hasText)
    {
        renderer->generateTextPrimitive(m_textId);
        m_hasText=true;
    }
}

void Badge::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty() || !m_hasText)
        return;

    controls::Badge *badge=static_cast<controls::Badge *>(baseControl);
    const bool visible=badge->visible();

    if(visible)
    {
        const tokyonight::Surface &surface=tokyonight::Badge;
        const Rect &bounds=badge->getRenderBounds();
        const float radius=std::min(surface.radius, 0.5f*float(std::min(bounds.w, bounds.h)));
        const int z=badge->getAttachedZIndex();

        renderer->drawRoundedRect(m_primitives[0], bounds, radius, surface.borderWidth, surface.top,
            surface.bottom, surface.border, z);
        renderer->setDrawColor(badge->getSkin()->Colors.BadgeText);
        renderer->renderText(m_textId, badge->getFont(), badge->textOrigin(), z, badge->getText());
    }

    const int stateChange=badge->getStateChange();

    if((stateChange & controls::StateChange_Visibility) || (stateChange & controls::StateChange_Created))
    {
        renderer->showPrimitive(visible?4:0, m_primitives[0]);
        if(visible)
            renderer->showText(m_textId);
        else
            renderer->hideText(m_textId);
    }
}

void Badge::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    ControlRegister<Badge>::remove(renderer, baseControl);

    if(m_hasText)
    {
        renderer->releaseTextPrimitive(m_textId);
        m_hasText=false;
    }
}


///////////////////////////////////////////////////////////////////////////
//StatusBar
size_t StatusBar::Background;
size_t StatusBar::Selection;
BorderedPrimitive StatusBar::BackgroundPrimitive;

void StatusBar::staticInit(TexturedSkin *skin)
{
    Background=skin->getTextureEntryId("StatusBar.Background");
    BackgroundPrimitive.init(skin, Background);
    Selection=skin->getTextureEntryId("StatusBar.Selection");

    m_staticInit=true;
}

//void StatusBar::generate(renderer::Base *renderer, controls::Base *baseControl)
//{}

void StatusBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::StatusBar);
}

//void StatusBar::remove(renderer::Base *renderer, controls::Base *baseControl)
//{}


///////////////////////////////////////////////////////////////////////////
//TabButton
//
size_t TabButton::Button;
BorderedPrimitive TabButton::ButtonPrimitive;

void TabButton::staticInit(TexturedSkin *skin)
{
    Button=skin->getTextureEntryId("TabButton");
    ButtonPrimitive.init(skin, Button);
    m_staticInit=true;
}

// A notebook tab (tokyoNight.h, "Tabs"). Every tab is square on the corners
// facing the page and has no border on that side. The strip reaches into the
// page by TabStrip::PageOverlap, so every tab is drawn PageOverlap short of the
// page, up to the frame's outer edge. The selected tab draws the rest of its
// bounds in the frame's fill and reaches over the frame's border from there by
// that border's width in device px (drawRoundedRect's reach), so it covers
// exactly the frame's border rows (columns) and opens into the page at any
// scale: a logical unit of overlap snaps to 1 or 2 px by its position at a
// fractional one, while the border is max(1, snap(width)) px everywhere. An
// unselected tab is also drawn UnselectedOuterInset shorter on the outer side,
// so the frame's border runs on under it, and UnselectedEndInset in at each end
// along the row, so a tab after the selected one (drawn over it: tabs overlap by
// a unit and the later one is in front) leaves its border alone; only its own
// state picks what it draws, so a selection writes the two tabs alone. A
// disabled tab looks unselected and does not hover.
void TabButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::TabButton *control=static_cast<controls::TabButton *>(baseControl);
    controls::TabControl *tabControl=control->getTabControl();
    const DockPosition side=tabControl?tabControl->getTabStrip()->getDock():DockPosition::Top;
    const bool disabled=control->isDisabled();
    const bool selected=control->isActive() && !disabled;
    const tokyonight::Surface &surface=selected?tokyonight::TabActive
        :(!disabled && control->isTabHovered())?tokyonight::TabHover:tokyonight::TabInactive;
    const int outer=selected?0:UnselectedOuterInset;
    const int inner=controls::TabStrip::PageOverlap;
    const float reach=selected?tokyonight::TabControl.borderWidth:0.0f;
    const int end=selected?0:UnselectedEndInset;
    Rect rect=control->getRenderBounds();
    uint8_t edges=0;

    switch(side)
    {
    case DockPosition::Bottom:
        edges=renderer::SquareTopLeft|renderer::SquareTopRight|renderer::NoBorderTop;
        rect=Rect(rect.x+end, rect.y+inner, rect.w-2*end, rect.h-inner-outer);
        break;
    case DockPosition::Left:
        edges=renderer::SquareTopRight|renderer::SquareBottomRight|renderer::NoBorderRight;
        rect=Rect(rect.x+outer, rect.y+end, rect.w-outer-inner, rect.h-2*end);
        break;
    case DockPosition::Right:
        edges=renderer::SquareTopLeft|renderer::SquareBottomLeft|renderer::NoBorderLeft;
        rect=Rect(rect.x+inner, rect.y+end, rect.w-inner-outer, rect.h-2*end);
        break;
    default:
        edges=renderer::SquareBottomLeft|renderer::SquareBottomRight|renderer::NoBorderBottom;
        rect=Rect(rect.x+end, rect.y+outer, rect.w-2*end, rect.h-outer-inner);
        break;
    }

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface, rect, edges, reach);
}

///////////////////////////////////////////////////////////////////////////
//TabControl
size_t TabControl::Control;
size_t TabControl::HeaderBar;
BorderedPrimitive TabControl::ControlPrimitive;
BorderedPrimitive TabControl::HeaderBarPrimitive;

void TabControl::staticInit(TexturedSkin *skin)
{
    TabItem<TabTop>::staticInit(skin);
    TabItem<TabBottom>::staticInit(skin);
    TabItem<TabLeft>::staticInit(skin);
//    TabItem<TabRight>::staticInit(skin);

    Control=skin->getTextureEntryId("TabControl.Control");
    HeaderBar=skin->getTextureEntryId("TabControl.HeaderBar");

    ControlPrimitive.init(skin, Control);
    HeaderBarPrimitive.init(skin, HeaderBar);

    m_staticInit=true;
}

// Draws nothing: the strip shows the parent's background, and the page frame
// (TabControlInner) is the only frame (requiredPrimitives() is 0).
void TabControl::update(renderer::Base * /*renderer*/, controls::Base * /*baseControl*/)
{
}

///////////////////////////////////////////////////////////////////////////
//DockTitleBar
void DockTitleBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Panel);
}

///////////////////////////////////////////////////////////////////////////
//DockDragOverlay
void DockDragOverlay::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::internal::DockDragOverlay *overlay=static_cast<controls::internal::DockDragOverlay *>(baseControl);
    const int z=baseControl->getZIndex();
    const bool visible=baseControl->visible();
    const bool moved=(z != m_z);

    m_z=z;
    for(size_t i=0; i < m_primitives.size(); ++i)
    {
        Drawn want;

        if(i == 0)
        {
            want.shown=visible && overlay->isPreviewShown();
            want.rect=overlay->getPreview();
        }
        else
        {
            const controls::internal::DockDragOverlay::Target &target=overlay->getTarget((int)i-1);

            want.shown=visible && target.shown;
            want.hot=target.hot;
            want.rect=target.rect;
        }

        Drawn &drawn=m_drawn[i];

        if(!want.shown)
        {
            if(drawn.shown)
                renderer->hidePrimitive(m_primitives[i]);
            drawn=Drawn();
            continue;
        }
        if(drawn.shown && !moved && (drawn.hot == want.hot) && (drawn.rect == want.rect))
            continue;

        const tokyonight::Surface &s=(i == 0)?tokyonight::DockPreview:
            (want.hot?tokyonight::DockTargetHot:tokyonight::DockTarget);

        renderer->drawRoundedRect(m_primitives[i], want.rect, s.radius, s.borderWidth, s.top, s.bottom,
            s.border, z+((i == 0)?0:1));
        if(!drawn.shown)
            renderer->showPrimitive(4, m_primitives[i]);
        drawn=want;
    }
}

///////////////////////////////////////////////////////////////////////////
//Text
void Text::staticInit(TexturedSkin *skin)
{
    m_staticInit=true;
}

void Text::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    m_primitives.resize(1);

    renderer->generateTextPrimitive(m_primitives[0]);
}

void Text::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    // property::Text, which once reported "Text" too, is PropertyText now
    // (typeNameClashes()); dynamic_cast still bails on anything that isn't
    // really an internal::Text (another class named Text) instead of
    // corrupting memory via a bad static_cast.
    controls::internal::Text *control=dynamic_cast<controls::internal::Text *>(baseControl);

    if(!control)
        return;

    const gweni::Color &color=control->getTextColor();
    const gweni::Color &colorOverride=control->getTextColorOverride();

    if(colorOverride.a == 0)
        renderer->setDrawColor(color);
    else
        renderer->setDrawColor(colorOverride);

//    renderer->renderText(m_primitives[0], control->getFont(),
//        gweni::Point(control->getPadding().left, control->getPadding().top), control->getZIndex(),
//        control->getText());

    // Wrapped, the string is drawn by the line children; drawn here as well it
    // would lie as one long line over the first of them.
    static const String noText;

    renderer->renderText(m_primitives[0], control->getFont(),
        control->textOrigin(), control->getZIndex(),
        control->wrap()?noText:control->getText());

    if((baseControl->getStateChange() & controls::StateChange_Visibility) || 
        (baseControl->getStateChange() & controls::StateChange_Created))
    {
        if(!baseControl->visible())
            renderer->hideText(m_primitives[0]);
        else
            renderer->showText(m_primitives[0]);
    }
}

void Text::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    if(!m_primitives.empty())
        renderer->releaseTextPrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//CodeLineText: a CodeEditor line's run, drawn with its tokens' colour spans
//(renderText's span overload) in the Text's colour outside them. A renderer of
//its own, so the plain Text's stays the plain call alone.
void CodeLineText::staticInit(TexturedSkin *skin)
{
    m_staticInit=true;
}

void CodeLineText::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    m_primitives.resize(1);

    renderer->generateTextPrimitive(m_primitives[0]);
}

void CodeLineText::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    auto *control=dynamic_cast<controls::internal::CodeLineText *>(baseControl);

    if(!control)
        return;

    const gweni::Color &colorOverride=control->getTextColorOverride();

    renderer->setDrawColor((colorOverride.a == 0)?control->getTextColor():colorOverride);
    renderer->renderText(m_primitives[0], control->getFont(), control->textOrigin(), control->getZIndex(),
        control->getText(), control->getColorSpans());

    if((baseControl->getStateChange() & controls::StateChange_Visibility) ||
        (baseControl->getStateChange() & controls::StateChange_Created))
    {
        if(!baseControl->visible())
            renderer->hideText(m_primitives[0]);
        else
            renderer->showText(m_primitives[0]);
    }
}

void CodeLineText::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    if(!m_primitives.empty())
        renderer->releaseTextPrimitive(m_primitives[0]);
}




///////////////////////////////////////////////////////////////////////////
//HexViewText: a HexView row's hex or ASCII run with its colour spans, as a
//CodeEditor line's (CodeLineText).
void HexViewText::generate(renderer::Base *renderer, controls::Base *)
{
    m_primitives.resize(1);

    renderer->generateTextPrimitive(m_primitives[0]);
}

void HexViewText::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(baseControl->getStateChange() == controls::StateChange_Nothing)
        return;

    auto *control=dynamic_cast<controls::internal::HexViewText *>(baseControl);

    if(!control)
        return;

    const gweni::Color &colorOverride=control->getTextColorOverride();

    renderer->setDrawColor((colorOverride.a == 0)?control->getTextColor():colorOverride);
    renderer->renderText(m_primitives[0], control->getFont(), control->textOrigin(), control->getZIndex(),
        control->getText(), control->getColorSpans());

    if((baseControl->getStateChange() & controls::StateChange_Visibility) ||
        (baseControl->getStateChange() & controls::StateChange_Created))
    {
        if(!baseControl->visible())
            renderer->hideText(m_primitives[0]);
        else
            renderer->showText(m_primitives[0]);
    }
}

void HexViewText::remove(renderer::Base *renderer, controls::Base *)
{
    if(!m_primitives.empty())
        renderer->releaseTextPrimitive(m_primitives[0]);
}

///////////////////////////////////////////////////////////////////////////
//TextBox
size_t TextBox::Normal;
size_t TextBox::Focus;
size_t TextBox::Disabled;
BorderedPrimitive TextBox::NormalPrimitive;

void TextBox::staticInit(TexturedSkin *skin)
{
    Normal=skin->getTextureEntryId("TextBox.Normal");
    Focus=skin->getTextureEntryId("TextBox.Focus");
    Disabled=skin->getTextureEntryId("TextBox.Disabled");

    m_staticInit=true;
}

void TextBox::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

// A rect in the box's own coordinates moved to its parent's (the render offset
// takes it on to the canvas) and cut to the box, which clips its text the same.
static Rect inBox(const Rect &local, const Rect &box)
{
    const int x0=std::max(box.x+local.x, box.x);
    const int y0=std::max(box.y+local.y, box.y);
    const int x1=std::min(box.x+local.x+local.w, box.x+box.w);
    const int y1=std::min(box.y+local.y+local.h, box.y+box.h);

    return Rect(x0, y0, std::max(x1-x0, 0), std::max(y1-y0, 0));
}

// [1] a TextBox's selection at the text's z, behind every glyph
// (renderer::Base::renderText), [2] its caret at the overlay z, in front of
// the whole subtree, a multiline box's line children included, and [3], from
// the first composition on, the composing text's underline. They are drawn
// only while the box has the focus. A blink (\p blinkOnly) shows or hides [2]
// and writes nothing else; any other change rewrites what is shown, and a
// hidden primitive's geometry is rewritten when it is shown next
// (\p caretStale). TextBox's and SearchComboBoxField's.
static void paintTextBoxMarks(renderer::Base *renderer, std::vector<size_t> &primitives,
    controls::TextBox *box, bool blinkOnly, bool &caretStale)
{
    const bool focused=box->visible() && box->isFocussed();
    // the field part: the box less its message line (TextBox::getMessageRoom)
    Rect bounds=box->getRenderBounds();

    bounds.h=box->getFieldHeight();
    // and less a part the text does not draw under (a FilePathEditor's browse
    // button): the selection and caret are cut where the text is
    bounds.w=std::max(0, bounds.w-box->textClipRightInset());

    if(!blinkOnly)
    {
        const Rect selection=inBox(box->getSelectionBounds(), bounds);
        const tokyonight::Surface &fill=tokyonight::TextSelection;

        if(focused && selection.w > 0 && selection.h > 0)
            renderer->drawRoundedRect(primitives[1], selection, fill.radius, fill.borderWidth,
                fill.top, fill.bottom, fill.border, box->getTextZIndex());
        else
            renderer->hidePrimitive(primitives[1]);

        // [3] an input method's composition's underline, at the text's z in
        // the text's colour, its slot taken by the first composition
        const Rect underline=inBox(box->getCompositionBounds(), bounds);

        if(focused && box->isComposing() && underline.w > 0 && underline.h > 0)
        {
            if(primitives.size() < 4)
            {
                primitives.resize(4);
                renderer->generatePrimitive(primitives[3]);
            }
            renderer->setDrawColor(box->getTextColor());
            renderer->drawFilledRect(primitives[3], underline, box->getTextZIndex());
        }
        else if(primitives.size() >= 4)
            renderer->hidePrimitive(primitives[3]);

        caretStale=true;
    }

    const Rect caret=inBox(box->getCaretBounds(), bounds);

    if(!focused || !box->showsCaret() || !box->isCaretVisible() || caret.w <= 0 || caret.h <= 0)
    {
        renderer->hidePrimitive(primitives[2]);
        return;
    }

    if(caretStale)
    {
        renderer->setDrawColor(box->getSkin()->Colors.Label.Default);
        renderer->drawFilledRect(primitives[2], caret, box->getOverlayZIndex());
        caretStale=false;
    }
    else
        renderer->showPrimitive(1, primitives[2]);
}

// [0] the box, then its selection and caret (paintTextBoxMarks).
void TextBox::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 3)
        return;

    controls::TextBox *box=dynamic_cast<controls::TextBox *>(baseControl);

    if(!box)
        return;

    const bool blinkOnly=(box->getStateChange() == controls::StateChange_Caret);
    Rect bounds=box->getRenderBounds();

    bounds.h=box->getFieldHeight();

    if(!blinkOnly)
    {
        const bool error=box->hasError();
        const tokyonight::Surface *surface=error?&tokyonight::TextBoxError:&tokyonight::TextBox;
        if(box->isDisabled())
            surface=error?&tokyonight::TextBoxErrorDisabled:&tokyonight::TextBoxDisabled;
        else if(box->isDropHighlighted())
            surface=&tokyonight::TextBoxDropTarget;
        else if(box->isFocussed())
            surface=error?&tokyonight::TextBoxErrorFocus:&tokyonight::TextBoxFocus;

        tokyonight::paintSurface(renderer, m_primitives.data(), box, *surface, bounds);
    }

    paintTextBoxMarks(renderer, m_primitives, box, blinkOnly, m_caretStale);
}

void TextBox::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//SearchComboBoxField
void SearchComboBoxField::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

// No frame: the box's surface is behind the field. [0] is kept hidden, so
// the slots line up with a TextBox's.
void SearchComboBoxField::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 3)
        return;

    controls::TextBox *box=static_cast<controls::TextBox *>(baseControl);
    const bool blinkOnly=(box->getStateChange() == controls::StateChange_Caret);

    if(!blinkOnly)
        renderer->hidePrimitive(m_primitives[0]);

    paintTextBoxMarks(renderer, m_primitives, box, blinkOnly, m_caretStale);
}

void SearchComboBoxField::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//ToolTip
void ToolTip::staticInit(TexturedSkin *skin)
{
    m_staticInit=true;
}

void ToolTip::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void ToolTip::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Tooltip);
}

void ToolTip::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//Popup
void Popup::staticInit(TexturedSkin *skin)
{
    m_staticInit=true;
}

void Popup::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Popup::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Menu);
}

void Popup::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}


///////////////////////////////////////////////////////////////////////////
//Tree
size_t Tree::Background;
size_t Tree::Minus;
size_t Tree::Plus;
BorderedPrimitive Tree::BackgroundPrimitive;

void Tree::staticInit(TexturedSkin *skin)
{
    Background=skin->getTextureEntryId("Tree.Background");
    Plus=skin->getTextureEntryId("Tree.Plus");
    Minus=skin->getTextureEntryId("Tree.Minus");

    BackgroundPrimitive.init(skin, Background);

    m_staticInit=true;
}

void Tree::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Tree::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::PanelDark);
}

void Tree::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//TreeNode
void TreeNode::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    const controls::TreeNode *node=dynamic_cast<const controls::TreeNode *>(baseControl);

    if(!node || !baseControl->visible())
    {
        for(size_t primitive : m_primitives)
            renderer->hidePrimitive(primitive);
        return;
    }

    // a render bounds is in the parent's coordinates, which for a child node is
    // its parent node's inner panel: the panel spans that node's width
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const gweni::Color line=baseControl->getSkin()->Colors.Tree.Lines;
    const int z=baseControl->getZIndex();
    // a node placed in the TreeControl without addNode() is a root too
    const controls::TreeNode *parent=node->isRoot()?nullptr:gweni_cast<controls::TreeNode>(node->getParent());

    if(parent && !gweni_cast<controls::TreeControl>(node->getParent()) && parent->getInnerPanel())
    {
        // from the parent's line, at its x in the panel, to one unit short of
        // the toggle's chevron (OpenToggleButton draws it 6/10 of the square,
        // centred), or of the title of a node with no toggle
        const int start=parent->lineX()-parent->getInnerPanel()->getX();
        const gweni::Rect &toggle=node->getToggleBounds();
        const int end=bounds.x+(node->hasToggle()
            ?toggle.x+(toggle.w-toggle.w*6/10)/2-1
            :node->getTitleBounds().x-1);
        const int y=bounds.y+node->stubY();

        // as a Separator's rule: the quad reaches one unit past the line on
        // both sides across it, and the stroke is drawn through its middle
        if(end > start)
            renderer->drawIcon(m_primitives[0], gweni::Rect(start, y-1, end-start, 3), 6, 0, line, z);
        else
            renderer->hidePrimitive(m_primitives[0]);
    }
    else
        renderer->hidePrimitive(m_primitives[0]);

    const controls::TreeNode *last=(node->isOpen() && node->hasToggle())?node->lastChildNode():nullptr;

    if(last)
    {
        // down from under the toggle, through the last child's stub row
        const gweni::Rect &toggle=node->getToggleBounds();
        const int x=bounds.x+node->lineX();
        const int top=bounds.y+toggle.y+toggle.h-2;
        const int bottom=bounds.y+node->childPanelY()+last->getY()+last->stubY()+1;

        if(bottom > top)
            renderer->drawIcon(m_primitives[1], gweni::Rect(x-1, top, 3, bottom-top), 6, 1, line, z);
        else
            renderer->hidePrimitive(m_primitives[1]);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SpinBox
size_t SpinBox::UpNormal;
size_t SpinBox::UpHover;
size_t SpinBox::UpDown;
size_t SpinBox::UpDisabled;
size_t SpinBox::DownNormal;
size_t SpinBox::DownHover;
size_t SpinBox::DownDown;
size_t SpinBox::DownDisabled;
BorderedPrimitive SpinBox::BackgroundPrimitive;

void SpinBox::staticInit(TexturedSkin *skin)
{
//    Background=skin->getTextureEntryId("SpinBox.Background");
//    Plus=skin->getTextureEntryId("SpinBox.Plus");
//    Minus=skin->getTextureEntryId("SpinBox.Minus");
    m_staticInit=true;
}

//void SpinBox::generate(renderer::Base *renderer, controls::Base *baseControl)
//{}

void SpinBox::update(renderer::Base *renderer, controls::Base *baseControl)
{}

//void SpinBox::remove(renderer::Base *renderer, controls::Base *baseControl)
//{}

///////////////////////////////////////////////////////////////////////////
//SplitterBar
void SplitterBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::SplitterBar *bar=static_cast<controls::SplitterBar *>(baseControl);

    // a bar that does not draw its background stays hidden on hover and drag
    // too; setShouldDrawBackground() marks only StateChange_Background, so the
    // slot is shown (drawRoundedRect) or hidden here on every update, not only
    // on a visibility change as paintSurface() does
    if(!bar->visible() || !bar->shouldDrawBackground())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const tokyonight::Surface *surface;

    if(bar->isDisabled())
        surface=&tokyonight::SplitterBarDisabled;
    else if(bar->isDepressed())
        surface=&tokyonight::SplitterBarDown;
    else if(bar->isHovered())
        surface=&tokyonight::SplitterBarHover;
    else
        surface=&tokyonight::SplitterBar;

    renderer->drawRoundedRect(m_primitives[0], bar->getRenderBounds(), surface->radius,
        surface->borderWidth, surface->top, surface->bottom, surface->border, bar->getZIndex());
}

//SplitContainerBar
void SplitContainerBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    controls::internal::SplitContainerBar *bar=static_cast<controls::internal::SplitContainerBar *>(baseControl);

    if(!bar->visible())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }

    const tokyonight::Surface *surface;

    if(bar->isDisabled())
        surface=&tokyonight::SplitContainerBarDisabled;
    else if(bar->isDepressed())
        surface=&tokyonight::SplitContainerBarDown;
    else if(bar->isHovered())
        surface=&tokyonight::SplitContainerBarHover;
    else if(bar->isFocussed())
        surface=&tokyonight::SplitContainerBarFocus;
    else
        surface=&tokyonight::SplitContainerBar;

    renderer->drawRoundedRect(m_primitives[0], bar->getRenderBounds(), surface->radius,
        surface->borderWidth, surface->top, surface->bottom, surface->border, bar->getZIndex());
}

///////////////////////////////////////////////////////////////////////////
//Window
size_t Window::Normal;
size_t Window::Inactive;
BorderedPrimitive Window::NormalPrimitive;

void Window::staticInit(TexturedSkin *skin)
{
    Normal=skin->getTextureEntryId("Window.Normal");
    Inactive=skin->getTextureEntryId("Window.Inactive");

    NormalPrimitive.init(skin, Normal);

    m_staticInit=true;
}

void Window::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Window::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    // a window whose body is off (setShouldDrawBackground(false): an app draws
    // its own surface under the content) hides its primitive
    if(!baseControl->shouldDrawBackground())
    {
        renderer->hidePrimitive(m_primitives[0]);
        return;
    }
    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::Window);
}

void Window::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//Dialog, DialogTitleBar, DialogFooter
void Dialog::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Dialog::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    const int shadow=dialogs::Dialog::ShadowSize;
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const gweni::Rect panel(bounds.x, bounds.y, std::max(0, bounds.w-shadow), std::max(0, bounds.h-shadow));
    const gweni::Rect behind(panel.x+shadow, panel.y+shadow, panel.w, panel.h);
    const int zIndex=baseControl->getZIndex();
    const bool visible=baseControl->visible();

    if(visible)
    {
        const tokyonight::Surface &s=tokyonight::DialogShadow;
        renderer->drawRoundedRect(m_primitives[0], behind, s.radius, s.borderWidth, s.top, s.bottom,
            s.border, zIndex);

        // +1, over the shadow (depthLayers() reserves it)
        const tokyonight::Surface &p=tokyonight::Dialog;
        renderer->drawRoundedRect(m_primitives[1], panel, p.radius, p.borderWidth, p.top, p.bottom,
            p.border, zIndex+1);
    }

    const unsigned int changes=baseControl->getStateChange();
    if((changes&controls::StateChange_Visibility) || (changes&controls::StateChange_Created))
    {
        renderer->showPrimitive(visible?4:0, m_primitives[0]);
        renderer->showPrimitive(visible?4:0, m_primitives[1]);
    }
}

void Dialog::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

void DialogTitleBar::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void DialogTitleBar::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::DialogTitle,
        baseControl->getRenderBounds(), renderer::SquareBottomLeft|renderer::SquareBottomRight);
}

void DialogTitleBar::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

void DialogFooter::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void DialogFooter::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.empty())
        return;

    tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::DialogFooter,
        baseControl->getRenderBounds(), renderer::SquareTopLeft|renderer::SquareTopRight);
}

void DialogFooter::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//Toast
void Toast::generate(renderer::Base *renderer, controls::Base *baseControl)
{
    generatePrimitives(renderer, requiredPrimitives());
}

void Toast::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::Toast *toast=static_cast<controls::Toast *>(baseControl);
    const gweni::Rect bounds=baseControl->getRenderBounds();
    const int zIndex=baseControl->getZIndex();
    const bool visible=baseControl->visible();

    if(visible)
    {
        const tokyonight::Surface &panel=tokyonight::Toast;
        renderer->drawRoundedRect(m_primitives[0], bounds, panel.radius, panel.borderWidth, panel.top,
            panel.bottom, panel.border, zIndex);

        const tokyonight::Surface *accent=&tokyonight::ToastInfo;
        switch(toast->getKind())
        {
        case controls::ToastKind::Info: accent=&tokyonight::ToastInfo; break;
        case controls::ToastKind::Positive: accent=&tokyonight::ToastPositive; break;
        case controls::ToastKind::Warning: accent=&tokyonight::ToastWarning; break;
        case controls::ToastKind::Negative: accent=&tokyonight::ToastNegative; break;
        }

        // inside the panel's border, its corners on the panel's side square
        const int inset=std::max(1, static_cast<int>(panel.borderWidth));
        const gweni::Rect strip(bounds.x+inset+1, bounds.y+inset+2, controls::Toast::AccentWidth,
            std::max(0, bounds.h-2*inset-4));
        renderer->drawRoundedRect(m_primitives[1], strip, accent->radius, accent->borderWidth, accent->top,
            accent->bottom, accent->border, zIndex+1);
    }

    const unsigned int changes=baseControl->getStateChange();
    if((changes&controls::StateChange_Visibility) || (changes&controls::StateChange_Created))
    {
        renderer->showPrimitive(visible?4:0, m_primitives[0]);
        renderer->showPrimitive(visible?4:0, m_primitives[1]);
    }
}

void Toast::remove(renderer::Base *renderer, controls::Base *baseControl)
{
    releasePrimitives(renderer);
}

///////////////////////////////////////////////////////////////////////////
//WindowCloseButton, WindowMaximizeButton, WindowMinimizeButton
void WindowButtonPainter::paint(renderer::Base *renderer, const std::vector<size_t> &primitives,
    controls::Base *baseControl, const tokyonight::Surface &hover,
    const tokyonight::Surface &down, const gweni::Color &activeGlyph, int kind)
{
    if(primitives.size() < 2)
        return;

    controls::Button *button=static_cast<controls::Button *>(baseControl);
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=tokyonight::FgDark;

    if(button->isDisabled())
        glyph=tokyonight::Muted;
    else if(button->isDepressed())
    {
        surface=&down;
        glyph=activeGlyph;
    }
    else if(button->isHovered())
    {
        surface=&hover;
        glyph=activeGlyph;
    }
    else
        surface=&tokyonight::WindowButton;

    // a transparent rect would still write depth over the title bar behind it, so
    // a surface with nothing to show hides its slot instead (drawRoundedRect shows it)
    const bool fill=surface && (surface->top.a || surface->bottom.a ||
        (surface->borderWidth > 0.0f && surface->border.a));
    const bool visible=baseControl->visible();
    const gweni::Rect bounds=baseControl->getRenderBounds();

    if(visible && fill)
        renderer->drawRoundedRect(primitives[0], bounds, surface->radius, surface->borderWidth,
            surface->top, surface->bottom, surface->border, baseControl->getZIndex());
    else
        renderer->hidePrimitive(primitives[0]);

    if(visible)
    {
        const gweni::Rect glyphRect(bounds.x+(bounds.w-GlyphSize)/2, bounds.y+(bounds.h-GlyphSize)/2,
            GlyphSize, GlyphSize);

        renderer->drawIcon(primitives[1], glyphRect, kind, 0, glyph, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(primitives[1]);
}

// Tokyo Night's red is light, so the cross turns dark on it
void WindowCloseButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    WindowButtonPainter::paint(renderer, m_primitives, baseControl, tokyonight::WindowCloseHover,
        tokyonight::WindowCloseDown, tokyonight::Bg, 2);
}

// a square, or the restore glyph (two offset squares) while maximized
void WindowMaximizeButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    controls::WindowMaximizeButton *button=static_cast<controls::WindowMaximizeButton *>(baseControl);

    WindowButtonPainter::paint(renderer, m_primitives, baseControl, tokyonight::ButtonHover,
        tokyonight::ButtonDown, tokyonight::Fg, button->isMaximized()?5:4);
}

void WindowMinimizeButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    WindowButtonPainter::paint(renderer, m_primitives, baseControl, tokyonight::ButtonHover,
        tokyonight::ButtonDown, tokyonight::Fg, 3);
}

///////////////////////////////////////////////////////////////////////////
//IconButton
void IconButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::IconButton *button=static_cast<controls::IconButton *>(baseControl);
    const auto &colors=baseControl->getSkin()->Colors.Button;
    const bool on=button->isToggle() && button->getToggleState();
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=on ? tokyonight::ButtonOn.border : colors.Normal;

    if(button->isDisabled())
        glyph=colors.Disabled;
    else if(button->isDepressed())
        surface=&tokyonight::ButtonDown;
    else if(button->isHovered())
    {
        surface=on ? &tokyonight::ButtonOnHover : &tokyonight::ButtonHover;
        if(!on)
            glyph=colors.Hover;
    }
    else if(on)
        surface=&tokyonight::ButtonOn;

    const bool visible=baseControl->visible();
    const gweni::Rect bounds=baseControl->getRenderBounds();

    if(visible && surface)
        renderer->drawRoundedRect(m_primitives[0], bounds, surface->radius, surface->borderWidth,
            surface->top, surface->bottom, surface->border, baseControl->getZIndex());
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(visible)
    {
        const int shorter=std::min(bounds.w, bounds.h);
        const int pad=std::max(3, shorter/5);
        const int side=std::max(1, shorter-2*pad);
        const gweni::Rect glyphRect(bounds.x+(bounds.w-side)/2, bounds.y+(bounds.h-side)/2, side, side);

        renderer->drawIcon(m_primitives[1], glyphRect, button->icon(), button->iconDirection(), glyph,
            baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

///////////////////////////////////////////////////////////////////////////
//OpenToggleButton
void OpenToggleButton::update(renderer::Base *renderer, controls::Base *baseControl)
{
    if(m_primitives.size() < 2)
        return;

    controls::Button *button=static_cast<controls::Button *>(baseControl);
    const tokyonight::Surface *surface=nullptr;
    gweni::Color glyph=tokyonight::FgDark;

    if(button->isDisabled())
        glyph=tokyonight::Muted;
    else if(button->isDepressed())
    {
        surface=&tokyonight::ButtonDown;
        glyph=tokyonight::Fg;
    }
    else if(button->isHovered())
    {
        surface=&tokyonight::ButtonHover;
        glyph=tokyonight::Fg;
    }

    const bool visible=baseControl->visible();

    // at rest there is no surface: a hidden slot, not a transparent rect that
    // would write depth over the node behind it
    if(visible && surface)
        tokyonight::paintSurface(renderer, &m_primitives[0], baseControl, *surface);
    else
        renderer->hidePrimitive(m_primitives[0]);

    if(visible)
    {
        // kind 1's directions: 0 down, 3 right
        const int dir=button->getToggleState()?0:3;
        const gweni::Rect r=baseControl->getRenderBounds();
        const int sz=((r.w<r.h)?r.w:r.h)*6/10;
        const gweni::Rect chevron{ r.x+(r.w-sz)/2, r.y+(r.h-sz)/2, sz, sz };

        renderer->drawIcon(m_primitives[1], chevron, 1, dir, glyph, baseControl->getZIndex()+1);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

// Force every ControlRegister<> specialization to instantiate so its static
// self-registration initializer actually runs at startup. Without this, the
// `forceInit`/m_forceTypeName trick never gets odr-used under modern toolchains
// (e.g. gcc 11), ControlFactory's table stays empty, every control fails to
// find a skin renderer, and nothing is drawn.
template class ControlRegister<Base>;
template class ControlRegister<ButtonTemplate<DefaultButton>>;
template class ControlRegister<Canvas>;
template class ControlRegister<CategoryHeaderButton>;
template class ControlRegister<CategoryButton>;
template class ControlRegister<CategoryList>;
template class ControlRegister<CollapsibleCategory>;
template class ControlRegister<CheckBox>;
template class ControlRegister<ComboBox>;
template class ControlRegister<SearchComboBox>;
template class ControlRegister<SearchComboBoxRow>;
template class ControlRegister<SearchComboBoxField>;
template class ControlRegister<GroupBox>;
template class ControlRegister<Input>;
template class ControlRegister<ListBox>;
template class ControlRegister<VirtualList>;
template class ControlRegister<ThumbnailGrid>;
template class ControlRegister<ThumbnailPlaceholder>;
template class ControlRegister<ListBoxRow>;
template class ControlRegister<Menu>;
template class ControlRegister<MenuStrip>;
template class ControlRegister<MenuItem>;
template class ControlRegister<BreadcrumbItem>;
template class ControlRegister<BreadcrumbSeparator>;
template class ControlRegister<BreadcrumbEllipsis>;
template class ControlRegister<DropDownButton>;
template class ControlRegister<ToolBar>;
template class ControlRegister<ToolButton>;
template class ControlRegister<ToolBarOverflowButton>;
template class ControlRegister<SplitButton>;
template class ControlRegister<SplitButtonMain>;
template class ControlRegister<SplitButtonArrow>;
template class ControlRegister<RightArrow>;
template class ControlRegister<Panel>;
template class ControlRegister<OverlayPanel>;
template class ControlRegister<DrawerContent>;
template class ControlRegister<DrawerStrip>;
template class ControlRegister<PageControl>;
template class ControlRegister<TabControlInner>;
template class ControlRegister<CollapsibleList>;
template class ControlRegister<CategoryInner>;
template class ControlRegister<Label>;
template class ControlRegister<Resizer>;
template class ControlRegister<Table>;
template class ControlRegister<TabStrip>;
template class ControlRegister<DataTableVirtualBody>;
template class ControlRegister<SearchComboBoxOptions>;
template class ControlRegister<ScrollBarBar>;
template class ControlRegister<ProgressBar>;
template class ControlRegister<CodeEditor>;
template class ControlRegister<CodeLine>;
template class ControlRegister<CodeGutter>;
template class ControlRegister<LogView>;
template class ControlRegister<LogViewChevron>;
template class ControlRegister<LogViewRow>;
template class ControlRegister<Terminal>;
template class ControlRegister<TerminalRow>;
template class ControlRegister<Selectable>;
template class ControlRegister<NavigationRail>;
template class ControlRegister<NavigationItem>;
template class ControlRegister<SegmentedButton>;
template class ControlRegister<StepperStep>;
template class ControlRegister<StepperConnector>;
template class ControlRegister<Separator>;
template class ControlRegister<Bullet>;
template class ControlRegister<InspectorHighlight>;
template class ControlRegister<StatsOverlay>;
template class ControlRegister<ModalScrim>;
template class ControlRegister<DropIndicator>;
template class ControlRegister<DragSourceVeil>;
template class ControlRegister<Dialog>;
template class ControlRegister<DialogTitleBar>;
template class ControlRegister<DialogFooter>;
template class ControlRegister<Toast>;
template class ControlRegister<RadioButton>;
template class ControlRegister<ScrollBarButton>;
template class ControlRegister<BaseScrollBar>;
template class ControlRegister<Shadow>;
template class ControlRegister<Slider>;
template class ControlRegister<SliderBar>;
template class ControlRegister<RangeSlider>;
template class ControlRegister<RangeSliderThumb>;
template class ControlRegister<PlotHistogram>;
template class ControlRegister<PlotLines>;
template class ControlRegister<Knob>;
template class ControlRegister<Chart>;
template class ControlRegister<ChartLegendRow>;
template class ControlRegister<Timeline>;
template class ControlRegister<Sequencer>;
template class ControlRegister<RichText>;
template class ControlRegister<MarkdownRule>;
template class ControlRegister<MarkdownQuote>;
template class ControlRegister<MarkdownCodeBlock>;
template class ControlRegister<MarkdownTable>;
template class ControlRegister<MarkdownImage>;
template class ControlRegister<ColorLerpBox>;
template class ControlRegister<ColorSlider>;
template class ControlRegister<ColorDisplay>;
template class ControlRegister<ColorButton>;
template class ControlRegister<ColorHdrMark>;
template class ControlRegister<DragNumber>;
template class ControlRegister<VectorFieldTag>;
template class ControlRegister<VectorFieldLinkToggle>;
template class ControlRegister<Badge>;
template class ControlRegister<Chip>;
template class ControlRegister<Switch>;
template class ControlRegister<CollapsiblePanelHeader>;
template class ControlRegister<Spinner>;
template class ControlRegister<Calendar>;
template class ControlRegister<CalendarTitle>;
template class ControlRegister<CalendarCell>;
template class ControlRegister<StatusBar>;
// NOTE: TabItem<_Type> is itself a class template (TabItem<TabTop>, <TabBottom>,
// <TabLeft>, <TabRight>); register those specializations here if/when their
// per-position tab skinning is needed. Until then tabs fall back to Base.
template class ControlRegister<TabButton>;
template class ControlRegister<TabControl>;
template class ControlRegister<DockTitleBar>;
template class ControlRegister<DockDragOverlay>;
template class ControlRegister<Text>;
template class ControlRegister<TextBox>;
template class ControlRegister<ToolTip>;
template class ControlRegister<Popup>;
template class ControlRegister<Tree>;
template class ControlRegister<SpinBox>;
template class ControlRegister<SplitterBar>;
template class ControlRegister<SplitContainerBar>;
template class ControlRegister<Window>;
template class ControlRegister<WindowCloseButton>;
template class ControlRegister<WindowMaximizeButton>;
template class ControlRegister<WindowMinimizeButton>;
template class ControlRegister<IconButton>;
template class ControlRegister<OpenToggleButton>;
template class ControlRegister<TreeNode>;
template class ControlRegister<PropertyRow>;
template class ControlRegister<PropertyGrid>;
template class ControlRegister<DataTable>;
template class ControlRegister<DataTableHeader>;
template class ControlRegister<DataTableHeaderCell>;
template class ControlRegister<DataTableColumnGrip>;
template class ControlRegister<DataTableRow>;
template class ControlRegister<TreeTableExpander>;
template class ControlRegister<DateEditButton>;
template class ControlRegister<FilePathBrowseButton>;

// The anchor (texturedSkin.h): pulls this object out of libgweni.a, and with it
// every ControlRegister initializer above.
void registerTexturedRenderers() {}

}//namespace textured
}//namespace skin
}//namespace gweni
