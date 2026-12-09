/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_skin_h_
#define _gweni_skin_h_

#include <gweni/platforms/baseRender.h>
#include <gweni/uiTypes.h>

#include <array>

namespace gweni
{
namespace controls
{
class Base;
}//namespace controls

namespace skin
{
//! The token kinds a CodeEditor colours (text::TokenKind::Count): one colour
//! each in Colors.CodeEditor.Tokens.
static constexpr size_t CodeTokenKinds=17;

namespace symbol
{
enum
{
    None,
    ArrowRight,
    Check,
    Dot
};
}//namespace symbol


class Details
{
    std::vector<size_t > primitiveIds;
};

enum State
{
    Generate,
    Update,
    Remove
};

class GWENI_EXPORT Control
{
public:
    Control()
    {}

    virtual ~Control()
    {}

    virtual std::string getTypeName()=0;
    virtual size_t requiredPrimitives()=0;

    // The number of consecutive z values this control's primitives use,
    // starting at the control's getZIndex(). Its first child is numbered
    // after them, so an overlay drawn at getZIndex()+1 needs 2 here: the z
    // values past them are not this control's even where they are free
    // today, since the canvas hands its gaps out to controls inserted there
    // (Canvas::ZGap). Read
    // when the canvas renumbers the z indices, which it does only after the
    // tree order or a control's skin Control changed: a Control whose count
    // changes on its own must call Canvas::invalidateZOrder(), whose
    // renumber enters every control, since the canvas cannot tell whose
    // count changed.
    virtual size_t depthLayers()
    {
        return 1;
    }
    // depthLayers() for \p control, the control this Control draws, which is
    // what the canvas asks: a Control whose count follows its control's state
    // (a Chart's layer per series) reads it here, and the control calls
    // zOrderChanged() when the count changes. depthLayers() by default.
    virtual size_t depthLayersOf(const controls::Base * /*control*/)
    {
        return depthLayers();
    }

    // The number of z values this control's primitives use after its whole
    // subtree (controls::Base::getOverlayZIndex() is the first), for what it
    // draws in front of its own children, a TextBox's caret over its text.
    // Read when the canvas renumbers, as depthLayers() is; the range keeps
    // its z while the subtree before it still ends below it.
    virtual size_t overlayLayers()
    {
        return 0;
    }

    virtual void generate(renderer::Base *baseRenderer, controls::Base *control)
    {
        generatePrimitives(baseRenderer, requiredPrimitives());
    }

    virtual void remove(renderer::Base *baseRenderer, controls::Base *control)
    {
        releasePrimitives(baseRenderer);
    }

    virtual void update(renderer::Base *render, controls::Base *control) 
    {}

    const std::vector<size_t> &getPrimitives() const
    {
        return m_primitives;
    }

    //! Appends the renderer ids this Control holds, for a tool that tells its
    //! own slots from the app's (gweni::tools::Inspector): primitive ids to
    //! \p primitiveIds and text ids to \p textIds. By default every id in
    //! getPrimitives() is a primitive id; a Control that takes text ids
    //! (generateTextPrimitive) says which are.
    virtual void appendIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const
    {
        (void)textIds;
        primitiveIds.insert(primitiveIds.end(), m_primitives.begin(), m_primitives.end());
    }

protected:
    void generatePrimitives(renderer::Base *baseRenderer, size_t count)
    {
        if(count == 0)
            return;

        releasePrimitives(baseRenderer);
        m_primitives.resize(count);

        for(size_t i=0; i<count; ++i)
        {
            baseRenderer->generatePrimitive(m_primitives[i]);
        }
    }
    void releasePrimitives(renderer::Base *baseRenderer)
    {
        for(size_t i=0; i<m_primitives.size(); ++i)
        {
            baseRenderer->releasePrimitive(m_primitives[i]);
        }
        m_primitives.clear();
    }

    std::vector<size_t> m_primitives;
};


class GWENI_EXPORT Base
{
public:

    Base(gweni::renderer::Base *renderer=nullptr)
    {
        m_defaultFont.facename="OpenSans";
        m_defaultFont.size=11.0f;
        m_defaultMonoFont.facename="DejaVuSansMono";
        m_defaultMonoFont.size=11.0f;
        m_render=renderer;
    }

    virtual ~Base()
    {
        freeDefaultFont();
    }

    //! loadFont and releaseFont are a counted pair on the skin's renderer, as
    //! IResourceLoader's loadFont/freeFont are: release only a font this
    //! loaded, once for each load (a load that failed left nothing to free).
    virtual gweni::Font::Status loadFont(gweni::Font *fnt)
    {
        if(fnt && m_render)
            return m_render->getLoader().loadFont(*fnt);
        return gweni::Font::Status::Unloaded;
    }

    virtual void releaseFont(gweni::Font *fnt)
    {
        if(fnt && m_render)
            m_render->getLoader().freeFont(*fnt);
    }

    virtual std::unique_ptr<Control> getControlRenderer(std::string typeName)=0;

    virtual void drawControl(controls::Base *controls)=0;

//    virtual void drawGenericPanel(controls::Base *control, State state)=0;
//
//    virtual void drawButton(controls::Base *control, State state, bool depressed, bool hovered,
//        bool disabled)=0;
//    virtual void drawTabButton(controls::Base *control, State state, bool active, DockPosition dir)=0;
//    virtual void drawTabControl(controls::Base *control, State state)=0;
//
//
//    virtual void drawMenuItem(controls::Base *control, State state, bool submenuOpen,
//        bool checked)=0;
//    virtual void drawMenuStrip(controls::Base *control, State state)=0;
//    virtual void drawMenu(controls::Base *control, State state, bool paddingDisabled)=0;
//    virtual void drawMenuRightArrow(controls::Base *control, State state)=0;
//
//    virtual void drawRadioButton(controls::Base *control, State state, bool selected,
//        bool depressed)=0;
//    virtual void drawCheckBox(controls::Base *control, State state, bool selected, bool depressed)=0;
//    virtual void drawGroupBox(controls::Base *control, State state, int textStart, int textHeight,
//        int textWidth)=0;
//    virtual void drawTextBox(controls::Base *control, State state)=0;
//
//    virtual void drawWindow(controls::Base *control, State state, int topHeight, bool inFocus)=0;
//
//
//    virtual void drawHighlight(controls::Base *control, State state)=0;
//    virtual void drawStatusBar(controls::Base *control, State state)=0;
//
//    virtual void drawShadow(controls::Base *control, State state)=0;
//    virtual void drawScrollBarBar(controls::Base *control, State state, bool depressed, bool isHovered,
//        bool isHorizontal)=0;
//    virtual void drawScrollBar(controls::Base *control, State state, bool isHorizontal,
//        bool depressed)=0;
//    virtual void drawScrollButton(controls::Base *control, State state, DockPosition direction, bool depressed,
//        bool hovered, bool disabled)=0;
//    virtual void drawProgressBar(controls::Base *control, State state, bool isHorizontal,
//        float progress)=0;
//
//    virtual void drawListBox(controls::Base *control, State state)=0;
//    virtual void drawListBoxLine(controls::Base *control, State state, bool selected, bool even)=0;
//
//    virtual void drawSlider(controls::Base *control, State state, bool isHorizontal, int numNotches,
//        int barSize)=0;
//    virtual void drawSlideButton(gweni::controls::Base *control, State state, bool depressed,
//        bool horizontal)=0;
//
//    virtual void drawComboBox(controls::Base *control, State state, bool bIsDown, bool bIsMenuOpen)=0;
//    virtual void drawComboDownArrow(gweni::controls::Base *control, State state, bool hovered,
//        bool down, bool open, bool disabled)=0;
//    virtual void drawKeyboardHighlight(controls::Base *control, State state, const gweni::Rect &rect,
//        int offset)=0;
//    virtual void drawTooltip(controls::Base *control, State state)=0;
//
//    virtual void drawNumericUpDownButton(controls::Base *control, State state, bool depressed,
//        bool bUp)=0;
//
//    virtual void drawTreeButton(controls::Base *control, State state, bool open)=0;
//    virtual void drawTreeControl(controls::Base *control, State state)=0;
//    virtual void drawTreeNode(controls::Base *control, State state, bool open, bool selected,
//        int labelHeight, int labelWidth, int halfWay,
//        int lastBranch, bool isRoot);
//
//    virtual void drawPropertyRow(controls::Base *control, State state, int iWidth, bool bBeingEdited,
//        bool hovered);
//    virtual void drawPropertyTreeNode(controls::Base *control, State state, int BorderLeft,
//        int BorderTop);
//    virtual void drawColorDisplay(controls::Base *control, State state, gweni::Color color)=0;
//    virtual void drawMenuDivider(controls::Base *control, State state)=0;
//
//    virtual void drawCategoryHolder(controls::Base *control, State state)=0;
//    virtual void drawCategoryInner(controls::Base *control, State state, bool collapsed)=0;


    //! A default font the skin holds moves with it: freed on the old renderer
    //! and loaded on the new one.
    virtual void setRender(gweni::renderer::Base *renderer)
    {
        if(renderer == m_render)
            return;

        freeDefaultFont();
        m_render=renderer;
        if(m_holdsDefaultFont)
            loadDefaultFont();
    }

    virtual gweni::renderer::Base *getRenderer()
    {
        return m_render;
    }

//    virtual void drawArrowDown(size_t *primitiveIds, gweni::Rect rect);
//    virtual void drawArrowUp(size_t *primitiveIds, gweni::Rect rect);
//    virtual void drawArrowLeft(size_t *primitiveIds, gweni::Rect rect);
//    virtual void drawArrowRight(size_t *primitiveIds, gweni::Rect rect);
//    virtual void drawCheck(size_t *primitiveIds, gweni::Rect rect);


    struct
    {
        struct Window_t
        {
            gweni::Color TitleActive;
            gweni::Color TitleInactive;

        } Window;


        struct Label_t
        {
            gweni::Color Default;
            gweni::Color Bright;
            gweni::Color Dark;
            gweni::Color Highlight;

        } Label;


        struct Tree_t
        {
            gweni::Color Lines;
            gweni::Color Normal;
            gweni::Color Hover;
            gweni::Color Selected;

        } Tree;


        struct Properties_t
        {
            gweni::Color Line_Normal;
            gweni::Color Line_Selected;
            gweni::Color Line_Hover;
            gweni::Color Column_Normal;
            gweni::Color Column_Selected;
            gweni::Color Column_Hover;
            gweni::Color Label_Normal;
            gweni::Color Label_Selected;
            gweni::Color Label_Hover;
            gweni::Color Border;
            gweni::Color Title;

        } Properties;


        struct Button_t
        {
            gweni::Color Normal;
            gweni::Color Hover;
            gweni::Color Down;
            gweni::Color Disabled;

        } Button;

        struct Breadcrumb_t
        {
            gweni::Color Text;
            gweni::Color CurrentText;
            gweni::Color DisabledText;
            gweni::Color Separator;
        } Breadcrumb;

        struct Tab_t
        {
            struct Active_t
            {
                gweni::Color Normal;
                gweni::Color Hover;
                gweni::Color Down;
                gweni::Color Disabled;
            } Active;


            struct Inactive_t
            {
                gweni::Color Normal;
                gweni::Color Hover;
                gweni::Color Down;
                gweni::Color Disabled;
            } Inactive;


        } Tab;


        struct Category_t
        {
            gweni::Color Header;
            gweni::Color Header_Closed;

            struct Line_t
            {
                gweni::Color Text;
                gweni::Color Text_Hover;
                gweni::Color Text_Selected;
                gweni::Color Button;
                gweni::Color Button_Hover;
                gweni::Color Button_Selected;
            } Line;


            struct LineAlt_t
            {
                gweni::Color Text;
                gweni::Color Text_Hover;
                gweni::Color Text_Selected;
                gweni::Color Button;
                gweni::Color Button_Hover;
                gweni::Color Button_Selected;
            } LineAlt;


        } Category;


        gweni::Color TooltipText;
        //! A TextBox's hint, drawn while it is empty and unfocused.
        gweni::Color PlaceholderText{0x80, 0x80, 0x80};
        //! A TextBox's message line: its error (TextBox::setError) and its
        //! helper text (TextBox::setHelperText), shown while it has no error.
        gweni::Color ErrorText{0xd0, 0x40, 0x40};
        gweni::Color HelperText{0x80, 0x80, 0x80};
        //! A VectorField's axis letter (X, Y, Z, W), drawn on its axis's colour.
        gweni::Color AxisTagText{0, 0, 0};
        //! A Badge's count, drawn on its bubble.
        gweni::Color BadgeText{255, 255, 255};
        //! A free-text SearchComboBox's field showing a text its
        //! onCustomValue handler refused.
        gweni::Color SearchComboRefusedText{0xc0, 0x00, 0x00};
        //! A SearchComboBox list's category header row.
        gweni::Color SearchComboHeaderText{0x80, 0x80, 0x80};
        //! A CommandPalette row's category ("View:") and its shortcut text,
        //! both dimmer than its label.
        gweni::Color CommandPaletteCategoryText{0x80, 0x80, 0x80};
        gweni::Color CommandPaletteShortcutText{0x80, 0x80, 0x80};
        //! An inherited value's text (ValueEditor::setInherited), one per
        //! editor family, dimmer than its own: the TextBox family's (and
        //! ColorEdit's fields), DragNumber's (and VectorField's), Knob's and
        //! Slider's value text, ComboBox's and SearchComboBox's.
        gweni::Color TextBoxInheritedText{0x80, 0x80, 0x80};
        gweni::Color DragNumberInheritedText{0x80, 0x80, 0x80};
        gweni::Color KnobInheritedText{0x80, 0x80, 0x80};
        gweni::Color SliderInheritedText{0x80, 0x80, 0x80};
        gweni::Color ComboBoxInheritedText{0x80, 0x80, 0x80};

        //! A RichText's links, at rest and hovered.
        struct RichText_t
        {
            gweni::Color Link{0x40, 0x60, 0xff};
            gweni::Color LinkHover{0x60, 0x90, 0xff};
        } RichText;

        //! A CodeEditor's line numbers, the number of the caret's line, and
        //! the colour of each token kind it highlights, Tokens[k] the colour
        //! of text::TokenKind k (Plain, 0, its text in no token).
        struct CodeEditor_t
        {
            gweni::Color LineNumber{0x80, 0x80, 0x80};
            gweni::Color LineNumberCurrent{0xc0, 0xc0, 0xc0};
            std::array<gweni::Color, CodeTokenKinds> Tokens
            {{
                {0x00, 0x00, 0x00},     // Plain
                {0x00, 0x00, 0xc0},     // Keyword
                {0x00, 0x80, 0x00},     // String
                {0x80, 0x40, 0x00},     // Number
                {0x80, 0x80, 0x80},     // Comment
                {0x00, 0x40, 0x80},     // Key
                {0x40, 0x40, 0x40},     // Punctuation
                {0x00, 0x00, 0x80},     // Heading
                {0x60, 0x00, 0x60},     // Emphasis
                {0x80, 0x00, 0x00},     // Strong
                {0x00, 0x60, 0x60},     // Code
                {0x00, 0x00, 0xff},     // Link
                {0xa0, 0x00, 0x60},     // Template
                {0x00, 0x80, 0x00},     // Added
                {0xc0, 0x00, 0x00},     // Removed
                {0x00, 0x60, 0xa0},     // Hunk
                {0x80, 0x60, 0x00}      // Meta
            }};
        } CodeEditor;

        //! A Chart's tick labels and axis titles, and its markers' captions.
        struct Chart_t
        {
            gweni::Color AxisText{0xa0, 0xa0, 0xa0};
            gweni::Color MarkerText{0xc0, 0xc0, 0xc0};
        } Chart;

        //! A Timeline's tick labels and its lanes' captions.
        struct Timeline_t
        {
            gweni::Color AxisText{0xa0, 0xa0, 0xa0};
            gweni::Color CaptionText{0xc0, 0xc0, 0xc0};
        } Timeline;

        //! A Knob's value text under its dial and its caption above it.
        struct Knob_t
        {
            gweni::Color ValueText{0xc0, 0xc0, 0xc0};
            gweni::Color CaptionText{0xa0, 0xa0, 0xa0};
        } Knob;
        //! A CurveEditor's tick labels along its plot's left and bottom edges.
        struct CurveEditor_t
        {
            gweni::Color TickText{0xa0, 0xa0, 0xa0};
        } CurveEditor;
        //! A HexView's address column, its bytes, its zero bytes (dimmed),
        //! its ASCII column, the dots of its non-printable bytes, and its data
        //! preview's names and values.
        struct HexView_t
        {
            gweni::Color Address{0x80, 0x80, 0x80};
            gweni::Color Byte{0x00, 0x00, 0x00};
            gweni::Color ZeroByte{0xa0, 0xa0, 0xa0};
            gweni::Color Ascii{0x00, 0x00, 0x00};
            gweni::Color NonPrintable{0xa0, 0xa0, 0xa0};
            gweni::Color PreviewName{0x80, 0x80, 0x80};
            gweni::Color Preview{0x00, 0x00, 0x00};
        } HexView;
        //! A Terminal's colours (controls::TerminalPalette, unless the
        //! control was given its own): the default foreground and
        //! background, the cursor and the glyph under a block cursor, the
        //! selection, and the 16 ANSI colours (SGR 30-37 and 90-97, the
        //! palette's first 16; the 240 others are computed). xterm.js's
        //! defaults here, the tango 16 on black.
        struct Terminal_t
        {
            gweni::Color Foreground{0xff, 0xff, 0xff};
            gweni::Color Background{0x00, 0x00, 0x00};
            gweni::Color Cursor{0xff, 0xff, 0xff};
            gweni::Color CursorText{0x00, 0x00, 0x00};
            gweni::Color Selection{0x4d, 0x4d, 0x4d};
            gweni::Color Ansi[16]={
                {0x2e, 0x34, 0x36}, {0xcc, 0x00, 0x00}, {0x4e, 0x9a, 0x06}, {0xc4, 0xa0, 0x00},
                {0x34, 0x65, 0xa4}, {0x75, 0x50, 0x7b}, {0x06, 0x98, 0x9a}, {0xd3, 0xd7, 0xcf},
                {0x55, 0x57, 0x53}, {0xef, 0x29, 0x29}, {0x8a, 0xe2, 0x34}, {0xfc, 0xe9, 0x4f},
                {0x72, 0x9f, 0xcf}, {0xad, 0x7f, 0xa8}, {0x34, 0xe2, 0xe2}, {0xee, 0xee, 0xec}};
        } Terminal;

        //! A Selectable row's text, by its state.
        struct Selectable_t
        {
            gweni::Color Normal{0, 0, 0};
            gweni::Color Hover{0, 0, 0};
            gweni::Color Selected{0xff, 0xff, 0xff};
            gweni::Color Disabled{0x80, 0x80, 0x80};
        } Selectable;

        //! Navigation item labels: hover keeps the normal/selected colour.
        struct NavigationItem_t
        {
            gweni::Color Normal{0, 0, 0};
            gweni::Color Selected{0xff, 0xff, 0xff};
            gweni::Color Disabled{0x80, 0x80, 0x80};
        } NavigationItem;

        //! A SegmentedButtons segment's text by its state, and its check
        //! icon's colour (Disabled's while it is disabled).
        struct SegmentedButton_t
        {
            gweni::Color Normal{0, 0, 0};
            gweni::Color Hover{0, 0, 0};
            gweni::Color Selected{0xff, 0xff, 0xff};
            gweni::Color Disabled{0x80, 0x80, 0x80};
            gweni::Color Check{0xff, 0xff, 0xff};
        } SegmentedButton;
        //! A Stepper step's title by its look, its subtitle and "Optional"
        //! caption, and the indicator's number, "!" and check.
        struct Stepper_t
        {
            gweni::Color Title{0, 0, 0};
            gweni::Color TitleCurrent{0, 0, 0};
            gweni::Color TitleDisabled{0x80, 0x80, 0x80};
            gweni::Color Subtitle{0x80, 0x80, 0x80};
            gweni::Color Error{0xff, 0, 0};
            gweni::Color Number{0xff, 0xff, 0xff};
        } Stepper;
        //! A CollapsiblePanel's header: its title (TitleDisabled while
        //! disabled), its description line and its chevron.
        struct CollapsiblePanel_t
        {
            gweni::Color Title{0, 0, 0};
            gweni::Color TitleDisabled{0x80, 0x80, 0x80};
            gweni::Color Description{0x80, 0x80, 0x80};
            gweni::Color Chevron{0, 0, 0};
            gweni::Color ChevronDisabled{0x80, 0x80, 0x80};
        } CollapsiblePanel;

        //! A Calendar's text: a day of the shown month, one of the months
        //! either side, a disabled date, the selection, today, the weekday
        //! row and the title.
        struct Calendar_t
        {
            gweni::Color Day{0, 0, 0};
            gweni::Color OtherMonth{0x80, 0x80, 0x80};
            gweni::Color Disabled{0x80, 0x80, 0x80};
            gweni::Color Selected{0xff, 0xff, 0xff};
            gweni::Color Today{0, 0, 0};
            gweni::Color Weekday{0x60, 0x60, 0x60};
            gweni::Color Title{0, 0, 0};
        } Calendar;

        //! A Chip's text, by its tone and by its palette entry.
        struct Chip_t
        {
            gweni::Color Neutral{0, 0, 0};
            gweni::Color Accent{0, 0, 0};
            gweni::Color Success{0, 0, 0};
            gweni::Color Warning{0, 0, 0};
            gweni::Color Danger{0, 0, 0};
            gweni::Color Palette[8]{};
        } Chip;
        //! A toast's text, and its title by its kind (controls::ToastKind).
        struct Toast_t
        {
            gweni::Color Text{0xc0, 0xc0, 0xc0};
            gweni::Color Info{0x40, 0x80, 0xff};
            gweni::Color Positive{0x40, 0xc0, 0x40};
            gweni::Color Warning{0xe0, 0xa0, 0x20};
            gweni::Color Negative{0xe0, 0x40, 0x40};
        } Toast;

        //! A TreeTable expander's chevron: at rest, hovered or pressed, and
        //! disabled; and a lazy node's "Loading…" placeholder row's text.
        struct TreeTable_t
        {
            gweni::Color Expander{0x60, 0x60, 0x60};
            gweni::Color ExpanderHover{0, 0, 0};
            gweni::Color ExpanderDisabled{0x80, 0x80, 0x80};
            gweni::Color Placeholder{0x80, 0x80, 0x80};
        } TreeTable;

        //! A DateEdit's calendar button's chevron: at rest, hovered or
        //! pressed, and disabled.
        struct DateEdit_t
        {
            gweni::Color Button{0x60, 0x60, 0x60};
            gweni::Color ButtonHover{0, 0, 0};
            gweni::Color ButtonDisabled{0x80, 0x80, 0x80};
        } DateEdit;

    } Colors;

    //! Sizes a skin sets for its controls, in logical units. Read when a
    //! control lays out, so a control given another skin takes its values.
    struct
    {
        //! A scroll bar's thickness across it, and the side of each of its
        //! square arrow buttons.
        int ScrollBarThickness=15;
        //! A MarkdownDocument's: the space between two of its blocks (and a
        //! loose list's items), between a tight list's items, how far a list
        //! item's blocks are in (its marker in that room), and the font size
        //! of each heading level for an 11-unit body font (scaled with it).
        int MarkdownBlockSpacing=10;
        int MarkdownTightSpacing=2;
        int MarkdownListIndent=22;
        int MarkdownHeading1=24;
        int MarkdownHeading2=20;
        int MarkdownHeading3=17;
        int MarkdownHeading4=15;
        int MarkdownHeading5=13;
        int MarkdownHeading6=12;
        //! The height an app gives its controls and its panel headers (a
        //! property row, a panel's title strip), for a theme to set: gweni's
        //! own controls keep their sizes (a Button's 20, a WindowControl's
        //! title bar 24), which these default to.
        int ControlHeight=20;
        int HeaderHeight=24;
    } Metrics;


public:

    virtual const gweni::Font &getDefaultFont()
    {
        return m_defaultFont;
    }

    //! The monospace face, for code and logs: DejaVu Sans Mono 11 unless the
    //! skin's config ("monoFont") or setDefaultMonoFont names another, or the
    //! default font's face, at this size, where the file the config names is
    //! missing (the textured skin's init reports it). The skin does not load it: a control
    //! given it loads it as any font, so an app that draws no mono text never
    //! has its atlas.
    virtual const gweni::Font &getDefaultMonoFont()
    {
        return m_defaultMonoFont;
    }

    //! Call before building the controls that take getDefaultMonoFont().
    virtual void setDefaultMonoFont(const gweni::String &strFacename, float fSize=11.0f)
    {
        m_defaultMonoFont.facename=strFacename;
        m_defaultMonoFont.size=fSize;
    }

    //! Call before building controls. Text and Label keep a pointer to
    //! m_defaultFont, so a later call changes their font in place without an
    //! addStateChange, and text already laid out does not relayout.
    //! The skin holds the font it sets (loadFont) and gives back the one it
    //! held before, after the new one is loaded, so an equal font is not freed
    //! and loaded again.
    virtual void setDefaultFont(const gweni::String &strFacename, float fSize=11.0f)
    {
        const gweni::Font previous=m_loadedDefaultFont;
        gweni::renderer::Base *previousRender=m_defaultFontLoadedOn;

        m_defaultFont.facename=strFacename;
        m_defaultFont.size=fSize;
        m_defaultFontLoadedOn=nullptr;
        loadDefaultFont();

        if(previousRender)
            previousRender->getLoader().freeFont(previous);
    }

protected:

    //! Loads m_defaultFont on the skin's renderer, unless the skin holds it
    //! already. A skin's init() calls it: the constructor can run before the
    //! renderer can load anything.
    void loadDefaultFont()
    {
        m_holdsDefaultFont=true;

        if(m_defaultFontLoadedOn || !m_render)
            return;

        const gweni::Font::Status status=m_render->getLoader().loadFont(m_defaultFont);

        if((status != gweni::Font::Status::Loaded) && (status != gweni::Font::Status::LoadedFallback))
            return;

        m_loadedDefaultFont=m_defaultFont;
        m_defaultFontLoadedOn=m_render;
    }

    //! Gives back the default font the skin loaded, on the renderer it was
    //! loaded on; nothing if it holds none.
    void freeDefaultFont()
    {
        if(!m_defaultFontLoadedOn)
            return;

        gweni::renderer::Base *render=m_defaultFontLoadedOn;

        m_defaultFontLoadedOn=nullptr;
        render->getLoader().freeFont(m_loadedDefaultFont);
    }

    gweni::Font m_defaultFont;
    //! getDefaultMonoFont()'s
    gweni::Font m_defaultMonoFont;
    gweni::renderer::Base *m_render;

    //! The default font as it was loaded and the renderer that loaded it, or
    //! nullptr while the skin holds none: what ~Base and setDefaultFont free,
    //! whatever m_defaultFont has been set to since.
    gweni::Font m_loadedDefaultFont;
    gweni::renderer::Base *m_defaultFontLoadedOn=nullptr;
    //! The skin has asked to hold its default font (init or setDefaultFont), so
    //! a setRender loads it on the new renderer, even after a null one.
    bool m_holdsDefaultFont=false;

};


}
}
#endif//_gweni_skin_h_
