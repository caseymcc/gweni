/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_terminal_example_h_
#define _gweni_terminal_example_h_

#include <gweni/controls/terminal.h>

#include <functional>
#include <string>
#include <vector>

namespace gweni
{
namespace controls
{
class Label;
class SegmentedButtons;
}

//! A Terminal (controls::Terminal) playing a session written from code on the
//! canvas's clock, so a run on a stepped clock shows the same frames every
//! time and one on a frozen clock its first: a coloured shell session (a
//! listing, a git log, a test run whose progress line is redrawn in place, a
//! link), a full-screen panel drawn with box characters on the alternate
//! screen and updated in place, and a Claude-Code-like transcript (its
//! welcome box, tool calls under ⏺ with ⎿ results, a diff) whose live region,
//! a spinner line above an input box, is redrawn ten times a second until it
//! is replaced. Above it a palette picker and a Replay button; a click on a
//! link opens it (platform::openUrl()) and names it in the bar. The script
//! waits while the demo is hidden.
class TerminalDemo: public controls::Base
{
public:
    GWENI_CONTROL(TerminalDemo, controls::Base);

public:
    controls::Terminal *terminal() const { return m_terminal; }

    //! The script: each step's time from the start in seconds, and what it
    //! writes, from the grid's rows and columns at the time it is due.
    struct Step
    {
        double at;
        std::function<std::string(int rows, int cols)> write;
    };
    static const std::vector<Step> &script();
    //! When the last step is due
    static double scriptLength();

    //! Plays the script from its start, the terminal reset.
    void replay();
    //! Stops the script (a program's output takes the terminal, as
    //! ControlTest's --terminal-cmd does), the terminal reset.
    void stopScript();
    bool isPlaying() const { return m_playing; }

    //! Writes the steps due by the canvas clock: the script's animation.
    void play();
    //! The clock time the next step is due, +infinity with none left
    double nextStepTime() const;

    //! The palettes the picker offers, by index ("Theme" is the skin's own)
    static controls::TerminalPalette palette(int index);

    void onVisibleChanged() override;

private:
    void onPalette(event::Info info);
    void onReplay(event::Info info);
    void onLink(event::Info info);

    controls::Terminal *m_terminal=nullptr;
    controls::SegmentedButtons *m_palettes=nullptr;
    controls::Label *m_status=nullptr;
    //! The clock time the script started, moved on by the time hidden; when
    //! the demo was hidden; whether the script is playing
    double m_start=0.0;
    double m_hiddenAt=0.0;
    bool m_hidden=false;
    bool m_playing=false;
    //! whether the script has started: the terminal had its grid
    bool m_started=false;
    size_t m_next=0;
};

}//namespace gweni

#endif//_gweni_terminal_example_h_
