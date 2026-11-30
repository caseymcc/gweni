/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::loadFileToString (gweni/utils/filesystem.h) gives a file's bytes
 *  exactly as they are, read in binary to the end: a file with CRLF line
 *  endings and a NUL byte comes back byte for byte, a FIFO (which has no size
 *  for a read to be sized by) is read to its end, and a file it cannot open
 *  gives "". The CRLF case cannot fail on glibc, whose "r" is "rb"; it records
 *  the requirement for a CRT whose text mode turns CRLF into LF.
 */
#include "fifoWriter.h"

#include <gweni/utils/filesystem.h>

#include <doctest/doctest.h>

#include <fstream>
#include <string>

#include <unistd.h>

namespace
{

//! A fresh directory under the temp dir, removed again on destruction.
struct ScratchDir
{
    ScratchDir():
        path(fs::temp_directory_path()/("gweni_loadFileToString_"+std::to_string(getpid())))
    {
        fs::remove_all(path);
        fs::create_directories(path);
    }

    ~ScratchDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }

    fs::path path;
};

}//namespace

TEST_CASE("loadFileToString gives \"\" for a file it cannot open")
{
    ScratchDir dir;
    std::string path=(dir.path/"missing.txt").string();

    CHECK(gweni::loadFileToString(path) == "");
}

TEST_CASE("loadFileToString gives CRLF line endings and a NUL byte back byte for byte")
{
    ScratchDir dir;
    std::string path=(dir.path/"crlf.txt").string();
    const std::string bytes("line one\r\nline\0two\r\n\r\nend", 25);

    {
        std::ofstream file(path, std::ios::binary);

        file.write(bytes.data(), std::streamsize(bytes.size()));
    }

    const std::string text=gweni::loadFileToString(path);

    CHECK(text.size() == bytes.size());
    CHECK(text == bytes);
}

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
TEST_CASE("loadFileToString reads a FIFO to its end")
{
    ScratchDir dir;
    std::string path=(dir.path/"fifo").string();
    const std::string bytes="served\r\nthrough a FIFO\n";
    std::string text;

    {
        test::FifoWriter writer(path, bytes);

        REQUIRE(writer.made);
        text=gweni::loadFileToString(path);
    }

    CHECK(text == bytes);
}
#endif
