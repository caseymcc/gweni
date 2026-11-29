#include "demo/window.h"
#include <gweni/controls/layout/layout.h>
#include <gweni/controls/canvas.h>
#include "gweni/controls/button.h"
#include "gweni/controls/windowControl.h"

#include <algorithm>
#include <random>

namespace gweni
{

namespace
{
//the process-wide rand() is never seeded, so these windows would land in the same
//place only by accident; a capture of this demo has to be repeatable
std::mt19937 g_rng(1337u);

int pick(int range)
{
    return static_cast<int>(g_rng()%static_cast<unsigned>(range));
}
}//namespace

GWENI_CONTROL_CONSTRUCTOR(WindowDemo)
{
    // Docked, so it fills the shell's page: its normal windows are its own
    // children, placed inside it, so they show only with its page and go with
    // it. The buttons are a column of their own, so its layout is theirs and
    // never takes a window as one of its items.
    setDock(DockPosition::Center);

    controls::Base *buttons=newChild<controls::Base>();

    buttons->setDock(DockPosition::Left);
    buttons->setLayout(new controls::VerticalLayout());
    {
        controls::Button *button=buttons->newChild<controls::Button>();
        button->setText("Normal Window");
        button->onPressCaller.add(this, &ThisClass::openWindow);
    }
    {
        controls::Button *button=buttons->newChild<controls::Button>();
        button->setText("Modal Window");
        button->onPressCaller.add(this, &ThisClass::openModalWindow);
    }
    m_windowCount=1;
}

void WindowDemo::openWindow(event::Info info)
{
    controls::WindowControl *window=newChild<controls::WindowControl>();
    const int width=200 + pick(100);
    const int height=200 + pick(100);

    window->setTitle(format("Window %i", m_windowCount));
    window->setSize(width, height);
    // anywhere inside the demo that holds it whole
    window->setPos(pick(std::max(getWidth()-width, 1)), pick(std::max(getHeight()-height, 1)));
    window->setDeleteOnClose(true);
    m_windowCount++;
}

// The modal window is the canvas's: the modal stack takes canvas children,
// and it blocks the whole shell while it is open, then deletes itself.
void WindowDemo::openModalWindow(event::Info info)
{
    controls::WindowControl *window=getCanvas()->newChild<controls::WindowControl>();
    window->setTitle(format("Window %i", m_windowCount));
    window->setSize(200 + pick(100), 200 + pick(100));
    window->makeModal();
    window->setAlignment(Alignment::Center);
    window->setDeleteOnClose(true);
    m_windowCount++;
}

}//namespace gweni
