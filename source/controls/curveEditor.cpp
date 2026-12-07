/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/curveEditor.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/chartAxis.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/menuItem.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/inputEvent.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace gweni
{
namespace controls
{

namespace
{

//! The view keeps its spans inside this, so a zoom far out stays finite.
constexpr double MaxViewSpan=1e12;

const std::vector<CurveEditorEdit> NoEdits;

//! Where index \p i goes when the key at \p from moves to \p to.
size_t movedIndex(size_t i, size_t from, size_t to)
{
    if(i == from)
        return to;
    if((from < to) && (i > from) && (i <= to))
        return i-1;
    if((to < from) && (i >= to) && (i < from))
        return i+1;
    return i;
}

//! The first key of \p curve at or after \p time.
size_t firstKeyFrom(const Curve &curve, double time)
{
    const std::vector<Curve::Key> &keys=curve.keys();

    return (size_t)(std::lower_bound(keys.begin(), keys.end(), time,
        [](const Curve::Key &key, double t) { return key.time < t; })-keys.begin());
}

float distance(const PointF &a, const PointF &b)
{
    return std::hypot(a.x-b.x, a.y-b.y);
}

}//namespace

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(CurvePlot)
{
    setMouseInputEnabled(true);
    setKeyboardInputEnabled(true);
    setTabable(true);
}

CurveEditor *CurvePlot::getEditor() const
{
    return gweni_cast<CurveEditor>(getParent());
}

void CurvePlot::onMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return;
    if(editor->m_gesture != CurveEditor::Gesture::None)
        editor->dragTo(Point(x, y));
    else
        editor->hoverAt(Point(x, y));
}

void CurvePlot::onMouseClickLeft(int x, int y, bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return;
    if(down)
        editor->pressAt(Point(x, y));
    else
        editor->release();
}

void CurvePlot::onMouseDoubleClickLeft(int x, int y)
{
    if(CurveEditor *editor=getEditor())
        editor->doubleClickAt(Point(x, y));
}

void CurvePlot::onMouseClickRight(int x, int y, bool down)
{
    CurveEditor *editor=getEditor();

    if(editor && down)
        editor->rightPressAt(Point(x, y));
}

void CurvePlot::onMouseLeave()
{
    ParentClass::onMouseLeave();
    if(CurveEditor *editor=getEditor())
        editor->clearHover();
}

bool CurvePlot::onMouseWheeled(int delta)
{
    CurveEditor *editor=getEditor();

    if(!editor || editor->isDisabled())
        return false;
    editor->wheel(delta, false);
    return true;
}

// Shift+wheel arrives as the horizontal wheel (the canvas turns it): it zooms
// the value axis. A real horizontal wheel is taken and zooms nothing, so
// nothing above the editor scrolls sideways instead.
bool CurvePlot::onMouseWheeledH(int delta)
{
    CurveEditor *editor=getEditor();

    if(!editor || editor->isDisabled())
        return false;
    editor->wheel(delta, true);
    return true;
}

// An arrow's step in plot units: ten with Shift, a tenth with Alt.
static double stepFactor()
{
    if(input::isShiftDown())
        return 10.0;
    if(input::isAltDown())
        return 0.1;
    return 1.0;
}

bool CurvePlot::onKeyDelete(bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return false;
    if(down)
        editor->userEdit([&]() { editor->deleteSelection(); });
    return true;
}

bool CurvePlot::onKeyLeft(bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return false;
    if(down)
        editor->userEdit([&]() { editor->nudgeSelection(-stepFactor()/editor->scaleX(), 0.0); });
    return true;
}

bool CurvePlot::onKeyRight(bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return false;
    if(down)
        editor->userEdit([&]() { editor->nudgeSelection(stepFactor()/editor->scaleX(), 0.0); });
    return true;
}

bool CurvePlot::onKeyUp(bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return false;
    if(down)
        editor->userEdit([&]() { editor->nudgeSelection(0.0, stepFactor()/editor->scaleY()); });
    return true;
}

bool CurvePlot::onKeyDown(bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return false;
    if(down)
        editor->userEdit([&]() { editor->nudgeSelection(0.0, -stepFactor()/editor->scaleY()); });
    return true;
}

// Only a gesture takes it: otherwise it goes on up (a dialog's cancel).
bool CurvePlot::onKeyEscape(bool down)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return false;
    if(!down)
        return false;
    return editor->cancelGesture();
}

bool CurvePlot::onChar(gweni::UnicodeChar c)
{
    CurveEditor *editor=getEditor();

    if(!editor || editor->isDisabled())
        return false;
    if((c == 'a') || (c == 'A'))
    {
        editor->frameAll();
        return true;
    }
    if((c == 'f') || (c == 'F'))
    {
        editor->frameSelection();
        return true;
    }
    return false;
}

InputCapture *CurvePlot::pressGesture(int button)
{
    CurveEditor *editor=getEditor();

    if(!editor)
        return nullptr;
    return editor->m_pan?editor->startPan(button):nullptr;
}

}//namespace internal


// A pan from a press until its release, with the canvas's input, as a
// ZoomPanel's: under the threshold it is only held, and let go, the press and
// the release go to the canvas then (a right-click's menu); past it the view
// follows the mouse.
class CurveEditor::PanGesture: public InputCapture
{
public:

    explicit PanGesture(CurveEditor *editor): m_editor(editor) {}

    ~PanGesture() override { end(); }

    void start(Canvas *canvas, int button)
    {
        m_canvas=canvas;
        m_button=button;
        m_press=input::getMousePosition();
        m_mouse=m_press;
        m_startX0=m_editor->m_x0;
        m_startY0=m_editor->m_y0;
        m_panning=false;
        m_ctrl=input::isControlDown();
        m_shift=input::isShiftDown();
    }

    bool active() const { return m_canvas && (m_canvas->inputCapture() == this); }
    bool panning() const { return active() && m_panning; }
    bool replaying() const { return m_replaying; }
    Point mouse() const { return m_mouse; }

    void captureKey(int key, bool down) override
    {
        if(key == keys::Control)
            m_ctrl=down;
        if(key == keys::Shift)
            m_shift=down;
    }

    void captureMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/) override
    {
        m_mouse=Point(x, y);
        if(!m_editor->visible())
        {
            end();
            return;
        }
        if(!m_panning && (std::abs(x-m_press.x) < PanThreshold) && (std::abs(y-m_press.y) < PanThreshold))
            return;

        const PointF from=m_editor->plotPoint(m_press);
        const PointF to=m_editor->plotPoint(m_mouse);
        const double spanX=m_editor->m_x1-m_editor->m_x0;
        const double spanY=m_editor->m_y1-m_editor->m_y0;
        const double x0=m_startX0-(double(to.x)-from.x)/m_editor->scaleX();
        const double y0=m_startY0+(double(to.y)-from.y)/m_editor->scaleY();

        m_panning=true;
        m_editor->setView(x0, x0+spanX, y0, y0+spanY);
    }

    void captureMouseButton(int button, bool down) override
    {
        if(!down && (button == m_button))
            release();
    }

    // A zoom mid-drag goes on from where the mouse and the view are now.
    void captureMouseWheel(int delta, Dim dim) override
    {
        if(!m_editor->visible() || m_editor->isDisabled())
            return;

        m_editor->wheelAt(delta, dim == Dim::X, m_mouse, m_ctrl, m_shift);
        m_press=m_mouse;
        m_startX0=m_editor->m_x0;
        m_startY0=m_editor->m_y0;
    }

    void captureCanvasDeleted(Canvas * /*canvas*/) override { m_canvas=nullptr; }

    void end()
    {
        if(active())
            m_canvas->setInputCapture(nullptr);
        m_canvas=nullptr;
        m_panning=false;
    }

private:

    void release()
    {
        Canvas *canvas=m_canvas;
        const bool panned=m_panning;
        const int button=m_button;
        const Point mouse=m_mouse;

        end();
        if(!canvas)
            return;

        if(!panned)
        {
            m_replaying=true;
            canvas->inputMouseButton(button, true);
            canvas->inputMouseButton(button, false);
            m_replaying=false;
        }

        const Point at=input::getMousePosition();

        if((at.x != mouse.x) || (at.y != mouse.y))
            canvas->inputMouseMoved(mouse.x, mouse.y, mouse.x-at.x, mouse.y-at.y);
    }

    CurveEditor *m_editor;
    Canvas *m_canvas=nullptr;
    int m_button=0;
    Point m_press;
    Point m_mouse;
    double m_startX0=0.0;
    double m_startY0=0.0;
    bool m_panning=false;
    bool m_replaying=false;
    bool m_ctrl=false;
    bool m_shift=false;
};


GWENI_CONTROL_CONSTRUCTOR(CurveEditor)
{
    setSize(480, 320);
    m_pan=std::make_unique<PanGesture>(this);

    m_plot=newChild<internal::CurvePlot>();
    m_plot->setPlacement(Placement::Owner);

    m_timeField=newChild<DragNumber>();
    m_timeField->setPlacement(Placement::Owner);
    m_timeField->setFormat("t %.3f");
    m_timeField->setWidth(FieldWidth);
    m_timeField->onValueChanged.add(this, &CurveEditor::onTimeFieldChanged);

    m_valueField=newChild<DragNumber>();
    m_valueField->setPlacement(Placement::Owner);
    m_valueField->setFormat("v %.3f");
    m_valueField->setWidth(FieldWidth);
    m_valueField->onValueChanged.add(this, &CurveEditor::onValueFieldChanged);
    m_timeField->asValueEditor()->onEdit.add(this, &CurveEditor::onFieldEdit);
    m_valueField->asValueEditor()->onEdit.add(this, &CurveEditor::onFieldEdit);

    m_edits.setFormatter([this]() { return keysText(); });
    m_edits.setParser([this](const String &text) { return setKeysText(text); });
    m_edits.setStateHandler([this](ValueEditor::State state) {
        if(state == ValueEditor::State::ReadOnly)
            readOnlyChanged();
        // inherited, its footer fields show it
        else if(state == ValueEditor::State::Inherited)
        {
            m_timeField->asValueEditor()->setInherited(m_edits.isInherited());
            m_valueField->asValueEditor()->setInherited(m_edits.isInherited());
        }
    });
    m_edits.addClipboardAccelerators(m_plot);

    syncFields();
}

namespace
{
const char *const ModeNames[]={"linear", "constant", "smooth", "free", "broken"};
}

String CurveEditor::keysText() const
{
    String text;

    for(size_t i=0; i < m_curves.size(); ++i)
    {
        const Curve *curve=m_curves[i].curve;

        if(i > 0)
            text+="\n";
        for(size_t k=0; k < curve->keyCount(); ++k)
        {
            const Curve::Key &key=curve->key(k);
            const int mode=key.broken && (key.mode == Curve::TangentMode::Free)?4:int(key.mode);

            if(k > 0)
                text+=", ";
            text+=ValueEditor::numberText(key.time)+" "+ValueEditor::numberText(key.value)+" "+ModeNames[mode];
            if(key.mode == Curve::TangentMode::Free)
                text+=" "+ValueEditor::numberText(key.inTangent)+" "+ValueEditor::numberText(key.outTangent);
        }
    }
    return text;
}

bool CurveEditor::setKeysText(const String &text)
{
    std::vector<std::vector<Curve::Key>> curves;
    size_t start=0;

    // blank text (an empty clipboard) is no value, not every key deleted
    if(text.find_first_not_of(" \t\r\n") == String::npos)
        return false;

    // a line a curve, as many as the editor has
    while(true)
    {
        const size_t end=text.find('\n', start);
        const String line=text.substr(start, end == String::npos?String::npos:end-start);
        std::vector<Curve::Key> keys;
        size_t at=0;

        while(line.find_first_not_of(" ,", at) != String::npos)
        {
            const size_t comma=line.find(',', at);
            std::vector<String> words;
            const String item=line.substr(at, comma == String::npos?String::npos:comma-at);
            size_t w=0;

            while((w=item.find_first_not_of(' ', w)) != String::npos)
            {
                const size_t e=item.find(' ', w);

                words.push_back(item.substr(w, e == String::npos?String::npos:e-w));
                w=(e == String::npos)?item.size():e;
            }

            Curve::Key key;
            int mode=-1;

            for(int m=0; m < 5; ++m)
            {
                if((words.size() >= 3) && (words[2] == ModeNames[m]))
                    mode=m;
            }
            if((mode < 0) || (words.size() != ((mode >= 3)?5u:3u)) || !DragNumber::parseNumber(words[0], key.time)
                || !DragNumber::parseNumber(words[1], key.value))
                return false;
            key.mode=Curve::TangentMode(std::min(mode, 3));
            key.broken=(mode == 4);
            if((mode >= 3) && (!DragNumber::parseNumber(words[3], key.inTangent)
                || !DragNumber::parseNumber(words[4], key.outTangent)))
                return false;
            keys.push_back(key);
            if(comma == String::npos)
                break;
            at=comma+1;
        }
        curves.push_back(std::move(keys));
        if(end == String::npos)
            break;
        start=end+1;
    }
    if(curves.size() != m_curves.size())
        return false;

    for(size_t i=0; i < curves.size(); ++i)
    {
        Curve *curve=m_curves[i].curve;
        const Curve before=*curve;

        curve->setKeys(std::move(curves[i]));
        if(*curve == before)
            continue;
        curveChanged(i);
        fireChanged(i, 0);
    }
    return true;
}

void CurveEditor::userEdit(const std::function<void()> &change)
{
    const uint64_t before=m_changeCount;

    change();
    if(m_changeCount != before)
        m_edits.discrete(m_plot);
}

void CurveEditor::onFieldEdit(event::Info info)
{
    Base *field=info.controlCaller;

    switch(static_cast<EditPhase>(info.integer))
    {
    case EditPhase::Begin:
        m_edits.begin(field);
        break;
    case EditPhase::Update:
        // a field's change the curve did not take (no key selected) is no
        // Update
        if(m_fieldChanged)
        {
            m_fieldChanged=false;
            m_edits.update(field);
        }
        break;
    case EditPhase::Commit:
        m_fieldChanged=false;
        m_edits.commit();
        break;
    case EditPhase::Cancel:
        // the field has put its number back, and the key with it
        m_fieldChanged=false;
        m_edits.cancel();
        break;
    }
}

CurveEditor::~CurveEditor()
{
    m_pan->end();
    if(gweni::MouseFocus == m_plot)
        gweni::MouseFocus=nullptr;

    Menu *menu=gweni_cast<Menu>(getControlById(m_menuId));

    if(!menu)
        return;

    m_menuId=0;
    m_plot->setContextMenu(nullptr);

    Canvas *canvas=menu->getCanvas();

    if(canvas && canvas->releasingChildren())
        return;

    const bool deletesItself=menu->deleteOnClose();

    menu->closeAll();
    menu->close();
    if(!deletesItself)
        menu->delayedDelete();
}

//------------------------------------------------------------------------------
// Curves
//------------------------------------------------------------------------------

size_t CurveEditor::addCurve(Curve *curve, const String &surface)
{
    ++m_modelSerial;
    CurveEntry entry;

    entry.curve=curve;
    entry.surface=surface.empty()?"CurveCurve"+std::to_string(m_curves.size()%4):surface;
    m_curves.push_back(std::move(entry));
    m_plot->addStateChange(StateChange_Background);
    // each curve is a depth layer of the plot's
    m_plot->layersChanged();
    return m_curves.size()-1;
}

void CurveEditor::clearCurves()
{
    ++m_modelSerial;
    endGesture();
    m_curves.clear();
    m_hovered=false;
    syncFields();
    m_plot->addStateChange(StateChange_Background);
    m_plot->layersChanged();
}

Curve *CurveEditor::getCurve(size_t index) const
{
    return (index < m_curves.size())?m_curves[index].curve:nullptr;
}

const String &CurveEditor::getCurveSurface(size_t index) const
{
    static const String none;

    return (index < m_curves.size())?m_curves[index].surface:none;
}

void CurveEditor::curveChanged(size_t index)
{
    if(index >= m_curves.size())
        return;

    ++m_modelSerial;
    // a gesture's keys are not the curve's now
    endGesture();

    CurveEntry &entry=m_curves[index];
    const size_t count=entry.curve->keyCount();

    entry.selected.erase(std::lower_bound(entry.selected.begin(), entry.selected.end(), count),
        entry.selected.end());
    if(m_hovered && (m_hover.curve == index) && (m_hover.key >= count))
        m_hovered=false;
    logAll(index);
    syncFields();
}

//------------------------------------------------------------------------------
// The change log
//------------------------------------------------------------------------------

void CurveEditor::logEdit(size_t index, const CurveEditorEdit &edit)
{
    if(index >= m_curves.size())
        return;

    CurveEntry &entry=m_curves[index];

    m_plot->addStateChange(StateChange_Background);
    if(entry.all)
        return;
    if(entry.edits.size() >= MaxPendingEdits)
    {
        logAll(index);
        return;
    }
    entry.edits.push_back(edit);
}

void CurveEditor::logLook(size_t curve, size_t key)
{
    CurveEditorEdit edit;

    edit.kind=CurveEditorEdit::Kind::KeyLook;
    edit.first=key;
    logEdit(curve, edit);
}

void CurveEditor::logAll(size_t index)
{
    if(index >= m_curves.size())
        return;

    m_curves[index].all=true;
    m_curves[index].edits.clear();
    m_plot->addStateChange(StateChange_Background);
}

const std::vector<CurveEditorEdit> &CurveEditor::pendingEdits(size_t index) const
{
    return (index < m_curves.size())?m_curves[index].edits:NoEdits;
}

bool CurveEditor::pendingAll(size_t index) const
{
    return (index < m_curves.size()) && m_curves[index].all;
}

void CurveEditor::clearPendingEdits()
{
    for(CurveEntry &entry : m_curves)
    {
        entry.all=false;
        entry.edits.clear();
    }
}

//------------------------------------------------------------------------------
// The view
//------------------------------------------------------------------------------

void CurveEditor::setView(double x0, double x1, double y0, double y1)
{
    x0=Curve::clean(x0);
    x1=Curve::clean(x1);
    y0=Curve::clean(y0);
    y1=Curve::clean(y1);
    if(x1 < x0)
        std::swap(x0, x1);
    if(y1 < y0)
        std::swap(y0, y1);

    // a span kept between the least and the most, about its middle
    auto keep=[](double &lo, double &hi)
    {
        const double span=hi-lo;

        if((span >= MinViewSpan) && (span <= MaxViewSpan))
            return;

        const double middle=lo*0.5+hi*0.5;
        const double half=std::min(std::max(span, MinViewSpan), MaxViewSpan)*0.5;

        lo=middle-half;
        hi=middle+half;
    };

    keep(x0, x1);
    keep(y0, y1);
    if((x0 == m_x0) && (x1 == m_x1) && (y0 == m_y0) && (y1 == m_y1))
        return;

    m_x0=x0;
    m_x1=x1;
    m_y0=y0;
    m_y1=y1;
    viewChanged();
}

void CurveEditor::viewChanged()
{
    ++m_viewSerial;
    m_plot->addStateChange(StateChange_Background);

    // the key under a resting mouse may be another one now
    if(m_gesture == Gesture::None)
    {
        if(HoveredControl == m_plot)
            hoverAt(m_pan->active()?m_pan->mouse():input::getMousePosition());
        else
            clearHover();
    }
}

double CurveEditor::scaleX() const
{
    return double(std::max(1, m_plot->getWidth()))/(m_x1-m_x0);
}

double CurveEditor::scaleY() const
{
    return double(std::max(1, m_plot->getHeight()))/(m_y1-m_y0);
}

double CurveEditor::minorStep(Dim dim) const
{
    const double span=(dim == Dim::X)?m_x1-m_x0:m_y1-m_y0;
    const int length=(dim == Dim::X)?m_plot->getWidth():m_plot->getHeight();

    return axis::niceStep(span, std::max(1, int(float(length)/GridMinGap)));
}

bool CurveEditor::snapAxis(double value, Dim dim, double &target) const
{
    target=value;
    const double scale=(dim == Dim::X)?scaleX():scaleY();
    double best=std::numeric_limits<double>::infinity();
    bool found=false;
    auto consider=[&](double candidate)
    {
        const double distance=std::abs(candidate-value)*scale;

        if((distance <= SnapDistance) && (distance < best))
        {
            target=candidate;
            best=distance;
            found=true;
        }
    };

    // The nearest multiple among the ticks axis::valueTicks() draws, with
    // its endpoint slack, without building a vector of the whole grid.
    const double step=minorStep(dim);
    const double lo=(dim == Dim::X)?m_x0:m_y0;
    const double hi=(dim == Dim::X)?m_x1:m_y1;
    const double first=std::ceil(lo/step-1e-4);
    const double last=std::floor(hi/step+1e-4);

    if((first <= last) && (last-first <= 100000.0))
        consider(std::clamp(std::round(value/step), first, last)*step);

    if(dim == Dim::X)
    {
        const double window=SnapDistance/scale;

        for(const CurveEntry &entry : m_curves)
        {
            const Curve &curve=*entry.curve;

            // Only keys in the on-screen radius, found by time. Selected
            // keys move together and must never attract their own drag.
            for(size_t i=firstKeyFrom(curve, value-window);
                (i < curve.keyCount()) && (curve.key(i).time <= value+window); ++i)
            {
                if(!std::binary_search(entry.selected.begin(), entry.selected.end(), i))
                    consider(curve.key(i).time);
            }
        }
    }
    return found;
}

void CurveEditor::setSnapping(bool snapping)
{
    m_snapping=snapping;
    if(!snapping)
        setSnapGuide(false);
}

bool CurveEditor::getSnapGuide(Dim &dim, double &value) const
{
    if(!m_snapGuide)
        return false;
    dim=m_snapDim;
    value=m_snapValue;
    return true;
}

void CurveEditor::setSnapGuide(bool shown, Dim dim, double value)
{
    if((shown == m_snapGuide) && (!shown || ((dim == m_snapDim) && (value == m_snapValue))))
        return;
    m_snapGuide=shown;
    m_snapDim=dim;
    m_snapValue=value;
    m_plot->addStateChange(StateChange_Background);
}

PointF CurveEditor::curveToLocal(const CurvePoint &point) const
{
    return PointF(float((point.x-m_x0)*scaleX()), float((m_y1-point.y)*scaleY()));
}

CurvePoint CurveEditor::localToCurve(const PointF &local) const
{
    return CurvePoint{m_x0+double(local.x)/scaleX(), m_y1-double(local.y)/scaleY()};
}

void CurveEditor::zoomAt(double factorX, double factorY, const PointF &at)
{
    if(!(factorX > 0.0) || !(factorY > 0.0))
        return;

    const CurvePoint fixed=localToCurve(at);
    const double spanX=std::min(std::max((m_x1-m_x0)/factorX, MinViewSpan), MaxViewSpan);
    const double spanY=std::min(std::max((m_y1-m_y0)/factorY, MinViewSpan), MaxViewSpan);
    const double width=std::max(1, m_plot->getWidth());
    const double height=std::max(1, m_plot->getHeight());
    const double x0=fixed.x-double(at.x)*spanX/width;
    const double y1=fixed.y+double(at.y)*spanY/height;

    setView(x0, x0+spanX, y1-spanY, y1);
}

void CurveEditor::panBy(const PointF &delta)
{
    const double dx=double(delta.x)/scaleX();
    const double dy=double(delta.y)/scaleY();

    setView(m_x0-dx, m_x1-dx, m_y0+dy, m_y1+dy);
}

void CurveEditor::frameAll()
{
    frameKeys(false);
}

void CurveEditor::frameSelection()
{
    frameKeys(selectionSize() > 0);
}

void CurveEditor::frameKeys(bool selectedOnly)
{
    double minX=std::numeric_limits<double>::max();
    double maxX=-minX;
    double minY=minX;
    double maxY=-minX;
    bool any=false;

    auto take=[&](const Curve::Key &key)
    {
        minX=std::min(minX, key.time);
        maxX=std::max(maxX, key.time);
        minY=std::min(minY, key.value);
        maxY=std::max(maxY, key.value);
        any=true;
    };

    for(const CurveEntry &entry : m_curves)
    {
        if(selectedOnly)
        {
            for(size_t key : entry.selected)
                take(entry.curve->key(key));
        }
        else if(entry.curve->keyCount() > 0)
        {
            // sorted by time: the ends give the time's extent
            take(entry.curve->keys().front());
            take(entry.curve->keys().back());
            for(const Curve::Key &key : entry.curve->keys())
            {
                minY=std::min(minY, key.value);
                maxY=std::max(maxY, key.value);
            }
        }
    }
    if(!any)
        return;

    auto pad=[](double &lo, double &hi)
    {
        if(hi-lo < MinViewSpan)
        {
            lo-=0.5;
            hi+=0.5;
            return;
        }

        const double margin=(hi-lo)*FramePadding;

        lo-=margin;
        hi+=margin;
    };

    pad(minX, maxX);
    pad(minY, maxY);
    setView(minX, maxX, minY, maxY);
}

//------------------------------------------------------------------------------
// Selection and hover
//------------------------------------------------------------------------------

bool CurveEditor::isSelected(size_t curve, size_t key) const
{
    if(curve >= m_curves.size())
        return false;

    const std::vector<size_t> &selected=m_curves[curve].selected;

    return std::binary_search(selected.begin(), selected.end(), key);
}

std::vector<CurveKeyRef> CurveEditor::getSelection() const
{
    std::vector<CurveKeyRef> keys;

    for(size_t curve=0; curve < m_curves.size(); ++curve)
    {
        for(size_t key : m_curves[curve].selected)
            keys.push_back(CurveKeyRef{curve, key});
    }
    return keys;
}

size_t CurveEditor::selectionSize() const
{
    size_t count=0;

    for(const CurveEntry &entry : m_curves)
        count+=entry.selected.size();
    return count;
}

void CurveEditor::setCurveSelection(size_t curve, std::vector<size_t> selected)
{
    std::sort(selected.begin(), selected.end());
    selected.erase(std::unique(selected.begin(), selected.end()), selected.end());

    std::vector<size_t> &old=m_curves[curve].selected;

    if(old == selected)
        return;
    ++m_selectionSerial;

    // the keys in one and not the other change their look
    std::vector<size_t> changed;

    std::set_symmetric_difference(old.begin(), old.end(), selected.begin(), selected.end(),
        std::back_inserter(changed));
    old=std::move(selected);
    for(size_t key : changed)
        logLook(curve, key);
}

void CurveEditor::setSelection(const std::vector<CurveKeyRef> &keys)
{
    std::vector<std::vector<size_t>> wanted(m_curves.size());

    for(const CurveKeyRef &ref : keys)
    {
        if((ref.curve < m_curves.size()) && (ref.key < m_curves[ref.curve].curve->keyCount()))
            wanted[ref.curve].push_back(ref.key);
    }
    for(size_t curve=0; curve < m_curves.size(); ++curve)
        setCurveSelection(curve, std::move(wanted[curve]));
    syncFields();
}

void CurveEditor::select(size_t curve, size_t key, bool selected)
{
    if((curve >= m_curves.size()) || (key >= m_curves[curve].curve->keyCount()))
        return;

    std::vector<size_t> keys=m_curves[curve].selected;

    if(selected)
        keys.push_back(key);
    else
        keys.erase(std::remove(keys.begin(), keys.end(), key), keys.end());
    setCurveSelection(curve, std::move(keys));
    syncFields();
}

void CurveEditor::clearSelection()
{
    for(size_t curve=0; curve < m_curves.size(); ++curve)
        setCurveSelection(curve, {});
    syncFields();
}

std::vector<std::vector<size_t>> CurveEditor::snapshotSelection() const
{
    std::vector<std::vector<size_t>> snapshot;

    for(const CurveEntry &entry : m_curves)
        snapshot.push_back(entry.selected);
    return snapshot;
}

void CurveEditor::restoreSelection(const std::vector<std::vector<size_t>> &snapshot)
{
    for(size_t curve=0; (curve < m_curves.size()) && (curve < snapshot.size()); ++curve)
    {
        std::vector<size_t> selected=snapshot[curve];
        const size_t count=m_curves[curve].curve->keyCount();

        // The app may have removed keys before ending the marquee.
        selected.erase(std::lower_bound(selected.begin(), selected.end(), count), selected.end());
        setCurveSelection(curve, std::move(selected));
    }
    syncFields();
}

bool CurveEditor::getHoveredKey(CurveKeyRef &key) const
{
    if(m_hovered)
        key=m_hover;
    return m_hovered;
}

bool CurveEditor::showsHandles(size_t curve, size_t key) const
{
    return isSelected(curve, key) && (m_curves[curve].curve->key(key).mode == Curve::TangentMode::Free);
}

size_t CurveEditor::shownHandleCount() const
{
    size_t count=0;

    for(size_t curve=0; curve < m_curves.size(); ++curve)
    {
        for(size_t key : m_curves[curve].selected)
        {
            if(showsHandles(curve, key))
                ++count;
        }
    }
    return count;
}

// Each handle HandleLength from its key along its tangent as drawn: the out
// handle to the right, the in handle to the left.
void CurveEditor::handlePositions(size_t curve, size_t key, PointF &in, PointF &out) const
{
    const Curve::Key &k=m_curves[curve].curve->key(key);
    const PointF at=curveToLocal(CurvePoint{k.time, k.value});

    auto along=[&](double slope, float side)
    {
        const double dx=scaleX();
        const double dy=-slope*scaleY();
        const double length=std::hypot(dx, dy);

        if(!(length > 0.0) || !std::isfinite(length))
            return PointF(at.x+side*HandleLength, at.y);
        return PointF(float(at.x+side*HandleLength*dx/length), float(at.y+side*HandleLength*dy/length));
    };

    in=along(k.inTangent, -1.0f);
    out=along(k.outTangent, 1.0f);
}

void CurveEditor::hoverAt(const Point &canvasPoint)
{
    CurveKeyRef key;
    const bool hovered=!isDisabled() && keyAt(plotPoint(canvasPoint), key);

    if((hovered == m_hovered) && (!hovered || (key == m_hover)))
        return;

    if(m_hovered)
        logLook(m_hover.curve, m_hover.key);
    m_hovered=hovered;
    m_hover=key;
    if(m_hovered)
        logLook(m_hover.curve, m_hover.key);
}

void CurveEditor::clearHover()
{
    if(!m_hovered || (m_gesture != Gesture::None))
        return;

    m_hovered=false;
    logLook(m_hover.curve, m_hover.key);
}

//------------------------------------------------------------------------------
// Hit tests
//------------------------------------------------------------------------------

bool CurveEditor::keyAt(const PointF &at, CurveKeyRef &key) const
{
    float best=KeyHitRadius;
    bool found=false;
    const double from=localToCurve(PointF(at.x-KeyHitRadius, 0.0f)).x;
    const double to=localToCurve(PointF(at.x+KeyHitRadius, 0.0f)).x;

    // Discs share a depth and the first curve's slots are drawn first under
    // a LESS depth test, so it wins a tie.
    for(size_t curve=0; curve<m_curves.size(); ++curve)
    {
        const Curve &c=*m_curves[curve].curve;

        // only the keys whose time is within the radius: a binary search
        for(size_t i=firstKeyFrom(c, from); (i < c.keyCount()) && (c.key(i).time <= to); ++i)
        {
            const float d=distance(curveToLocal(CurvePoint{c.key(i).time, c.key(i).value}), at);

            if(d <= best && (!found || (d < best)))
            {
                best=d;
                key=CurveKeyRef{curve, i};
                found=true;
            }
        }
    }
    return found;
}

bool CurveEditor::handleAt(const PointF &at, CurveKeyRef &key, bool &out) const
{
    float best=HandleHitRadius;
    bool found=false;

    for(size_t curve=m_curves.size(); curve-- > 0;)
    {
        for(size_t i : m_curves[curve].selected)
        {
            if(!showsHandles(curve, i))
                continue;

            PointF in, outPoint;

            handlePositions(curve, i, in, outPoint);
            for(int side=0; side < 2; ++side)
            {
                const float d=distance(side?outPoint:in, at);

                if(d <= best && (!found || (d < best)))
                {
                    best=d;
                    key=CurveKeyRef{curve, i};
                    out=(side == 1);
                    found=true;
                }
            }
        }
    }
    return found;
}

bool CurveEditor::curveAt(const PointF &at, size_t &curve) const
{
    float best=CurveHitDistance;
    bool found=false;
    const double time=localToCurve(at).x;

    for(size_t index=m_curves.size(); index-- > 0;)
    {
        const Curve &c=*m_curves[index].curve;

        if(c.keyCount() == 0)
            continue;

        const float y=curveToLocal(CurvePoint{time, c.evaluate(time)}).y;
        const float d=std::fabs(y-at.y);

        if(d <= best && (!found || (d < best)))
        {
            best=d;
            curve=index;
            found=true;
        }
    }
    return found;
}

void CurveEditor::keysIn(const PointF &min, const PointF &max, std::vector<std::vector<size_t>> &found) const
{
    const CurvePoint low=localToCurve(PointF(min.x, max.y));
    const CurvePoint high=localToCurve(PointF(max.x, min.y));

    found.assign(m_curves.size(), {});
    for(size_t curve=0; curve < m_curves.size(); ++curve)
    {
        const Curve &c=*m_curves[curve].curve;

        for(size_t i=firstKeyFrom(c, low.x); (i < c.keyCount()) && (c.key(i).time <= high.x); ++i)
        {
            if((c.key(i).value >= low.y) && (c.key(i).value <= high.y))
                found[curve].push_back(i);
        }
    }
}

//------------------------------------------------------------------------------
// Index bookkeeping
//------------------------------------------------------------------------------

void CurveEditor::keyMoved(size_t curve, size_t from, size_t to)
{
    if(from == to)
        return;

    std::vector<size_t> &selected=m_curves[curve].selected;

    for(size_t &key : selected)
        key=movedIndex(key, from, to);
    std::sort(selected.begin(), selected.end());
    // A reorder changes indices, not which keys were selected at the press.
    if(curve < m_snapshot.size())
    {
        for(size_t &key : m_snapshot[curve])
            key=movedIndex(key, from, to);
        std::sort(m_snapshot[curve].begin(), m_snapshot[curve].end());
    }

    auto follow=[&](CurveKeyRef &ref)
    {
        if(ref.curve == curve)
            ref.key=movedIndex(ref.key, from, to);
    };

    follow(m_hover);
    follow(m_pressedKey);
    follow(m_tangentKey);
    for(DraggedKey &dragged : m_dragged)
        follow(dragged.ref);
}

void CurveEditor::keyRemoved(size_t curve, size_t index)
{
    std::vector<size_t> &selected=m_curves[curve].selected;

    selected.erase(std::remove(selected.begin(), selected.end(), index), selected.end());
    for(size_t &key : selected)
    {
        if(key > index)
            --key;
    }
    if(m_hovered && (m_hover.curve == curve))
    {
        if(m_hover.key == index)
            m_hovered=false;
        else if(m_hover.key > index)
            --m_hover.key;
    }
    m_dragged.erase(std::remove_if(m_dragged.begin(), m_dragged.end(), [&](const DraggedKey &dragged)
        { return (dragged.ref.curve == curve) && (dragged.ref.key == index); }), m_dragged.end());
    for(DraggedKey &dragged : m_dragged)
    {
        if((dragged.ref.curve == curve) && (dragged.ref.key > index))
            --dragged.ref.key;
    }
}

void CurveEditor::keyInserted(size_t curve, size_t index)
{
    for(size_t &key : m_curves[curve].selected)
    {
        if(key >= index)
            ++key;
    }

    auto follow=[&](CurveKeyRef &ref)
    {
        if((ref.curve == curve) && (ref.key >= index))
            ++ref.key;
    };

    follow(m_hover);
    follow(m_pressedKey);
    follow(m_tangentKey);
    for(DraggedKey &dragged : m_dragged)
        follow(dragged.ref);
}

//------------------------------------------------------------------------------
// The user's edits
//------------------------------------------------------------------------------

void CurveEditor::fireChanged(size_t curve, size_t key)
{
    event::Info info(this);
    const uint64_t serial=m_modelSerial;
    const uint64_t selectionSerial=m_selectionSerial;

    info.point=Point(int(curve), int(key));
    ++m_changeCount;
    onChanged.call(this, info);
    if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
        endGesture();
}

void CurveEditor::fireSelectionChanged()
{
    onSelectionChanged.call(this);
}

size_t CurveEditor::moveKey(size_t curve, size_t index, double time, double value, bool &changed)
{
    Curve *c=m_curves[curve].curve;
    const Curve::Key &key=c->key(index);

    time=Curve::clean(time);
    value=Curve::clean(value);
    changed=false;
    if((key.time == time) && (key.value == value))
        return index;

    const size_t to=c->moveKey(index, time, value);
    CurveEditorEdit spans;
    CurveEditorEdit keys;

    spans.kind=CurveEditorEdit::Kind::Spans;
    spans.first=c->lastChange().first;
    spans.removed=c->lastChange().removed;
    spans.inserted=c->lastChange().inserted;
    keys.kind=CurveEditorEdit::Kind::Keys;
    keys.first=std::min(index, to);
    keys.removed=keys.inserted=(std::max(index, to)-keys.first)+1;
    logEdit(curve, spans);
    logEdit(curve, keys);
    keyMoved(curve, index, to);
    changed=true;
    return to;
}

// Every dragged key to its press position plus (dt, dv): towards the motion's
// side first, so keys moving together pass one another in order.
static void sortForMotion(std::vector<size_t> &order, const std::vector<CurveKeyRef> &refs, bool forward)
{
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b)
    {
        if(refs[a].curve != refs[b].curve)
            return refs[a].curve < refs[b].curve;
        return forward?(refs[a].key > refs[b].key):(refs[a].key < refs[b].key);
    });
}

void CurveEditor::nudgeSelection(double dt, double dv)
{
    ++m_modelSerial;
    if(!takesEdits() || (m_gesture != Gesture::None) || (selectionSize() == 0))
        return;

    std::vector<CurveKeyRef> refs=getSelection();
    std::vector<size_t> order(refs.size());

    for(size_t i=0; i < order.size(); ++i)
        order[i]=i;
    sortForMotion(order, refs, dt > 0.0);
    const uint64_t serial=m_modelSerial;
    // an onChanged handler may set the selection: the ranks below are the
    // selection's at the start, so the loop stops there too
    const uint64_t selectionSerial=m_selectionSerial;

    // the refs are the selection's; each move renumbers the selection, so
    // the next key is looked up by its place in the sorted selection
    for(size_t i : order)
    {
        // a move only reorders keys of its curve that sit between: the
        // selection's sorted order tells the key by its rank there
        const CurveKeyRef ref=refs[i];
        size_t rank=0;

        for(size_t j=0; j < refs.size(); ++j)
        {
            if((refs[j].curve == ref.curve) && (refs[j].key < ref.key))
                ++rank;
        }

        const size_t key=m_curves[ref.curve].selected[rank];
        const Curve::Key &k=m_curves[ref.curve].curve->key(key);
        bool changed=false;
        const size_t to=moveKey(ref.curve, key, k.time+dt, k.value+dv, changed);

        if(changed)
            fireChanged(ref.curve, to);
        if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
            break;
    }
    syncFields();
}

size_t CurveEditor::addKeyAt(size_t curve, double time)
{
    ++m_modelSerial;
    if(curve >= m_curves.size())
        return 0;

    endGesture();

    Curve *c=m_curves[curve].curve;
    const size_t index=c->addKey(time);
    CurveEditorEdit spans;
    CurveEditorEdit keys;

    spans.kind=CurveEditorEdit::Kind::Spans;
    spans.first=c->lastChange().first;
    spans.removed=c->lastChange().removed;
    spans.inserted=c->lastChange().inserted;
    keys.kind=CurveEditorEdit::Kind::Keys;
    keys.first=index;
    keys.inserted=1;
    keyInserted(curve, index);
    logEdit(curve, spans);
    logEdit(curve, keys);

    const std::vector<CurveKeyRef> before=getSelection();

    setSelection({CurveKeyRef{curve, index}});
    const std::vector<CurveKeyRef> selected=getSelection();
    const uint64_t selectionSerial=m_selectionSerial;
    fireChanged(curve, index);
    // Reporting an app edit alone leaves this user selection to notify; a
    // handler that changes the selection supersedes the pending notification.
    if((m_selectionSerial != selectionSerial) || (getSelection() != selected))
        return index;
    if(selected != before)
        fireSelectionChanged();
    return index;
}

bool CurveEditor::deleteSelection()
{
    ++m_modelSerial;
    if(!takesEdits() || (m_gesture != Gesture::None) || (selectionSize() == 0))
        return false;

    const uint64_t serial=m_modelSerial;
    const uint64_t selectionSerial=m_selectionSerial;
    bool stop=false;
    for(size_t curve=0; curve < m_curves.size() && !stop; ++curve)
    {
        Curve *c=m_curves[curve].curve;
        // the highest first, so the lower indices stay
        const std::vector<size_t> selected=m_curves[curve].selected;

        for(size_t i=selected.size(); i-- > 0;)
        {
            const size_t key=selected[i];

            c->removeKey(key);

            CurveEditorEdit spans;
            CurveEditorEdit keys;

            spans.kind=CurveEditorEdit::Kind::Spans;
            spans.first=c->lastChange().first;
            spans.removed=c->lastChange().removed;
            spans.inserted=c->lastChange().inserted;
            keys.kind=CurveEditorEdit::Kind::Keys;
            keys.first=key;
            keys.removed=1;
            keyRemoved(curve, key);
            logEdit(curve, spans);
            logEdit(curve, keys);
            fireChanged(curve, key);
            if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
            {
                stop=true;
                break;
            }
        }
    }
    syncFields();
    fireSelectionChanged();
    return true;
}

void CurveEditor::setSelectionMode(Curve::TangentMode mode)
{
    ++m_modelSerial;
    const uint64_t serial=m_modelSerial;
    const uint64_t selectionSerial=m_selectionSerial;
    for(const CurveKeyRef &ref : getSelection())
    {
        Curve *c=m_curves[ref.curve].curve;
        const Curve::Key before=c->key(ref.key);

        c->setMode(ref.key, mode);
        if(c->key(ref.key) == before)
            continue;

        CurveEditorEdit spans;

        spans.kind=CurveEditorEdit::Kind::Spans;
        spans.first=c->lastChange().first;
        spans.removed=c->lastChange().removed;
        spans.inserted=c->lastChange().inserted;
        logEdit(ref.curve, spans);
        // the handles come or go with Free
        logLook(ref.curve, ref.key);
        fireChanged(ref.curve, ref.key);
        if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
            break;
    }
}

void CurveEditor::setSelectionBroken(bool broken)
{
    ++m_modelSerial;
    const uint64_t serial=m_modelSerial;
    const uint64_t selectionSerial=m_selectionSerial;
    for(const CurveKeyRef &ref : getSelection())
    {
        Curve *c=m_curves[ref.curve].curve;
        const Curve::Key before=c->key(ref.key);

        c->setBroken(ref.key, broken);
        if(c->key(ref.key) == before)
            continue;

        CurveEditorEdit spans;

        spans.kind=CurveEditorEdit::Kind::Spans;
        spans.first=c->lastChange().first;
        spans.removed=c->lastChange().removed;
        spans.inserted=c->lastChange().inserted;
        logEdit(ref.curve, spans);
        logLook(ref.curve, ref.key);
        fireChanged(ref.curve, ref.key);
        if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
            break;
    }
}

void CurveEditor::setSelectedTime(double time)
{
    ++m_modelSerial;
    if(selectionSize() != 1)
        return;

    const CurveKeyRef ref=getSelection().front();
    bool changed=false;
    const size_t to=moveKey(ref.curve, ref.key, time, m_curves[ref.curve].curve->key(ref.key).value, changed);

    if(changed)
    {
        syncFields();
        fireChanged(ref.curve, to);
    }
}

void CurveEditor::setSelectedValue(double value)
{
    ++m_modelSerial;
    if(selectionSize() != 1)
        return;

    const CurveKeyRef ref=getSelection().front();
    bool changed=false;
    const size_t to=moveKey(ref.curve, ref.key, m_curves[ref.curve].curve->key(ref.key).time, value, changed);

    if(changed)
    {
        syncFields();
        fireChanged(ref.curve, to);
    }
}

void CurveEditor::syncFields()
{
    const bool one=(selectionSize() == 1);

    m_syncing=true;
    if(one)
    {
        const CurveKeyRef ref=getSelection().front();
        const Curve::Key &key=m_curves[ref.curve].curve->key(ref.key);

        m_timeField->setNumber(key.time, false);
        m_valueField->setNumber(key.value, false);
    }
    m_timeField->asValueEditor()->setMixed(!one);
    m_valueField->asValueEditor()->setMixed(!one);
    m_timeField->setDisabled(!one || isDisabled());
    m_valueField->setDisabled(!one || isDisabled());
    m_syncing=false;
}

void CurveEditor::onTimeFieldChanged(event::Info /*info*/)
{
    const uint64_t before=m_changeCount;

    if(!m_syncing)
        setSelectedTime(m_timeField->getNumber());
    if(m_changeCount != before)
        m_fieldChanged=true;
}

void CurveEditor::onValueFieldChanged(event::Info /*info*/)
{
    const uint64_t before=m_changeCount;

    if(!m_syncing)
        setSelectedValue(m_valueField->getNumber());
    if(m_changeCount != before)
        m_fieldChanged=true;
}

//------------------------------------------------------------------------------
// Gestures
//------------------------------------------------------------------------------

PointF CurveEditor::plotPoint(const Point &canvasPoint) const
{
    return m_plot->canvasPosToLocalF(PointF(canvasPoint));
}

InputCapture *CurveEditor::startPan(int button)
{
    const bool pans=(button == 1) || (button == 2) || ((button == 0) && input::isKeyDown(keys::Space));
    Canvas *canvas=getCanvas();

    if(!pans || !canvas || isDisabled() || m_pan->replaying() || m_pan->active()
        || (m_gesture != Gesture::None))
        return nullptr;

    m_pan->start(canvas, button);
    return m_pan.get();
}

bool CurveEditor::panning() const
{
    return m_pan->panning();
}

void CurveEditor::pressAt(const Point &canvasPoint)
{
    ++m_modelSerial;
    if(isDisabled())
        return;
    endGesture();

    const PointF at=plotPoint(canvasPoint);
    const bool ctrl=input::isControlDown();
    const bool shift=input::isShiftDown();
    CurveKeyRef ref;
    bool out=false;

    // in the curve's units, so a zoom mid-gesture keeps the press where it was
    m_pressAt=localToCurve(at);
    m_mouse=at;
    m_moved=false;
    m_snapshot=snapshotSelection();

    // read-only, a press selects (and a marquee) but drags no key or handle
    if(takesEdits() && handleAt(at, ref, out))
    {
        const Curve::Key &key=m_curves[ref.curve].curve->key(ref.key);

        m_gesture=Gesture::Tangent;
        m_tangentKey=ref;
        m_tangentOut=out;
        m_tangentIn=key.inTangent;
        m_tangentOutStart=key.outTangent;
        gweni::MouseFocus=m_plot;
        return;
    }

    if(keyAt(at, ref))
    {
        const bool was=isSelected(ref.curve, ref.key);

        m_pressedKey=ref;
        m_pressedSelected=was && !ctrl && !shift;
        if(ctrl)
            select(ref.curve, ref.key, !was);
        else if(shift || was)
            select(ref.curve, ref.key, true);
        else
            setSelection({ref});
        if(snapshotSelection() != m_snapshot)
        {
            const uint64_t serial=m_modelSerial;
            const uint64_t selectionSerial=m_selectionSerial;
            fireSelectionChanged();
            if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
                return;
            // the release fires again only for a change it makes itself
            m_snapshot=snapshotSelection();
        }
        // a key Ctrl takes off is not dragged
        if(!isSelected(ref.curve, ref.key) || !takesEdits())
            return;

        m_gesture=Gesture::Keys;
        m_dragged.clear();
        for(const CurveKeyRef &selected : getSelection())
        {
            const Curve::Key &key=m_curves[selected.curve].curve->key(selected.key);

            m_dragged.push_back(DraggedKey{selected, key.time, key.value});
        }
        m_dragDt=0.0;
        gweni::MouseFocus=m_plot;
        return;
    }

    m_gesture=Gesture::Marquee;
    m_additive=ctrl || shift;
    gweni::MouseFocus=m_plot;
}

void CurveEditor::dragTo(const Point &canvasPoint)
{
    // a plot the mouse was taken from drags nothing more
    if(gweni::MouseFocus != m_plot)
    {
        endGesture();
        return;
    }

    m_mouse=plotPoint(canvasPoint);

    switch(m_gesture)
    {
    case Gesture::None:
        return;
    case Gesture::Marquee:
        if(!m_moved && (std::fabs(m_mouse.x-pressPoint().x) < PanThreshold)
            && (std::fabs(m_mouse.y-pressPoint().y) < PanThreshold))
            return;
        m_moved=true;
        updateMarquee();
        return;
    case Gesture::Keys:
    {
        const PointF press=pressPoint();
        float dx=m_mouse.x-press.x;
        float dy=m_mouse.y-press.y;
        bool lockX=false;
        bool lockY=false;

        // Shift keeps to the axis the mouse moved most along
        if(input::isShiftDown())
        {
            if(std::fabs(dx) >= std::fabs(dy))
            {
                dy=0.0f;
                lockY=true;
            }
            else
            {
                dx=0.0f;
                lockX=true;
            }
        }
        double dt=double(dx)/scaleX();
        double dv=-double(dy)/scaleY();
        bool guide=false;
        Dim guideDim=Dim::X;
        double guideValue=0.0;

        if(m_snapping && !input::isKeyDown(keys::Alt) && (dx != 0.0f || dy != 0.0f || m_moved || m_snapGuide))
        {
            // The pressed key anchors the group, regardless of its rank in
            // the selection or an earlier move having reordered the keys.
            const auto pressed=std::find_if(m_dragged.begin(), m_dragged.end(),
                [&](const DraggedKey &key) { return key.ref == m_pressedKey; });

            if(pressed != m_dragged.end())
            {
                const double rawTime=pressed->time+dt;
                const double rawValue=pressed->value+dv;
                double time=rawTime, value=rawValue;
                const bool timeSnap=!lockX && snapAxis(rawTime, Dim::X, time);
                const bool valueSnap=!lockY && snapAxis(rawValue, Dim::Y, value);

                if(timeSnap)
                    dt=time-pressed->time;
                if(valueSnap)
                    dv=value-pressed->value;
                guide=timeSnap || valueSnap;
                // Hold a guide whose target still holds. Picking the nearer
                // axis again on every move would rewrite the guide while
                // both snapped coordinates stayed exactly where they were.
                const bool held=m_snapGuide && ((m_snapDim == Dim::X && timeSnap && m_snapValue == time)
                    || (m_snapDim == Dim::Y && valueSnap && m_snapValue == value));
                const bool timeGuide=held?(m_snapDim == Dim::X):(timeSnap && (!valueSnap
                    || std::abs(time-rawTime)*scaleX() <= std::abs(value-rawValue)*scaleY()));

                guideDim=timeGuide?Dim::X:Dim::Y;
                guideValue=timeGuide?time:value;
            }
        }
        // Before the edit: a handler that ends the gesture clears the guide
        // with it, and no code after that handler can bring the guide back.
        setSnapGuide(guide, guideDim, guideValue);

        const uint64_t before=m_changeCount;

        // the drag's first motion begins its edit
        m_edits.begin(m_plot);
        applyDrag(dt, dv);
        if((m_changeCount != before) && m_edits.isEditing())
            m_edits.update(m_plot);
        return;
    }
    case Gesture::Tangent:
    {
        Curve *c=m_curves[m_tangentKey.curve].curve;
        const Curve::Key &key=c->key(m_tangentKey.key);
        const PointF at=curveToLocal(CurvePoint{key.time, key.value});
        // the handle stays on its side of the key: straight up is steep
        const float dx=m_tangentOut?std::max(m_mouse.x-at.x, 0.5f):std::min(m_mouse.x-at.x, -0.5f);
        const double slope=(-double(m_mouse.y-at.y)/scaleY())/(double(dx)/scaleX());
        const uint64_t before=m_changeCount;

        m_edits.begin(m_plot);
        setTangent(m_tangentKey, m_tangentOut, slope);
        if((m_changeCount != before) && m_edits.isEditing())
            m_edits.update(m_plot);
        return;
    }
    }
}

void CurveEditor::setTangent(const CurveKeyRef &ref, bool out, double slope)
{
    Curve *c=m_curves[ref.curve].curve;
    const Curve::Key before=c->key(ref.key);

    if(out)
        c->setOutTangent(ref.key, slope);
    else
        c->setInTangent(ref.key, slope);
    if(c->key(ref.key) == before)
        return;

    CurveEditorEdit spans;

    spans.kind=CurveEditorEdit::Kind::Spans;
    spans.first=c->lastChange().first;
    spans.removed=c->lastChange().removed;
    spans.inserted=c->lastChange().inserted;
    logEdit(ref.curve, spans);
    // its handles moved
    logLook(ref.curve, ref.key);
    m_moved=true;
    fireChanged(ref.curve, ref.key);
}

// Every dragged key to where it was at the press plus (dt, dv), the keys
// moving the way the drag's step goes first, so a key never passes one of
// its own selection.
void CurveEditor::applyDrag(double dt, double dv)
{
    std::vector<CurveKeyRef> refs;

    for(const DraggedKey &dragged : m_dragged)
        refs.push_back(dragged.ref);

    std::vector<size_t> order(refs.size());

    for(size_t i=0; i < order.size(); ++i)
        order[i]=i;
    sortForMotion(order, refs, dt > m_dragDt);
    m_dragDt=dt;

    bool any=false;
    const uint64_t serial=m_modelSerial;

    for(size_t i : order)
    {
        // read now: a move before it may have renumbered it
        const DraggedKey dragged=m_dragged[i];
        bool changed=false;
        const size_t to=moveKey(dragged.ref.curve, dragged.ref.key, dragged.time+dt, dragged.value+dv, changed);

        if(changed)
        {
            any=true;
            fireChanged(dragged.ref.curve, to);
        }
        if((m_modelSerial != serial) || (m_gesture != Gesture::Keys))
            break;
    }
    if(any)
    {
        m_moved=true;
        syncFields();
    }
}

PointF CurveEditor::pressPoint() const
{
    return curveToLocal(m_pressAt);
}

void CurveEditor::updateMarquee()
{
    const PointF press=pressPoint();
    const PointF min(std::min(press.x, m_mouse.x), std::min(press.y, m_mouse.y));
    const PointF max(std::max(press.x, m_mouse.x), std::max(press.y, m_mouse.y));
    std::vector<std::vector<size_t>> found;

    keysIn(min, max, found);
    for(size_t curve=0; curve < m_curves.size(); ++curve)
    {
        if(m_additive && (curve < m_snapshot.size()))
            found[curve].insert(found[curve].end(), m_snapshot[curve].begin(), m_snapshot[curve].end());
        setCurveSelection(curve, std::move(found[curve]));
    }
    syncFields();
    // the marquee itself is drawn again
    m_plot->addStateChange(StateChange_Background);
}

Rect CurveEditor::getMarqueeRect() const
{
    if((m_gesture != Gesture::Marquee) || !m_moved)
        return Rect();

    const PointF press=pressPoint();
    const int x0=int(std::floor(std::min(press.x, m_mouse.x)));
    const int y0=int(std::floor(std::min(press.y, m_mouse.y)));
    const int x1=int(std::ceil(std::max(press.x, m_mouse.x)));
    const int y1=int(std::ceil(std::max(press.y, m_mouse.y)));

    return Rect(x0, y0, x1-x0, y1-y0);
}

void CurveEditor::release()
{
    const Gesture gesture=m_gesture;
    const bool moved=m_moved;

    finishGesture();

    switch(gesture)
    {
    case Gesture::Marquee:
        // a click on empty space
        if(!moved && !m_additive)
            clearSelection();
        break;
    case Gesture::Keys:
        // a plain click on a key of a selection makes it the selection
        if(!moved && m_pressedSelected)
            setSelection({m_pressedKey});
        break;
    default:
        break;
    }
    if((gesture != Gesture::None) && (snapshotSelection() != m_snapshot))
        fireSelectionChanged();
}

bool CurveEditor::cancelGesture()
{
    switch(m_gesture)
    {
    case Gesture::None:
        return false;
    case Gesture::Marquee:
        restoreSelection(m_snapshot);
        break;
    case Gesture::Keys:
        applyDrag(0.0, 0.0);
        break;
    case Gesture::Tangent:
    {
        // a joined key's tangents were one: the in tangent sets both
        Curve *c=m_curves[m_tangentKey.curve].curve;

        if(c->key(m_tangentKey.key).broken)
            setTangent(m_tangentKey, m_tangentOut, m_tangentOut?m_tangentOutStart:m_tangentIn);
        else
            setTangent(m_tangentKey, false, m_tangentIn);
        break;
    }
    }

    // the keys are back: the drag's edit is cancelled
    if(m_edits.editPart() == m_plot)
        m_edits.cancel();
    // the release that comes next ends nothing more
    finishGesture();
    m_snapshot=snapshotSelection();
    return true;
}

void CurveEditor::endGesture()
{
    // A marquee ended by anything but its release (the app's curveChanged(),
    // a disable, a hide, the mouse taken) gives the selection back as Escape
    // does: the user's action did not finish, so it changed nothing and
    // fires nothing.
    if((m_gesture == Gesture::Marquee) && m_moved)
        restoreSelection(m_snapshot);
    finishGesture();
}

void CurveEditor::finishGesture()
{
    const bool marquee=(m_gesture == Gesture::Marquee) && m_moved;

    setSnapGuide(false);
    m_gesture=Gesture::None;
    m_dragged.clear();
    if(gweni::MouseFocus == m_plot)
        gweni::MouseFocus=nullptr;
    // a drag ended (its release, the app's curveChanged(), a disable, a hide)
    // keeps what it did
    if(m_edits.editPart() == m_plot)
        m_edits.commit();
    if(marquee)
        m_plot->addStateChange(StateChange_Background);
}

void CurveEditor::doubleClickAt(const Point &canvasPoint)
{
    if(!takesEdits())
        return;

    const PointF at=plotPoint(canvasPoint);
    CurveKeyRef ref;
    bool out=false;
    size_t curve=0;

    // on a key or a handle it is a press; near a curve it adds a key there
    if(!handleAt(at, ref, out) && !keyAt(at, ref) && curveAt(at, curve))
    {
        endGesture();
        userEdit([&]() { addKeyAt(curve, localToCurve(at).x); });
        return;
    }
    pressAt(canvasPoint);
}

Menu *CurveEditor::getKeyMenu() const
{
    return gweni_cast<Menu>(getControlById(m_menuId));
}

void CurveEditor::rightPressAt(const Point &canvasPoint)
{
    ++m_modelSerial;
    CurveKeyRef ref;

    if(!takesEdits() || (m_gesture != Gesture::None) || !keyAt(plotPoint(canvasPoint), ref))
    {
        m_plot->setContextMenu(nullptr);
        return;
    }

    // a right-click on a key not selected makes it the selection (Unity)
    if(!isSelected(ref.curve, ref.key))
    {
        setSelection({ref});
        const uint64_t serial=m_modelSerial;
        const uint64_t selectionSerial=m_selectionSerial;
        fireSelectionChanged();
        if((m_modelSerial != serial) || (m_selectionSerial != selectionSerial))
        {
            m_plot->setContextMenu(nullptr);
            return;
        }
    }

    Menu *menu=getKeyMenu();

    if(!menu)
    {
        Canvas *canvas=getCanvas();

        if(!canvas)
            return;

        menu=canvas->newChild<Menu>();
        menu->setHidden(true);
        m_menuId=menu->getControlId();

        const char *names[]={"Smooth", "Linear", "Constant", "Free"};
        const Curve::TangentMode modes[]={Curve::TangentMode::Smooth, Curve::TangentMode::Linear,
            Curve::TangentMode::Constant, Curve::TangentMode::Free};

        for(int i=0; i < 4; ++i)
        {
            MenuItem *item=menu->addItem(names[i]);

            item->setName(names[i]);
            item->onMenuItemSelected.add(this, &CurveEditor::onMenuMode, event::Packet(int(modes[i])));
        }
        menu->addDivider();

        MenuItem *broken=menu->addItem("Broken");

        broken->setCheckable(true);
        broken->onMenuItemSelected.add(this, &CurveEditor::onMenuBroken);
        m_brokenItemId=broken->getControlId();
        menu->addDivider();
        menu->addItem("Delete")->onMenuItemSelected.add(this, &CurveEditor::onMenuDelete);
    }

    // Broken shows the clicked key's
    if(MenuItem *broken=gweni_cast<MenuItem>(getControlById(m_brokenItemId)))
    {
        m_syncing=true;
        broken->setChecked(m_curves[ref.curve].curve->key(ref.key).broken);
        m_syncing=false;
    }
    m_plot->setContextMenu(menu);
}

void CurveEditor::onMenuMode(event::Info info)
{
    if(!takesEdits())
        return;
    if(info.packet && info.packet->isInt())
        userEdit([&]() { setSelectionMode(Curve::TangentMode(info.packet->get<int>())); });
}

// The checkable item has toggled itself by now: its check is the new state.
void CurveEditor::onMenuBroken(event::Info info)
{
    MenuItem *item=gweni_cast<MenuItem>(info.controlCaller);

    if(item && takesEdits())
        userEdit([&]() { setSelectionBroken(item->isChecked()); });
}

void CurveEditor::onMenuDelete(event::Info /*info*/)
{
    // deleteSelection() refuses a disabled or read-only editor itself
    userEdit([&]() { deleteSelection(); });
}

void CurveEditor::wheel(int delta, bool horizontal)
{
    wheelAt(delta, horizontal, input::getMousePosition(), input::isControlDown(), input::isShiftDown());
}

void CurveEditor::wheelAt(int delta, bool horizontal, const Point &mouse, bool ctrl, bool shift)
{
    if(isDisabled())
        return;

    const double factor=std::pow(WheelStep, delta/60.0);
    const PointF at=plotPoint(mouse);

    // Shift+wheel (Dim::X from the canvas): the value axis alone; a real
    // horizontal wheel nothing
    if(horizontal && !shift)
        return;
    // During a capture the canvas has not turned Shift+wheel into Dim::X.
    if(shift)
        zoomAt(1.0, factor, at);
    else if(ctrl)
        zoomAt(factor, 1.0, at);
    else
        zoomAt(factor, factor, at);
    // a gesture under way goes on from the view it now has: dragged keys stay
    // under the cursor and a marquee keeps its press on the same point
    if((m_gesture != Gesture::None) && (gweni::MouseFocus == m_plot))
        dragTo(mouse);
}

bool CurveEditor::draggingKeys() const
{
    return (m_gesture == Gesture::Keys) && (gweni::MouseFocus == m_plot);
}

bool CurveEditor::draggingTangent() const
{
    return (m_gesture == Gesture::Tangent) && (gweni::MouseFocus == m_plot);
}

bool CurveEditor::marqueeActive() const
{
    return (m_gesture == Gesture::Marquee) && (gweni::MouseFocus == m_plot);
}

//------------------------------------------------------------------------------
// Base
//------------------------------------------------------------------------------

bool CurveEditor::takesEdits()
{
    return !isDisabled() && !m_edits.isReadOnly();
}

// Read-only, the plot still zooms, pans, selects (a click, a marquee) and
// copies, but drags, adds, nudges and deletes no key and opens no key menu;
// the footer fields take no edit. A key or handle drag in progress keeps
// what it did.
void CurveEditor::readOnlyChanged()
{
    const bool readOnly=m_edits.isReadOnly();

    if(readOnly)
    {
        if((m_gesture == Gesture::Keys) || (m_gesture == Gesture::Tangent))
            finishGesture();
        m_plot->setContextMenu(nullptr);
    }
    m_timeField->asValueEditor()->setReadOnly(readOnly);
    m_valueField->asValueEditor()->setReadOnly(readOnly);
}

void CurveEditor::setDisabled(bool active)
{
    if(active == isDisabled())
        return;

    if(active)
    {
        ++m_modelSerial;
        endGesture();
        m_pan->end();
        clearHover();
        // the key menu's owner is the plot, which stays enabled: taking it from
        // the plot closes it, or its items would edit a disabled editor
        m_plot->setContextMenu(nullptr);
    }
    ParentClass::setDisabled(active);
    m_plot->setKeyboardInputEnabled(!active);
    m_plot->setTabable(!active);
    if(active && m_plot->isFocussed())
        m_plot->unfocus();
    syncFields();
    for(size_t curve=0; curve < m_curves.size(); ++curve)
        logAll(curve);
}

void CurveEditor::onVisibleChanged()
{
    // attached to a hidden parent, it is told before its constructor has made
    // its parts: there is no gesture to end then
    if(visible() || !m_pan || !m_plot)
        return;

    endGesture();
    m_pan->end();
}

// The plot over the footer row, which holds the time field and the value
// field; an axis at a time, before the pass arranges the children.
void CurveEditor::arrange(skin::Base *skin, Dim dim)
{
    const Padding &padding=getPadding();
    const int row=std::max(m_timeField->getHeight(), m_valueField->getHeight());

    if(dim == Dim::X)
    {
        const int width=std::max(0, getWidth()-padding.left-padding.right);

        placeChild(m_plot, padding.left, m_plot->getY(), width, m_plot->getHeight());
        placeChild(m_timeField, padding.left, m_timeField->getY(), FieldWidth, m_timeField->getHeight());
        placeChild(m_valueField, padding.left+FieldWidth+Gap, m_valueField->getY(), FieldWidth,
            m_valueField->getHeight());
    }
    else
    {
        const int height=std::max(0, getHeight()-padding.top-padding.bottom-row-Gap);
        const int rowY=padding.top+height+Gap;

        placeChild(m_plot, m_plot->getX(), padding.top, m_plot->getWidth(), height);
        placeChild(m_timeField, m_timeField->getX(), rowY, m_timeField->getWidth(), m_timeField->getHeight());
        placeChild(m_valueField, m_valueField->getX(), rowY, m_valueField->getWidth(),
            m_valueField->getHeight());
    }

    ParentClass::arrange(skin, dim);
}

}//namespace controls
}//namespace gweni
