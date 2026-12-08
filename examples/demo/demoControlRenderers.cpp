/*
  * Gweni demo
  * See license in gweni.h
 */

// The demo's content-wrapper classes (gweni::ButtonDemo, gweni::ComboBoxDemo, ...)
// are thin controls::Base subclasses used purely to group each demo's widgets on
// a PageControl page. Because they carry a distinct getTypeName() but the skin has
// no renderer registered for that type, they would fall through to the textured
// skin's Base renderer, which draws nothing, and setSkin() would report each as a
// type with no skin renderer.
//
// They are intentionally transparent containers, so register a no-draw renderer
// for each wrapper type. The renderer's `name` must match the control's typeName.
// Each ControlRegister registers itself from a static initializer when this
// object is linked, which registerDemoControlRenderers() (the anchor the demo
// calls) makes sure of; the explicit `template class ControlRegister<...>` lines
// below are not needed on GCC or Clang (the renderers register without them) and
// are kept as a harmless belt and braces. An app's own renderers would rather use
// skin::textured::registerRenderer() (docs/customControls.md).

#include <gweni/skins/textured/texturedControls.h>
#include <gweni/skins/textured/texturedSkin.h>
#include <gweni/skins/textured/tokyoNight.h>

#include "demo/translucency.h"
#include "demo/opacity.h"

namespace gweni
{
namespace skin
{
namespace textured
{

#define GWENI_DEMO_TRANSPARENT(Class)                                          \
class Class:public textured::ControlRegister<Class>                            \
{                                                                              \
public:                                                                        \
    static void staticInit(TexturedSkin *) { m_staticInit=true; }              \
    size_t requiredPrimitives() override { return 0; }                         \
    void update(renderer::Base *, controls::Base *) override {}                \
    inline static const std::string_view name=#Class;                          \
};

GWENI_DEMO_TRANSPARENT(Demo)
GWENI_DEMO_TRANSPARENT(ButtonDemo)
GWENI_DEMO_TRANSPARENT(CheckBoxDemo)
GWENI_DEMO_TRANSPARENT(CollapsibleListDemo)
GWENI_DEMO_TRANSPARENT(ColorEditDemo)
GWENI_DEMO_TRANSPARENT(ColorPickerDemo)
GWENI_DEMO_TRANSPARENT(ComboBoxDemo)
GWENI_DEMO_TRANSPARENT(ContextMenuDemo)
GWENI_DEMO_TRANSPARENT(PopupDemo)
GWENI_DEMO_TRANSPARENT(DialogDemo)
GWENI_DEMO_TRANSPARENT(LargeDialogDemo)
GWENI_DEMO_TRANSPARENT(ToastDemo)
GWENI_DEMO_TRANSPARENT(CrossSplitterDemo)
GWENI_DEMO_TRANSPARENT(DataTableDemo)
GWENI_DEMO_TRANSPARENT(DataTableVirtualDemo)
GWENI_DEMO_TRANSPARENT(TreeTableDemo)
GWENI_DEMO_TRANSPARENT(GroupBoxDemo)
GWENI_DEMO_TRANSPARENT(ImagePanelDemo)
GWENI_DEMO_TRANSPARENT(LabelDemo)
GWENI_DEMO_TRANSPARENT(LabelMultilineDemo)
GWENI_DEMO_TRANSPARENT(LayoutDemo)
GWENI_DEMO_TRANSPARENT(ListBoxDemo)
GWENI_DEMO_TRANSPARENT(MenuStripDemo)
GWENI_DEMO_TRANSPARENT(NumericDemo)
GWENI_DEMO_TRANSPARENT(PageControlDemo)
GWENI_DEMO_TRANSPARENT(PlotHistogramDemo)
GWENI_DEMO_TRANSPARENT(PlotLinesDemo)
GWENI_DEMO_TRANSPARENT(ChartTimeBarsDemo)
GWENI_DEMO_TRANSPARENT(ChartLinesDemo)
GWENI_DEMO_TRANSPARENT(ChartAreasDemo)
GWENI_DEMO_TRANSPARENT(TimelineDemo)
GWENI_DEMO_TRANSPARENT(RichTextDemo)
GWENI_DEMO_TRANSPARENT(MarkdownDemo)
GWENI_DEMO_TRANSPARENT(InspectorDemo)
GWENI_DEMO_TRANSPARENT(ThemeEditorDemo)
GWENI_DEMO_TRANSPARENT(StatsOverlayDemo)
GWENI_DEMO_TRANSPARENT(ProgressBarDemo)
GWENI_DEMO_TRANSPARENT(PropertiesDemo)
GWENI_DEMO_TRANSPARENT(RadioButtonDemo)
GWENI_DEMO_TRANSPARENT(ScrollControlDemo)
GWENI_DEMO_TRANSPARENT(SelectableDemo)
GWENI_DEMO_TRANSPARENT(NavigationRailDemo)
GWENI_DEMO_TRANSPARENT(SliderTextDemo)
GWENI_DEMO_TRANSPARENT(RangeSliderDemo)
GWENI_DEMO_TRANSPARENT(DragNumberDemo)
GWENI_DEMO_TRANSPARENT(KnobDemo)
GWENI_DEMO_TRANSPARENT(SequencerDemo)
GWENI_DEMO_TRANSPARENT(HexViewDemo)
GWENI_DEMO_TRANSPARENT(VectorFieldDemo)
GWENI_DEMO_TRANSPARENT(GradientEditorDemo)
GWENI_DEMO_TRANSPARENT(CurveEditorDemo)
GWENI_DEMO_TRANSPARENT(ChipBadgeDemo)
GWENI_DEMO_TRANSPARENT(SwitchDemo)
GWENI_DEMO_TRANSPARENT(MultiStateButtonDemo)
GWENI_DEMO_TRANSPARENT(FilePathDemo)
GWENI_DEMO_TRANSPARENT(KeyBindingDemo)
GWENI_DEMO_TRANSPARENT(CollapsiblePanelDemo)
GWENI_DEMO_TRANSPARENT(PropertyGridDemo)
GWENI_DEMO_TRANSPARENT(SplitContainerDemo)
GWENI_DEMO_TRANSPARENT(DockSpaceDemo)
GWENI_DEMO_TRANSPARENT(OverlayPanelDemo)
GWENI_DEMO_TRANSPARENT(DrawerDemo)
GWENI_DEMO_TRANSPARENT(SpinnerDemo)
GWENI_DEMO_TRANSPARENT(FieldValidationDemo)
GWENI_DEMO_TRANSPARENT(SegmentedButtonsDemo)
GWENI_DEMO_TRANSPARENT(SplitButtonDemo)
GWENI_DEMO_TRANSPARENT(BreadcrumbDemo)
GWENI_DEMO_TRANSPARENT(ToolBarDemo)
GWENI_DEMO_TRANSPARENT(StepperDemo)
GWENI_DEMO_TRANSPARENT(SearchComboDemo)
GWENI_DEMO_TRANSPARENT(CommandPaletteDemo)
GWENI_DEMO_TRANSPARENT(CalendarDemo)
GWENI_DEMO_TRANSPARENT(DateTimeDemo)
GWENI_DEMO_TRANSPARENT(ZoomPanelDemo)
GWENI_DEMO_TRANSPARENT(TranslucencyDemo)
GWENI_DEMO_TRANSPARENT(OpacityDemo)
GWENI_DEMO_TRANSPARENT(FlowDemo)
GWENI_DEMO_TRANSPARENT(LazyPagesDemo)
GWENI_DEMO_TRANSPARENT(RawInputDemo)
GWENI_DEMO_TRANSPARENT(EditLifecycleDemo)
GWENI_DEMO_TRANSPARENT(EditorStatesDemo)
GWENI_DEMO_TRANSPARENT(TerminalDemo)
GWENI_DEMO_TRANSPARENT(ImageGridDemo)
GWENI_DEMO_TRANSPARENT(NodeGraphDemo)
GWENI_DEMO_TRANSPARENT(SeparatorDemo)
GWENI_DEMO_TRANSPARENT(ShowcaseContainersDemo)
GWENI_DEMO_TRANSPARENT(ShowcaseButtonsDemo)
GWENI_DEMO_TRANSPARENT(ShowcaseInputDemo)
GWENI_DEMO_TRANSPARENT(ShowcaseDisplayDemo)
GWENI_DEMO_TRANSPARENT(ShowcaseWindowsDemo)
GWENI_DEMO_TRANSPARENT(ShowcaseGraphsDemo)
GWENI_DEMO_TRANSPARENT(SliderDemo)
GWENI_DEMO_TRANSPARENT(StatusBarDemo)
GWENI_DEMO_TRANSPARENT(TabCloseDemo)
GWENI_DEMO_TRANSPARENT(TabControlDemo)
GWENI_DEMO_TRANSPARENT(TabOverflowDemo)
GWENI_DEMO_TRANSPARENT(TextBoxDemo)
GWENI_DEMO_TRANSPARENT(TextDemo)
GWENI_DEMO_TRANSPARENT(TextSizesDemo)
GWENI_DEMO_TRANSPARENT(TreeControlDemo)
GWENI_DEMO_TRANSPARENT(UnicodeTextDemo)
GWENI_DEMO_TRANSPARENT(VirtualListDemo)
GWENI_DEMO_TRANSPARENT(ThumbnailGridDemo)
GWENI_DEMO_TRANSPARENT(VirtualListSelectDemo)
GWENI_DEMO_TRANSPARENT(CodeEditorDemo)
GWENI_DEMO_TRANSPARENT(CodeEditorFormDemo)
GWENI_DEMO_TRANSPARENT(CodeViewDemo)
GWENI_DEMO_TRANSPARENT(VirtualListVariableDemo)
GWENI_DEMO_TRANSPARENT(LogViewDemo)
GWENI_DEMO_TRANSPARENT(WindowDemo)
GWENI_DEMO_TRANSPARENT(WindowButtonsDemo)

#undef GWENI_DEMO_TRANSPARENT

// TextDemo's dark-on-light block: one flat light rectangle behind its labels.
class TextDemoLightPanel:public textured::ControlRegister<TextDemoLightPanel>
{
public:
    static void staticInit(TexturedSkin *) { m_staticInit=true; }
    size_t requiredPrimitives() override { return 1; }
    void update(renderer::Base *renderer, controls::Base *baseControl) override
    {
        if(m_primitives.empty())
            return;

        const bool visible=baseControl->visible();

        // Tokyo Night Day's background
        if(visible)
        {
            renderer->setDrawColor(Color(0xe1, 0xe2, 0xe7));
            renderer->drawFilledRect(m_primitives[0], baseControl->getRenderBounds(), baseControl->getZIndex());
        }

        // as tokyonight::paintSurface does: a hidden page's panel draws nothing
        const unsigned int stateChange=baseControl->getStateChange();
        if((stateChange&controls::StateChange_Visibility) || (stateChange&controls::StateChange_Created))
            renderer->showPrimitive(visible?1:0, m_primitives[0]);
    }
    inline static const std::string_view name="TextDemoLightPanel";
};

// TranslucencyDemo's panel: one translucent rounded slot, the demo's colour;
// and its block: one opaque slot.
class TranslucencyPanel:public textured::ControlRegister<TranslucencyPanel>
{
public:
    static void staticInit(TexturedSkin *) { m_staticInit=true; }
    size_t requiredPrimitives() override { return 1; }
    void update(renderer::Base *renderer, controls::Base *baseControl) override
    {
        if(m_primitives.empty())
            return;

        const Color color=gweni::TranslucencyDemo::panelColor();
        const tokyonight::Surface surface{color, color, color, 8.0f, 0.0f};

        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface);
    }
    inline static const std::string_view name="TranslucencyPanel";
};

class TranslucencyBlock:public textured::ControlRegister<TranslucencyBlock>
{
public:
    static void staticInit(TexturedSkin *) { m_staticInit=true; }
    size_t requiredPrimitives() override { return 1; }
    void update(renderer::Base *renderer, controls::Base *baseControl) override
    {
        if(m_primitives.empty())
            return;

        const Color color(0x9e, 0xce, 0x6a);
        const tokyonight::Surface surface{color, color, color, 0.0f, 0.0f};

        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, surface);
    }
    inline static const std::string_view name="TranslucencyBlock";
};

// FlowDemo's card: the GroupBox surface behind its title and body.
class FlowDemoCard:public textured::ControlRegister<FlowDemoCard>
{
public:
    static void staticInit(TexturedSkin *) { m_staticInit=true; }
    size_t requiredPrimitives() override { return 1; }
    void update(renderer::Base *renderer, controls::Base *baseControl) override
    {
        if(m_primitives.empty())
            return;

        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::GroupBox);
    }
    inline static const std::string_view name="FlowDemoCard";
};

// BoardDemo's task card: the same surface, with its own wrapped labels.
class BoardDemoCard:public textured::ControlRegister<BoardDemoCard>
{
public:
    static void staticInit(TexturedSkin *) { m_staticInit=true; }
    size_t requiredPrimitives() override { return 1; }
    void update(renderer::Base *renderer, controls::Base *baseControl) override
    {
        if(m_primitives.empty())
            return;

        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::GroupBox);
    }
    inline static const std::string_view name="BoardDemoCard";
};

// ReorderDemo's card: the same surface behind its title.
class ReorderDemoCard:public textured::ControlRegister<ReorderDemoCard>
{
public:
    static void staticInit(TexturedSkin *) { m_staticInit=true; }
    size_t requiredPrimitives() override { return 1; }
    void update(renderer::Base *renderer, controls::Base *baseControl) override
    {
        if(m_primitives.empty())
            return;

        tokyonight::paintSurface(renderer, m_primitives.data(), baseControl, tokyonight::GroupBox);
    }
    inline static const std::string_view name="ReorderDemoCard";
};

// Force the registrar static initializers to run so each renderer is registered.
template class ControlRegister<Demo>;
template class ControlRegister<ButtonDemo>;
template class ControlRegister<CheckBoxDemo>;
template class ControlRegister<CollapsibleListDemo>;
template class ControlRegister<ColorEditDemo>;
template class ControlRegister<ColorPickerDemo>;
template class ControlRegister<ComboBoxDemo>;
template class ControlRegister<ContextMenuDemo>;
template class ControlRegister<PopupDemo>;
template class ControlRegister<DialogDemo>;
template class ControlRegister<LargeDialogDemo>;
template class ControlRegister<ToastDemo>;
template class ControlRegister<CrossSplitterDemo>;
template class ControlRegister<DataTableDemo>;
template class ControlRegister<DataTableVirtualDemo>;
template class ControlRegister<TreeTableDemo>;
template class ControlRegister<GroupBoxDemo>;
template class ControlRegister<ImagePanelDemo>;
template class ControlRegister<LabelDemo>;
template class ControlRegister<LabelMultilineDemo>;
template class ControlRegister<LayoutDemo>;
template class ControlRegister<ListBoxDemo>;
template class ControlRegister<MenuStripDemo>;
template class ControlRegister<NumericDemo>;
template class ControlRegister<PageControlDemo>;
template class ControlRegister<PlotHistogramDemo>;
template class ControlRegister<PlotLinesDemo>;
template class ControlRegister<ChartTimeBarsDemo>;
template class ControlRegister<ChartLinesDemo>;
template class ControlRegister<ChartAreasDemo>;
template class ControlRegister<TimelineDemo>;
template class ControlRegister<RichTextDemo>;
template class ControlRegister<MarkdownDemo>;
template class ControlRegister<InspectorDemo>;
template class ControlRegister<ThemeEditorDemo>;
template class ControlRegister<StatsOverlayDemo>;
template class ControlRegister<ProgressBarDemo>;
template class ControlRegister<PropertiesDemo>;
template class ControlRegister<RadioButtonDemo>;
template class ControlRegister<ScrollControlDemo>;
template class ControlRegister<SelectableDemo>;
template class ControlRegister<SliderTextDemo>;
template class ControlRegister<RangeSliderDemo>;
template class ControlRegister<DragNumberDemo>;
template class ControlRegister<KnobDemo>;
template class ControlRegister<SequencerDemo>;
template class ControlRegister<HexViewDemo>;
template class ControlRegister<VectorFieldDemo>;
template class ControlRegister<GradientEditorDemo>;
template class ControlRegister<CurveEditorDemo>;
template class ControlRegister<ChipBadgeDemo>;
template class ControlRegister<SwitchDemo>;
template class ControlRegister<MultiStateButtonDemo>;
template class ControlRegister<FilePathDemo>;
template class ControlRegister<KeyBindingDemo>;
template class ControlRegister<CollapsiblePanelDemo>;
template class ControlRegister<PropertyGridDemo>;
template class ControlRegister<SplitContainerDemo>;
template class ControlRegister<DockSpaceDemo>;
template class ControlRegister<OverlayPanelDemo>;
template class ControlRegister<DrawerDemo>;
template class ControlRegister<SpinnerDemo>;
template class ControlRegister<NavigationRailDemo>;
template class ControlRegister<FieldValidationDemo>;
template class ControlRegister<SegmentedButtonsDemo>;
template class ControlRegister<SplitButtonDemo>;
template class ControlRegister<BreadcrumbDemo>;
template class ControlRegister<ToolBarDemo>;
template class ControlRegister<StepperDemo>;
template class ControlRegister<SearchComboDemo>;
template class ControlRegister<CommandPaletteDemo>;
template class ControlRegister<CalendarDemo>;
template class ControlRegister<DateTimeDemo>;
template class ControlRegister<ZoomPanelDemo>;
template class ControlRegister<TranslucencyDemo>;
template class ControlRegister<OpacityDemo>;
template class ControlRegister<TranslucencyPanel>;
template class ControlRegister<TranslucencyBlock>;
template class ControlRegister<FlowDemo>;
template class ControlRegister<LazyPagesDemo>;
template class ControlRegister<RawInputDemo>;
template class ControlRegister<EditLifecycleDemo>;
template class ControlRegister<EditorStatesDemo>;
template class ControlRegister<TerminalDemo>;
template class ControlRegister<ImageGridDemo>;
template class ControlRegister<FlowDemoCard>;
template class ControlRegister<BoardDemoCard>;
template class ControlRegister<ReorderDemoCard>;
template class ControlRegister<NodeGraphDemo>;
template class ControlRegister<SeparatorDemo>;
template class ControlRegister<ShowcaseContainersDemo>;
template class ControlRegister<ShowcaseButtonsDemo>;
template class ControlRegister<ShowcaseInputDemo>;
template class ControlRegister<ShowcaseDisplayDemo>;
template class ControlRegister<ShowcaseWindowsDemo>;
template class ControlRegister<ShowcaseGraphsDemo>;
template class ControlRegister<SliderDemo>;
template class ControlRegister<StatusBarDemo>;
template class ControlRegister<TabCloseDemo>;
template class ControlRegister<TabControlDemo>;
template class ControlRegister<TabOverflowDemo>;
template class ControlRegister<TextBoxDemo>;
template class ControlRegister<TextDemo>;
template class ControlRegister<TextDemoLightPanel>;
template class ControlRegister<TextSizesDemo>;
template class ControlRegister<TreeControlDemo>;
template class ControlRegister<UnicodeTextDemo>;
template class ControlRegister<VirtualListDemo>;
template class ControlRegister<ThumbnailGridDemo>;
template class ControlRegister<VirtualListSelectDemo>;
template class ControlRegister<CodeEditorDemo>;
template class ControlRegister<CodeEditorFormDemo>;
template class ControlRegister<CodeViewDemo>;
template class ControlRegister<VirtualListVariableDemo>;
template class ControlRegister<LogViewDemo>;
template class ControlRegister<WindowDemo>;
template class ControlRegister<WindowButtonsDemo>;

}//namespace textured
}//namespace skin

// Anchor symbol: gweni_demo is a static library, so this translation unit is only
// linked (and its self-registration initializers only run) if something references
// it. The Demo constructor calls this to pull the object file in.
void registerDemoControlRenderers() {}

}//namespace gweni
