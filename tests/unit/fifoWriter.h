/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  test::FifoWriter makes a FIFO and writes a text into it from a thread, for
 *  a reader that must read a file to its end rather than size it first (a
 *  FIFO has no size: fseek fails on it and ftell gives -1). The writer cannot
 *  hang a test: it opens the FIFO non-blocking, retrying until a reader has
 *  it open or its deadline passes, writes with SIGPIPE ignored (a reader may
 *  close early) and is joined in the destructor. The text must stay under the
 *  pipe's 64 KiB, so a reader that reads nothing leaves no writer blocked.
 *  Not on Windows, nor on the web, whose MEMFS makes no FIFO (and whose
 *  build has no threads).
 */
#ifndef _gweni_tests_unit_fifoWriter_h_
#define _gweni_tests_unit_fifoWriter_h_

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)

#include <chrono>
#include <csignal>
#include <string>
#include <thread>

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace test
{

struct FifoWriter
{
    //! Makes the FIFO \p path and starts writing \p text into it.
    FifoWriter(const std::string &path, const std::string &text)
    {
        made=(mkfifo(path.c_str(), 0600) == 0);
        oldPipe=std::signal(SIGPIPE, SIG_IGN);
        if(made)
            thread=std::thread([this, path, text]{ run(path, text); });
    }

    ~FifoWriter()
    {
        if(thread.joinable())
            thread.join();
        std::signal(SIGPIPE, oldPipe);
    }

    void run(const std::string &path, const std::string &text)
    {
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        int fd=-1;

        // ENXIO until a reader has the FIFO open (one blocked in open counts)
        while(std::chrono::steady_clock::now() < deadline)
        {
            fd=open(path.c_str(), O_WRONLY|O_NONBLOCK);
            if(fd >= 0 || errno != ENXIO)
                break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(fd < 0)
            return;
        opened=true;

        // blocking from here: the text fits the pipe, and a closed reader is EPIPE
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL)&~O_NONBLOCK);

        size_t done=0;

        while(done < text.size())
        {
            const ssize_t n=write(fd, text.data()+done, text.size()-done);

            if(n <= 0)
                break;
            done+=size_t(n);
        }
        written=done;
        close(fd);
    }

    bool made=false;
    bool opened=false;
    size_t written=0;
    void (*oldPipe)(int)=SIG_DFL;
    std::thread thread;
};

}//namespace test

#endif//!_WIN32 && !__EMSCRIPTEN__

#endif//_gweni_tests_unit_fifoWriter_h_
