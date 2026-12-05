/*
 *  Gweni - ControlTest's --terminal-cmd: a program run in a pseudo-terminal
 *  (POSIX forkpty) whose output a controls::Terminal shows and to which its
 *  input goes. In the examples only: the library has no pty.
 *
 *  See license in Gweni.h
 */
#ifndef _gweni_example_terminalPty_h_
#define _gweni_example_terminalPty_h_

#include <gweni/controls/terminal.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#define GWENI_EXAMPLE_PTY 1
#else
#define GWENI_EXAMPLE_PTY 0
#endif

namespace gweni
{

//! A program in a pty, wired to a Terminal: a reader thread posts what the
//! program writes to the terminal's canvas (Canvas::postHandle()), where it is
//! fed in the next update; the terminal's onInput is written to the program
//! and its onResize sets the pty's window size (TIOCSWINSZ, which signals the
//! program SIGWINCH). The program's end is fed as one line. Deleting it hangs
//! the program up (SIGHUP, then SIGKILL) and waits for the reader.
class TerminalPty: public event::Handler
{
public:
    TerminalPty()=default;
    TerminalPty(const TerminalPty &)=delete;
    TerminalPty &operator=(const TerminalPty &)=delete;
    ~TerminalPty();

    //! Runs `/bin/sh -c command` in a pty of the terminal's grid (80x24 before
    //! it has one), with TERM=xterm-256color; false, saying why on stderr, if
    //! the pty or the process cannot be made (or on a platform without one).
    bool start(controls::Terminal *terminal, const std::string &command);

    //! Waits up to \p seconds for the program to end and its last output to be
    //! posted; whether it did.
    bool waitForExit(double seconds);
    //! Waits until the program has written nothing for \p quiet seconds (or
    //! has ended), at most \p seconds; whether it went quiet.
    bool waitQuiet(double quiet, double seconds);
    //! The program's exit status (its signal plus 128 when one ended it), -1
    //! until it ends
    int exitStatus() const { return m_status.load(); }

private:
    void onInput(event::Info info);
    void onResize(event::Info info);
    void readLoop(std::shared_ptr<PostQueue> queue, size_t terminalId);
    void setWindowSize(int rows, int cols);

    std::atomic<int> m_status{-1};
#if GWENI_EXAMPLE_PTY
    int m_master=-1;
    int m_child=-1;
    std::thread m_reader;
    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_done{false};
    //! steady_clock's time of the last read, in its ticks
    std::atomic<long long> m_lastRead{0};
#endif
};

}//namespace gweni

#endif//_gweni_example_terminalPty_h_
