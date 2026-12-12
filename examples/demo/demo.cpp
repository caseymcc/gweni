/*
	GWEN
	Copyright (c) 2010 Facepunch Studios
	See license in Gwen.h
*/

#include "demo/demo.h"

#include <algorithm>
#include <limits>

#include "gweni/controls/labelClickable.h"
#include "gweni/controls/tabControl.h"
#include "gweni/controls/verticalScrollBar.h"
#include "gweni/controls/windowControl.h"
#include "gweni/controls/layout/position.h"
#include "gweni/platforms/platform.h"
#include "gweni/tools/depthView.h"
#include "gweni/tools/inspector.h"
#include "gweni/tools/statsOverlay.h"

#include "demo/button.h"
#include "demo/board.h"
#include "demo/checkBox.h"
#include "demo/collapsibleList.h"
#include "demo/collapsiblePanel.h"
#include "demo/propertyGrid.h"
#include "demo/drawer.h"
#include "demo/overlayPanel.h"
#include "demo/colorEdit.h"
#include "demo/colorPicker.h"
#include "demo/comboBox.h"
#include "demo/contextMenu.h"
#include "demo/plotHistogram.h"
#include "demo/plotLines.h"
#include "demo/hexView.h"
#include "demo/chartTimeBars.h"
#include "demo/timeline.h"
#include "demo/chartLines.h"
#include "demo/chartAreas.h"
#include "demo/dragNumber.h"
#include "demo/knob.h"
#include "demo/sequencer.h"
#include "demo/vectorField.h"
#include "demo/curveEditor.h"
#include "demo/gradientEditor.h"
#include "demo/popup.h"
#include "demo/chipBadge.h"
#include "demo/spinner.h"
#include "demo/switch.h"
#include "demo/splitContainer.h"
#include "demo/fieldValidation.h"
#include "demo/segmentedButtons.h"
#include "demo/breadcrumb.h"
#include "demo/splitButton.h"
#include "demo/toolBar.h"
#include "demo/stepper.h"
#include "demo/searchCombo.h"
#include "demo/commandPalette.h"
#include "demo/calendar.h"
#include "demo/dateTime.h"
#include "demo/dialog.h"
#include "demo/toast.h"
#include "demo/crossSplitter.h"
#include "demo/dataTable.h"
#include "demo/codeEditor.h"
#include "demo/dataTableVirtual.h"
#include "demo/treeTable.h"
#include "demo/groupBox.h"
#include "demo/imagePanel.h"
#include "demo/label.h"
#include "demo/labelMultiline.h"
#include "demo/listBox.h"
#include "demo/menuStrip.h"
#include "demo/navigationRail.h"
#include "demo/nodeGraph.h"
#include "demo/numeric.h"
#include "demo/pageControl.h"
#include "demo/progressBar.h"
#include "demo/properties.h"
#include "demo/radioButton.h"
#include "demo/scrollControl.h"
#include "demo/selectable.h"
#include "demo/separator.h"
#include "demo/showcaseButtons.h"
#include "demo/showcaseContainers.h"
#include "demo/showcaseInput.h"
#include "demo/showcaseDisplay.h"
#include "demo/showcaseWindows.h"
#include "demo/showcaseGraphs.h"
#include "demo/slider.h"
#include "demo/rangeSlider.h"
#include "demo/sliderText.h"
#include "demo/propertySlider.h"
#include "demo/transformEditor.h"
#include "demo/statusBar.h"
#include "demo/tabClose.h"
#include "demo/tabControl.h"
#include "demo/tabOverflow.h"
#include "demo/treeControl.h"
#include "demo/textBox.h"
#include "demo/textDemo.h"
#include "demo/textSizes.h"
#include "demo/unicodeText.h"
#include "demo/thumbnailGrid.h"
#include "demo/virtualList.h"
#include "demo/virtualListVariable.h"
#include "demo/zoomPanel.h"
#include "demo/logView.h"
#include "demo/terminal.h"
#include "demo/window.h"
#include "demo/windowButtons.h"

namespace gweni
{

#define ADD_DEMO(name)\
{\
    controls::Button* button = cat->add(#name);\
	button->setName(#name);\
    ##name *demo=new ##name (this);\
    demo->hide();\
    Packet packet(demo);\
	button->onPressCaller.add(this, &ThisClass::onCategorySelect, packet);\
}

const char *const Demo::LinkUrl="https://github.com/caseymcc/gweni";
bool Demo::s_eagerPages=false;

Demo::Demo(const String &name):
    ParentClass(name)
{}

void registerDemoControlRenderers();

void Demo::init(const String &name)
{
    // Pull in the demo's transparent control-renderer registrations (see
    // demoControlRenderers.cpp) so the demo wrappers don't hit the red fallback.
    registerDemoControlRenderers();

    m_lastControl=NULL;

    setDock(DockPosition::Center);
    setSize(1024, 768);
    setPadding(Padding(1, 1, 1, 1));

    // The page area (a frameless panel, the whole of its pane), the demo list
    // on the left and the Output pane under the pages, 2 units apart, each
    // group's frame one unit in from its pane: the shell as the GWEN dock it
    // replaced laid it out.
    m_space=newChild<controls::DockSpace>("DemoDockSpace");
    m_space->setDock(DockPosition::Center);
    m_space->setPadding(Padding(1, 1, 1, 1));
    m_space->setBarSize(2);

    controls::DockPanel *pagesPanel=m_space->newPanel("pages", "Pages");
    pagesPanel->setFramed(false);
    pagesPanel->setShowTitleBar(false);
    pagesPanel->setFloatable(false);

    m_center=pagesPanel->newChild<controls::PageControl>("DemoCenter");
    m_center->setDock(DockPosition::Center);
    m_center->showControls(false);
    // hidden while the pages are added, so the first one shown is the only
    // one built (showCenter())
    if(!s_eagerPages)
        m_center->hide();

    controls::DockPanel *demosPanel=m_space->newPanel("demos", "Demos");
    controls::CollapsibleList *list=demosPanel->newChild<controls::CollapsibleList>("DemoList");

    list->setDock(DockPosition::Center);
    m_list=list;

    controls::DockPanel *outputPanel=m_space->newPanel("output", "Output");

    m_textOutput=outputPanel->newChild<controls::LogView>();
    m_textOutput->setDock(DockPosition::Center);
    m_textOutput->setMaxRows(OutputLines);

    m_space->dock(pagesPanel, nullptr, controls::DockArea::Center);
    m_space->dock(outputPanel, pagesPanel, controls::DockArea::Bottom);
    m_space->setPanelSize(outputPanel, 198);
    m_space->dock(demosPanel, nullptr, controls::DockArea::Left);
    // The list's rows are 113 wide beside its scroll bar (12 in Tokyo Night).
    m_space->setPanelSize(demosPanel, 153);

    m_statusBar=newChild<controls::StatusBar>();

    // The stats overlay's toggle, on while the overlay is open however it was
    // opened (F10, --stats-overlay, before this shell was built included), and
    // the overlay kept above the bar (arrange), so it never covers the button.
    m_statsCanvas=getCanvas();
    m_statsButton=m_statusBar->newChild<controls::Button>("StatsButton");
    m_statsButton->setText("Stats");
    // room around the word, which the bar's height leaves none above or below
    m_statsButton->setTextPadding(Padding(8, 0, 8, 0));
    m_statsButton->setIsToggle(true);
    m_statsButton->setToolTipText("Stats overlay (F10)");
    m_statsButton->setToggleState(tools::StatsOverlay::find(m_statsCanvas) != nullptr);
    m_statsButton->onToggleOnCaller.add(this, &Demo::onStatsToggleOn);
    m_statsButton->onToggleOffCaller.add(this, &Demo::onStatsToggleOff);
    m_statusBar->addControl(m_statsButton, true);
    tools::StatsOverlay::onOpenChangedCaller.add(this, &Demo::onStatsOverlayChanged);

    // The depth view's toggle, docked Right after Stats so it sits left of
    // it, on while the view is open however it was opened (F9, --depth-view).
    m_depthButton=m_statusBar->newChild<controls::Button>("DepthButton");
    m_depthButton->setText("Depth");
    m_depthButton->setTextPadding(Padding(8, 0, 8, 0));
    m_depthButton->setIsToggle(true);
    m_depthButton->setToolTipText("Depth view (F9, Esc leaves; +/- or Alt+wheel: z spacing, R reset)");
    m_depthButton->setToggleState(tools::DepthView::find(m_statsCanvas) != nullptr);
    m_depthButton->onToggleOnCaller.add(this, &Demo::onDepthToggleOn);
    m_depthButton->onToggleOffCaller.add(this, &Demo::onDepthToggleOff);
    m_statusBar->addControl(m_depthButton, true);
    tools::DepthView::onOpenChangedCaller.add(this, &Demo::onDepthViewChanged);

    m_inspectorButton=m_statusBar->newChild<controls::Button>("InspectorButton");
    m_inspectorButton->setText("Inspector");
    m_inspectorButton->setTextPadding(Padding(8, 0, 8, 0));
    m_inspectorButton->setIsToggle(true);
    m_inspectorButton->setToolTipText("Inspector (F12); Pick control, Escape cancels picking");
    m_inspectorButton->setToggleState(tools::Inspector::find(m_statsCanvas) != nullptr);
    m_inspectorButton->onToggleOnCaller.add(this, &Demo::onInspectorToggleOn);
    m_inspectorButton->onToggleOffCaller.add(this, &Demo::onInspectorToggleOff);
    m_statusBar->addControl(m_inspectorButton, true);
    tools::Inspector::onOpenChangedCaller.add(this, &Demo::onInspectorChanged);

    // A link out of the app, at the bar's left end: platform::openUrl, so a
    // new tab on the web (the press is inside the browser's click event, which
    // a popup blocker lets through) and the system's browser elsewhere.
    m_link=m_statusBar->newChild<controls::LabelClickable>("DemoLink");
    m_link->setText("gweni on GitHub");
    m_link->setTextPadding(Padding(6, 0, 6, 0));
    m_link->setToolTipText(LinkUrl);
    m_link->onPressCaller.add(this, &Demo::onLinkPress);
    m_statusBar->addControl(m_link, false);

    // First, so the selected page shows at the top of the list (the list runs
    // past the dock's bottom edge).
    {
        controls::CollapsibleCategory *cat=list->add("Showcase");

        cat->setName("Showcase");
        addDemo<ShowcaseContainersDemo>(cat, "ShowcaseContainersDemo", "Containers & data");
        addDemo<ShowcaseButtonsDemo>(cat, "ShowcaseButtonsDemo", "Buttons & toggles");
        addDemo<ShowcaseInputDemo>(cat, "ShowcaseInputDemo", "Text input");
        addDemo<ShowcaseDisplayDemo>(cat, "ShowcaseDisplayDemo", "Display & feedback");
        addDemo<ShowcaseWindowsDemo>(cat, "ShowcaseWindowsDemo", "Windows & menus");
        addDemo<ShowcaseGraphsDemo>(cat, "ShowcaseGraphsDemo", "Canvas & graphs");
    }
    {
        controls::CollapsibleCategory *cat=list->add("Basic");

        cat->setName("Basic");
        addDemo<ButtonDemo>(cat, "ButtonDemo", "Button");
        addDemo<LabelDemo>(cat, "LabelDemo", "Label");
        addDemo<LabelMultilineDemo>(cat, "LabelMultilineDemo", "Multiline label");
    }
    {
        controls::CollapsibleCategory *cat=list->add("Non-Interactive");
        cat->setName("Non-Interactive");

        addDemo<ProgressBarDemo>(cat, "ProgressBarDemo", "Progress bar");
        addDemo<GroupBoxDemo>(cat, "GroupBoxDemo", "Group box");
        addDemo<ImagePanelDemo>(cat, "ImagePanelDemo", "Image panel");
        addDemo<StatusBarDemo>(cat, "StatusBarDemo", "Status bar");
        addDemo<SeparatorDemo>(cat, "SeparatorDemo", "Separator");
        addDemo<PlotHistogramDemo>(cat, "PlotHistogramDemo", "Plot histogram");
        addDemo<PlotLinesDemo>(cat, "PlotLinesDemo", "Plot lines");
        addDemo<ChartTimeBarsDemo>(cat, "ChartTimeBarsDemo", "Time bar chart");
        addDemo<ChartLinesDemo>(cat, "ChartLinesDemo", "Line chart");
        addDemo<ChartAreasDemo>(cat, "ChartAreasDemo", "Stacked area chart");
        addDemo<TimelineDemo>(cat, "TimelineDemo", "Timeline");
    }
    {
        controls::CollapsibleCategory *cat=list->add("Controls");
        cat->setName("Controls");

        addDemo<ComboBoxDemo>(cat, "ComboBoxDemo", "Combo box");
        addDemo<SearchComboDemo>(cat, "SearchComboDemo", "Search combo box");
        addDemo<CommandPaletteDemo>(cat, "CommandPaletteDemo", "Command palette");
        addDemo<TextBoxDemo>(cat, "TextBoxDemo", "Text box");
        addDemo<ListBoxDemo>(cat, "ListBoxDemo", "List box");
        addDemo<SelectableDemo>(cat, "SelectableDemo", "Selectable");
        addDemo<NavigationRailDemo>(cat, "NavigationRailDemo", "Navigation rail");
        addDemo<VirtualListDemo>(cat, "VirtualListDemo", "Virtual list");
        addDemo<VirtualListVariableDemo>(cat, "VirtualListVariableDemo", "Wrapped list");
        addDemo<ThumbnailGridDemo>(cat, "ThumbnailGridDemo", "Thumbnail grid");
        addDemo<DataTableDemo>(cat, "DataTableDemo", "Data table");
        addDemo<DataTableVirtualDemo>(cat, "DataTableVirtualDemo", "Data table, 100k");
        addDemo<TreeTableDemo>(cat, "TreeTableDemo", "Tree table, 100k");
        addDemo<CodeEditorDemo>(cat, "CodeEditorDemo", "Code editor");
        addDemo<LogViewDemo>(cat, "LogViewDemo", "Log view");
        addDemo<TerminalDemo>(cat, "TerminalDemo", "Terminal");
        addDemo<ContextMenuDemo>(cat, "ContextMenuDemo", "Context menu");
        addDemo<PopupDemo>(cat, "PopupDemo", "Popup");
        addDemo<ChipBadgeDemo>(cat, "ChipBadgeDemo", "Chips and badges");
        addDemo<DialogDemo>(cat, "DialogDemo", "Dialogs");
        addDemo<LargeDialogDemo>(cat, "LargeDialogDemo", "Large dialog");
        addDemo<ToastDemo>(cat, "ToastDemo", "Toasts");
        addDemo<UnicodeTextDemo>(cat, "UnicodeTextDemo", "Unicode text");
        addDemo<TextSizesDemo>(cat, "TextSizesDemo", "Text sizes");
        addDemo<TextDemo>(cat, "TextDemo", "Text");
        addDemo<CrossSplitterDemo>(cat, "CrossSplitterDemo", "Cross splitter");
        addDemo<RadioButtonDemo>(cat, "RadioButtonDemo", "Radio button");
        addDemo<SegmentedButtonsDemo>(cat, "SegmentedButtonsDemo", "Segment buttons");
        addDemo<SplitButtonDemo>(cat, "SplitButtonDemo", "Split buttons");
        addDemo<BreadcrumbDemo>(cat, "BreadcrumbDemo", "Breadcrumb");
        addDemo<ToolBarDemo>(cat, "ToolBarDemo", "Toolbar");
        addDemo<StepperDemo>(cat, "StepperDemo", "Stepper");
        addDemo<CalendarDemo>(cat, "CalendarDemo", "Calendar");
        addDemo<DateTimeDemo>(cat, "DateTimeDemo", "Date and time");
        addDemo<CheckBoxDemo>(cat, "CheckBoxDemo", "Check box");
        addDemo<SwitchDemo>(cat, "SwitchDemo", "Switch");
        addDemo<SpinnerDemo>(cat, "SpinnerDemo", "Spinner");
        addDemo<FieldValidationDemo>(cat, "FieldValidationDemo", "Field validation");
        addDemo<NumericDemo>(cat, "NumericDemo", "Numeric");
        addDemo<SliderDemo>(cat, "SliderDemo", "Slider");
        addDemo<SliderTextDemo>(cat, "SliderTextDemo", "Slider text");
        addDemo<PropertySliderDemo>(cat, "PropertySliderDemo", "Property slider");
        addDemo<RangeSliderDemo>(cat, "RangeSliderDemo", "Range slider");
        addDemo<DragNumberDemo>(cat, "DragNumberDemo", "Drag number");
        addDemo<KnobDemo>(cat, "KnobDemo", "Knob");
        addDemo<SequencerDemo>(cat, "SequencerDemo", "Sequencer");
        addDemo<VectorFieldDemo>(cat, "VectorFieldDemo", "Vector field");
        addDemo<TransformEditorDemo>(cat, "TransformEditorDemo", "Transform editor");
        addDemo<HexViewDemo>(cat, "HexViewDemo", "Hex view");
        addDemo<GradientEditorDemo>(cat, "GradientEditorDemo", "Gradient editor");
        addDemo<CurveEditorDemo>(cat, "CurveEditorDemo", "Curve editor");
        addDemo<MenuStripDemo>(cat, "MenuStripDemo", "Menu strip");
    }
    {
        controls::CollapsibleCategory *cat=list->add("Containers");
        cat->setName("Containers");

        addDemo<WindowDemo>(cat, "WindowDemo", "Window");
        addDemo<WindowButtonsDemo>(cat, "WindowButtonsDemo", "Window buttons");
        addDemo<TreeControlDemo>(cat, "TreeControlDemo", "Tree control");
        addDemo<PropertiesDemo>(cat, "PropertiesDemo", "Properties");
        addDemo<PropertyGridDemo>(cat, "PropertyGridDemo", "Property grid");
        addDemo<TabControlDemo>(cat, "TabControlDemo", "Tab control");
        addDemo<TabCloseDemo>(cat, "TabCloseDemo", "Closable tabs");
        addDemo<TabOverflowDemo>(cat, "TabOverflowDemo", "Tab overflow");
        addDemo<ScrollControlDemo>(cat, "ScrollControlDemo", "Scroll control");
        addDemo<SplitContainerDemo>(cat, "SplitContainerDemo", "Split container");
        addDemo<BoardDemo>(cat, "BoardDemo", "Board");
        addDemo<PageControlDemo>(cat, "PageControlDemo", "Page control");
        addDemo<CollapsiblePanelDemo>(cat, "CollapsiblePanelDemo", "Collapsible panels");
        addDemo<OverlayPanelDemo>(cat, "OverlayPanelDemo", "Overlay panels");
        addDemo<DrawerDemo>(cat, "DrawerDemo", "Drawers");
    }
    {
        controls::CollapsibleCategory *cat=list->add("Non-Standard");
        cat->setName("Non-Standard");

        addDemo<CollapsibleListDemo>(cat, "CollapsibleListDemo", "Collapsible list");
        addDemo<ColorPickerDemo>(cat, "ColorPickerDemo", "Color picker");
        addDemo<ColorEditDemo>(cat, "ColorEditDemo", "Color edit");
    }
    {
        controls::CollapsibleCategory *cat=list->add("Canvas");
        cat->setName("Canvas");

        addDemo<NodeGraphDemo>(cat, "NodeGraphDemo", "Node graph");
        addDemo<ZoomPanelDemo>(cat, "ZoomPanelDemo", "Zoom panel");
    }
    // the page the PageControl shows before any is selected
    if(m_center->getPageNumber() < m_names.size())
        m_shownDemo=m_names[m_center->getPageNumber()];

    // No page shown by the first update (no showDemo() at start-up): the
    // page area shows the PageControl's current page, page 0, before that
    // update's layout.
    if(m_center->hidden())
    {
        controls::Canvas *canvas=getCanvas();
        const size_t id=getControlId();

        if(!canvas || !canvas->post([id]()
            {
                if(Demo *demo=gweni_cast<Demo>(controls::Base::getControlById(id)))
                    demo->showCenter();
            }))
            showCenter();
    }
//
//    m_statusBar->sendToBack();
//    printText("Unit Test Started.\n");
//    m_lastSecond=platform::getTimeInSeconds();
//    m_frames=0;
//    list->getNamedChildren("MenuStrip").doAction();
}

Demo::~Demo()
{
    // the bar the overlay kept clear of goes with this shell
    tools::StatsOverlay::setBottomReserve(m_statsCanvas, 0);
}

void Demo::arrange(skin::Base *skin, Dim dim)
{
    ParentClass::arrange(skin, dim);

    // The bar has its place now: the canvas's stats overlay keeps clear of
    // the canvas's bottom up to the bar's top edge. It is the same at every
    // canvas size and scale, so only the first pass changes it, before the
    // overlay (after this shell among the canvas's children) is arranged.
    if((dim == Dim::Y) && m_statsCanvas && m_statusBar->visible())
    {
        const int barTop=m_statusBar->localPosToCanvas().y;

        tools::StatsOverlay::setBottomReserve(m_statsCanvas, m_statsCanvas->getHeight()-barTop);
    }
}

void Demo::onStatsToggleOn(event::Info /*info*/)
{
    if(!tools::StatsOverlay::find(m_statsCanvas))
        tools::StatsOverlay::open(m_statsCanvas);
}

void Demo::onStatsToggleOff(event::Info /*info*/)
{
    if(tools::StatsOverlay::find(m_statsCanvas))
        tools::StatsOverlay::close(m_statsCanvas);
}

void Demo::onStatsOverlayChanged(event::Info info)
{
    if(info.control != m_statsCanvas)
        return;
    m_statsButton->setToggleState(tools::StatsOverlay::find(m_statsCanvas) != nullptr);
}

void Demo::onDepthToggleOn(event::Info /*info*/)
{
    // a renderer the view cannot draw on opens nothing: the button goes off
    if(!tools::DepthView::find(m_statsCanvas) && !tools::DepthView::open(m_statsCanvas))
        m_depthButton->setToggleState(false);
}

void Demo::onDepthToggleOff(event::Info /*info*/)
{
    if(tools::DepthView::find(m_statsCanvas))
        tools::DepthView::close(m_statsCanvas);
}

void Demo::onDepthViewChanged(event::Info info)
{
    if(info.control != m_statsCanvas)
        return;
    m_depthButton->setToggleState(tools::DepthView::find(m_statsCanvas) != nullptr);
}

void Demo::onInspectorToggleOn(event::Info)
{
    if(!tools::Inspector::find(m_statsCanvas)) tools::Inspector::open(m_statsCanvas);
}

void Demo::onInspectorToggleOff(event::Info)
{
    if(tools::Inspector::find(m_statsCanvas)) tools::Inspector::close(m_statsCanvas);
}

void Demo::onInspectorChanged(event::Info info)
{
    if(info.control == m_statsCanvas)
        m_inspectorButton->setToggleState(info.integer != 0);
}

void Demo::onLinkPress(event::Info /*info*/)
{
    platform::openUrl(LinkUrl);
}

void Demo::showCenter()
{
    if(m_center->hidden())
        m_center->show();
}

void Demo::buildPage(controls::Base *page, const std::function<void(controls::Base *)> &build)
{
    const size_t before=KeyboardFocus ? KeyboardFocus->getControlId() : 0;
    const bool hadFocus=KeyboardFocus != nullptr;

    build(page);

    bool built=false;

    for(controls::Base *control=KeyboardFocus; control && !built; control=control->getParent())
        built=(control == page);

    if(!built)
        return;

    controls::Base *previous=hadFocus ? controls::Base::getControlById(before) : nullptr;

    if(previous)
        previous->focus();
    else
        KeyboardFocus->unfocus();
}

controls::Base *Demo::demoControl(size_t index) const
{
    const controls::Base::List &children=m_pageControls[index]->getChildren();

    return children.empty() ? nullptr : children.front();
}

void Demo::onCategorySelect(event::Info info)
{
 //   if(!info.packet->isControl())
 //       return;
//
//    if(m_lastControl)
//    {
//        m_lastControl->hide();
//    }
//
//    controls::Base *control=info.packet->getControl();
//
//    control->show();
//    m_lastControl=control;
    
    if(!info.packet->isSizeT())
        return;

    size_t pageIndex=info.packet->get<size_t>();

    m_center->showPage(pageIndex);
    // the page builds now if it never showed (the first one shown: as the
    // page area shows)
    showCenter();

    // The Output pane: the page shown and, for a showcase page, the states it
    // sets in its constructor; nothing for a pick of the page it logged last
    // (the page the shell is built showing is logged at its first pick).
    const bool newPage=m_names[pageIndex] != m_loggedDemo;

    m_loggedDemo=m_names[pageIndex];

    if(newPage)
    {
        if(controls::Button *button=gweni_cast<controls::Button>(m_pages[pageIndex]))
            printText("Showing "+button->getText());
    }

    if(ShowcaseNotes *notes=dynamic_cast<ShowcaseNotes *>(demoControl(pageIndex)))
    {
        if(newPage)
        {
            for(const String &line : notes->showcaseNotes())
                printText("  "+line);
        }

        notes->showcaseShown();
    }

    m_shownDemo=m_names[pageIndex];
    if(m_pageShown)
        m_pageShown(m_shownDemo, !m_showingByName);
}

bool Demo::showDemo(const String &name)
{
    for(size_t i=0; i<m_pages.size(); ++i)
    {
        controls::Button *button=gweni_cast<controls::Button>(m_pages[i]);

        if(!button || m_names[i] != name)
            continue;

        // The list button's own press path: it shows the page through
        // onCategorySelect and leaves the entry selected in the demo list.
        m_showingByName=true;
        button->doAction();
        m_showingByName=false;
        return true;
    }
    return false;
}

std::vector<String> Demo::getDemoNames() const
{
    return m_names;
}

controls::Button *Demo::demoEntry(const String &name) const
{
    for(size_t i=0; i<m_pages.size(); ++i)
    {
        if(m_names[i] == name)
            return gweni_cast<controls::Button>(m_pages[i]);
    }
    return nullptr;
}

std::vector<Demo::ListEntryFit> Demo::listEntryFits()
{
    // The list's vertical scrollbar is drawn over the right of its inner
    // panel, so a label running under it is as hidden as a clipped one.
    int barLeft=std::numeric_limits<int>::max();

    for(controls::Base *child : m_list->getActualChildren())
    {
        if(gweni_cast<controls::VerticalScrollBar>(child) && child->visible())
            barLeft=child->localPosToCanvas().x;
    }

    std::vector<ListEntryFit> fits;

    for(size_t i=0; i<m_pages.size(); ++i)
    {
        controls::Button *button=gweni_cast<controls::Button>(m_pages[i]);

        if(!button)
            continue;

        const int buttonLeft=button->localPosToCanvas().x;
        const int textLeft=buttonLeft+button->textX();
        int right=std::min(barLeft, buttonLeft+button->getWidth()-button->getPadding().right);

        // Each clipping control up to the list cuts the region the button's
        // children are drawn in (Base::drainRenderQueue).
        for(controls::Base *parent=button->getParent(); parent; parent=parent->getParent())
        {
            if(parent->shouldClip())
                right=std::min(right, parent->localPosToCanvas().x+parent->getWidth());
            if(parent == m_list)
                break;
        }

        fits.push_back({m_names[i], button->getText(), button->textWidth(), right-textLeft});
    }
    return fits;
}

void Demo::printText(const String &str)
{
    // the log follows its end, so the newest line is in view
    m_textOutput->append(controls::LogRow(str));
}

void Demo::render(skin::Base *skin)
{
//    m_frames++;
//
//    if(m_lastSecond < platform::getTimeInSeconds())
//    {
//        m_statusBar->setText(format("GWEN Unit Test - %i fps", m_frames * 2));
////        m_lastSecond=platform::getTimeInSeconds() + 0.5f;
//        m_frames=0;
//    }
//
    ParentClass::render(skin);
}

}//namespace gweni
