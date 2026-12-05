/*
 *  Gweni - ControlTest's --terminal-cmd (terminalPty.h).
 *
 *  See license in Gweni.h
 */
#include "terminalPty.h"

#include <gweni/controls/canvas.h>
#include <gweni/postQueue.h>

#include <chrono>
#include <iostream>

#if GWENI_EXAMPLE_PTY
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <pty.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace gweni
{

#if GWENI_EXAMPLE_PTY

TerminalPty::~TerminalPty()
{
    m_stop=true;
    if(m_child > 0 && !m_done)
        kill(m_child, SIGHUP);
    if(m_reader.joinable())
        m_reader.join();
    if(m_child > 0 && m_status.load() < 0)
    {
        // it outlived the hang-up
        kill(m_child, SIGKILL);
        waitpid(m_child, nullptr, 0);
    }
    if(m_master >= 0)
        close(m_master);
}

bool TerminalPty::start(controls::Terminal *terminal, const std::string &command)
{
    controls::Canvas *canvas=terminal->getCanvas();

    if(!canvas)
    {
        std::cerr<<"ControlTest: --terminal-cmd: the terminal is on no canvas\n";
        return false;
    }

    struct winsize size{};

    size.ws_row=static_cast<unsigned short>(terminal->getGridRows() > 0?terminal->getGridRows():24);
    size.ws_col=static_cast<unsigned short>(terminal->getGridCols() > 0?terminal->getGridCols():80);
    // the emulator at the pty's size until the grid says otherwise
    terminal->reset(size.ws_row, size.ws_col);

    int master=-1;
    const pid_t child=forkpty(&master, nullptr, nullptr, &size);

    if(child < 0)
    {
        std::cerr<<"ControlTest: --terminal-cmd: forkpty failed: "<<std::strerror(errno)<<"\n";
        return false;
    }
    if(child == 0)
    {
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        execl("/bin/sh", "sh", "-c", command.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }

    m_master=master;
    m_child=child;
    terminal->onInput.add(this, &TerminalPty::onInput);
    terminal->onResize.add(this, &TerminalPty::onResize);
    m_reader=std::thread(&TerminalPty::readLoop, this, canvas->postHandle(), terminal->getControlId());
    return true;
}

void TerminalPty::readLoop(std::shared_ptr<PostQueue> queue, size_t terminalId)
{
    auto feed=[&queue, terminalId](std::string bytes)
        {
            queue->post([terminalId, bytes=std::move(bytes)]()
                {
                    auto *terminal=gweni_cast<controls::Terminal>(controls::Base::getControlById(terminalId));

                    if(terminal)
                        terminal->feed(bytes);
                });
        };
    char buffer[16384];

    while(!m_stop)
    {
        pollfd fd{m_master, POLLIN, 0};
        const int ready=poll(&fd, 1, 100);

        if(ready < 0 && errno == EINTR)
            continue;
        if(ready <= 0)
            continue;

        const ssize_t got=read(m_master, buffer, sizeof(buffer));

        if(got < 0 && errno == EINTR)
            continue;
        // EIO once the program and everything it started have closed the pty
        if(got <= 0)
            break;
        feed(std::string(buffer, static_cast<size_t>(got)));
        m_lastRead=std::chrono::steady_clock::now().time_since_epoch().count();
    }

    // its end, unless it is being hung up
    int status=0;

    while(!m_stop)
    {
        const pid_t reaped=waitpid(m_child, &status, WNOHANG);

        if(reaped == m_child)
        {
            const int code=WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);

            m_status=code;
            feed("\r\n\x1b[2m[process exited with status "+std::to_string(code)+"]\x1b[0m\r\n");
            break;
        }
        if(reaped < 0)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    m_done=true;
}

bool TerminalPty::waitForExit(double seconds)
{
    const auto until=std::chrono::steady_clock::now()+std::chrono::duration<double>(seconds);

    while(!m_done)
    {
        if(std::chrono::steady_clock::now() >= until)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return m_status.load() >= 0;
}

bool TerminalPty::waitQuiet(double quiet, double seconds)
{
    using Clock=std::chrono::steady_clock;
    const auto until=Clock::now()+std::chrono::duration<double>(seconds);
    const auto still=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(quiet));

    // from now: what the last step sent has its quiet time to be answered in
    m_lastRead=Clock::now().time_since_epoch().count();
    while(!m_done)
    {
        const Clock::time_point now=Clock::now();

        if(now-Clock::time_point(Clock::duration(m_lastRead.load())) >= still)
            return true;
        if(now >= until)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return true;
}

void TerminalPty::onInput(event::Info info)
{
    const std::string &bytes=info.string;
    size_t written=0;

    while(written < bytes.size())
    {
        const ssize_t n=write(m_master, bytes.data()+written, bytes.size()-written);

        if(n < 0)
        {
            if(errno == EINTR)
                continue;
            // the program has gone: its input goes nowhere
            return;
        }
        written+=static_cast<size_t>(n);
    }
}

void TerminalPty::onResize(event::Info info)
{
    setWindowSize(info.point.y, info.point.x);
}

void TerminalPty::setWindowSize(int rows, int cols)
{
    struct winsize size{};

    size.ws_row=static_cast<unsigned short>(rows);
    size.ws_col=static_cast<unsigned short>(cols);
    ioctl(m_master, TIOCSWINSZ, &size);
}

#else

TerminalPty::~TerminalPty()
{}

bool TerminalPty::start(controls::Terminal *, const std::string &)
{
    std::cerr<<"ControlTest: --terminal-cmd needs a POSIX pty, which this platform has not\n";
    return false;
}

bool TerminalPty::waitForExit(double)
{
    return false;
}

bool TerminalPty::waitQuiet(double, double)
{
    return false;
}

void TerminalPty::onInput(event::Info)
{}

void TerminalPty::onResize(event::Info)
{}

void TerminalPty::readLoop(std::shared_ptr<PostQueue>, size_t)
{}

void TerminalPty::setWindowSize(int, int)
{}

#endif

}//namespace gweni
