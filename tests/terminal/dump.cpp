/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni_terminal_dump, gweni's side of the xterm.js parity harness
 *  (tests/terminal/xtermParity.mjs, which writes @xterm/headless's side in
 *  the same form). It reads a stream file (tests/terminal/stream.mjs has the
 *  format), feeds its chunks to a gweni::terminal::Emulator and writes each
 *  checkpoint as one line of JSON: the size, the active buffer, the cursor,
 *  the title, the bell count, the modes, the replies since the last
 *  checkpoint, the scrollback line count and every line of the scrollback and
 *  the screen, each cell as [text, width, fg, bg, flags, link].
 *
 *    gweni_terminal_dump [--split N] <stream>   checkpoints, one JSON a line
 *    gweni_terminal_dump --width-table          text::cellCount's runs of
 *                                               codepoints whose width is not
 *                                               1, as [[first, last, width],...]
 *    gweni_terminal_dump --throughput S <stream>...
 *                                               parse throughput: each stream
 *                                               run again and again, with no
 *                                               checkpoint written, for at
 *                                               least S seconds, then one line
 *                                               of its MB/s (10^6 bytes of its
 *                                               chunks a second, its resizes and
 *                                               resets in the time)
 *
 *  --split N feeds every chunk N bytes at a time (1: a byte at a time), so a
 *  stream's grids can be held to its own grids in chunks. It runs natively
 *  and, in the web tree, through node.
 */

#include <gweni/terminal/emulator.h>
#include <gweni/text/cells.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{

using namespace gweni::terminal;

void jsonString(std::string &out, const std::string &value)
{
    out+='"';
    for(unsigned char c:value)
    {
        switch(c)
        {
        case '"': out+="\\\""; break;
        case '\\': out+="\\\\"; break;
        case '\n': out+="\\n"; break;
        case '\r': out+="\\r"; break;
        case '\t': out+="\\t"; break;
        default:
            if(c < 0x20 || c == 0x7f)
            {
                char buffer[8];

                std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                out+=buffer;
            }
            else
                out+=static_cast<char>(c);
        }
    }
    out+='"';
}

std::string colorText(const Color &color)
{
    char buffer[16];

    switch(color.mode)
    {
    case Color::Mode::Palette16: std::snprintf(buffer, sizeof(buffer), "16:%u", color.value); break;
    case Color::Mode::Palette256: std::snprintf(buffer, sizeof(buffer), "256:%u", color.value); break;
    case Color::Mode::Rgb: std::snprintf(buffer, sizeof(buffer), "rgb:%06x", color.value & 0xffffff); break;
    default: return "d";
    }
    return buffer;
}

//! The flags as the harness writes them: b bold, f dim (faint), i italic,
//! u<style> underline, v inverse, s strikethrough, h hidden, k blink,
//! o overline, in that order
std::string flagText(const CellView &cell)
{
    std::string text;

    if(cell.flags & Bold) text+='b';
    if(cell.flags & Dim) text+='f';
    if(cell.flags & Italic) text+='i';
    if(cell.flags & Underline)
    {
        text+='u';
        text+=std::to_string(static_cast<int>(cell.underline));
    }
    if(cell.flags & Inverse) text+='v';
    if(cell.flags & Strikethrough) text+='s';
    if(cell.flags & Hidden) text+='h';
    if(cell.flags & Blink) text+='k';
    if(cell.flags & Overline) text+='o';
    return text;
}

const char *shapeText(CursorShape shape)
{
    switch(shape)
    {
    case CursorShape::Underline: return "underline";
    case CursorShape::Bar: return "bar";
    default: return "block";
    }
}

const char *protocolText(MouseProtocol protocol)
{
    switch(protocol)
    {
    case MouseProtocol::X10: return "x10";
    case MouseProtocol::Vt200: return "vt200";
    case MouseProtocol::Drag: return "drag";
    case MouseProtocol::Any: return "any";
    default: return "none";
    }
}

void boolField(std::string &out, const char *name, bool value)
{
    out+='"';
    out+=name;
    out+=value ? "\":true" : "\":false";
}

void checkpoint(Emulator &emulator, const std::string &label, std::string &replies)
{
    std::string out="{\"label\":";
    const Cursor cursor=emulator.cursor();
    const Modes &modes=emulator.modes();
    const size_t scrollback=emulator.scrollbackLines();
    const size_t lines=scrollback+static_cast<size_t>(emulator.rows());

    replies+=emulator.takeReplies();
    jsonString(out, label);
    out+=",\"rows\":"+std::to_string(emulator.rows());
    out+=",\"cols\":"+std::to_string(emulator.cols());
    out+=",\"buffer\":";
    out+=emulator.alternateScreen() ? "\"alternate\"" : "\"normal\"";
    out+=",\"cursor\":{\"row\":"+std::to_string(cursor.row)+",\"col\":"+std::to_string(cursor.col)+",";
    boolField(out, "visible", cursor.visible);
    out+=",\"shape\":\"";
    out+=shapeText(cursor.shape);
    out+="\",";
    boolField(out, "blink", cursor.blink);
    out+="},\"title\":";
    jsonString(out, emulator.title());
    out+=",\"bells\":"+std::to_string(emulator.bellCount());
    out+=",\"modes\":{";
    boolField(out, "applicationCursorKeys", modes.applicationCursorKeys);
    out+=',';
    boolField(out, "applicationKeypad", modes.applicationKeypad);
    out+=',';
    boolField(out, "bracketedPaste", modes.bracketedPaste);
    out+=',';
    boolField(out, "insert", modes.insert);
    out+=',';
    boolField(out, "origin", modes.origin);
    out+=',';
    boolField(out, "wraparound", modes.wraparound);
    out+=',';
    boolField(out, "reverseWraparound", modes.reverseWraparound);
    out+=',';
    boolField(out, "sendFocus", modes.sendFocus);
    out+=',';
    boolField(out, "synchronizedOutput", modes.synchronizedOutput);
    out+=",\"mouseProtocol\":\"";
    out+=protocolText(modes.mouseProtocol);
    out+="\",\"mouseEncoding\":\"";
    out+=modes.mouseEncoding == MouseEncoding::Sgr ? "sgr" : modes.mouseEncoding == MouseEncoding::SgrPixels ? "sgr_pixels" : "default";
    out+="\"},\"replies\":";
    jsonString(out, replies);
    replies.clear();
    out+=",\"scrollback\":"+std::to_string(scrollback);
    out+=",\"lines\":[";
    for(size_t i=0; i < lines; ++i)
    {
        const LineView line=emulator.line(i);

        if(i)
            out+=',';
        out+="{";
        boolField(out, "wrapped", line.wrapped);
        out+=",\"cells\":[";
        for(size_t c=0; c < line.cells.size(); ++c)
        {
            const CellView &cell=line.cells[c];

            if(c)
                out+=',';
            out+='[';
            jsonString(out, cell.text);
            out+=','+std::to_string(cell.width)+',';
            jsonString(out, colorText(cell.fg));
            out+=',';
            jsonString(out, colorText(cell.bg));
            out+=',';
            jsonString(out, flagText(cell));
            out+=',';
            jsonString(out, cell.link);
            out+=']';
        }
        out+="]}";
    }
    out+="]}\n";
    std::fwrite(out.data(), 1, out.size(), stdout);
}

void widthTable()
{
    std::string out="[";
    bool first=true;
    uint32_t start=0;
    int width=gweni::text::cellCount(0);

    for(uint32_t codepoint=1; codepoint <= 0x110000; ++codepoint)
    {
        const int next=codepoint < 0x110000 ? gweni::text::cellCount(codepoint) : -1;

        if(next == width)
            continue;
        if(width != 1)
        {
            if(!first)
                out+=',';
            first=false;
            out+="["+std::to_string(start)+","+std::to_string(codepoint-1)+","+std::to_string(width)+"]";
        }
        start=codepoint;
        width=next;
    }
    out+="]\n";
    std::fwrite(out.data(), 1, out.size(), stdout);
}

int usage()
{
    std::fprintf(stderr, "usage: gweni_terminal_dump [--split N] <stream>\n"
        "       gweni_terminal_dump --width-table\n"
        "       gweni_terminal_dump --throughput <seconds> <stream>...\n");
    return 2;
}

bool fail(const std::string &path, const std::string &what)
{
    std::fprintf(stderr, "gweni_terminal_dump: %s: %s\n", path.c_str(), what.c_str());
    return false;
}

bool readInts(std::istringstream &words, int &a, int &b)
{
    return static_cast<bool>(words >> a >> b) && a > 0 && b > 0;
}

bool readFile(const std::string &path, std::string &data)
{
    std::ifstream file(path, std::ios::binary);

    data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return file || !data.empty() ? true : fail(path, "cannot read it");
}

//! Runs a stream file (see tests/terminal/stream.mjs for its records), its
//! checkpoints written unless quiet; fed counts the chunks' bytes
bool runStream(const std::string &path, const std::string &data, size_t split, bool quiet=false, size_t *fed=nullptr)
{
    size_t pos=0;
    std::unique_ptr<Emulator> emulator;
    std::string replies;
    bool header=false;

    while(pos < data.size())
    {
        const size_t end=data.find('\n', pos);

        if(end == std::string::npos)
            return fail(path, "a record with no newline at byte "+std::to_string(pos));

        const std::string record=data.substr(pos, end-pos);
        std::istringstream words(record);
        std::string kind;

        pos=end+1;
        words >> kind;
        if(!header)
        {
            int version=0;

            if(kind != "gweni-terminal-stream" || !(words >> version) || version != 1)
                return fail(path, "not a gweni-terminal-stream 1 file");
            header=true;
            continue;
        }
        if(kind == "size")
        {
            int rows, cols;
            size_t scrollback=Emulator::DefaultScrollback;

            if(emulator || !readInts(words, rows, cols))
                return fail(path, "a bad size record: "+record);
            words >> scrollback;
            emulator.reset(new Emulator(rows, cols, scrollback));
            continue;
        }
        if(!emulator)
            return fail(path, "a "+kind+" record before the size record");
        if(kind == "chunk")
        {
            size_t size=0;

            if(!(words >> size) || pos+size+1 > data.size() || data[pos+size] != '\n')
                return fail(path, "a bad chunk record: "+record);
            for(size_t at=0; at < size; at+=split ? split : size)
                emulator->feed(data.data()+pos+at, std::min(split ? split : size, size-at));
            if(fed)
                *fed+=size;
            pos+=size+1;
        }
        else if(kind == "checkpoint")
        {
            std::string label;

            std::getline(words >> std::ws, label);
            if(quiet)
                emulator->takeReplies();
            else
                checkpoint(*emulator, label, replies);
        }
        else if(kind == "resize")
        {
            int rows, cols;

            if(!readInts(words, rows, cols))
                return fail(path, "a bad resize record: "+record);
            replies+=emulator->takeReplies();
            emulator->resize(rows, cols);
        }
        else if(kind == "reset")
        {
            int rows, cols;

            replies+=emulator->takeReplies();
            if(words >> rows)
            {
                if(!(words >> cols) || rows <= 0 || cols <= 0)
                    return fail(path, "a bad reset record: "+record);
                emulator->reset(rows, cols);
            }
            else
                emulator->reset();
        }
        else
            return fail(path, "an unknown record: "+record);
    }
    return true;
}

//! The streams' parse throughput: each run whole until seconds have passed
bool throughput(const std::vector<std::string> &paths, double seconds)
{
    using Clock=std::chrono::steady_clock;

    for(const std::string &path : paths)
    {
        std::string data;
        size_t fed=0;
        int runs=0;
        double elapsed=0;

        if(!readFile(path, data))
            return false;

        const Clock::time_point start=Clock::now();

        do
        {
            if(!runStream(path, data, 0, true, &fed))
                return false;
            ++runs;
            elapsed=std::chrono::duration<double>(Clock::now()-start).count();
        } while(elapsed < seconds);
        std::printf("gweni_terminal_dump: throughput %s: %.1f MB/s (%zu bytes a run, %d runs in %.2f s)\n",
            path.c_str(), static_cast<double>(fed)/elapsed/1e6, fed/static_cast<size_t>(runs), runs, elapsed);
    }
    return true;
}

}//namespace

int main(int argc, char **argv)
{
    size_t split=0;
    std::string path;

    if(argc >= 4 && !std::strcmp(argv[1], "--throughput"))
    {
        const double seconds=std::strtod(argv[2], nullptr);

        if(!(seconds > 0))
            return usage();
        return throughput(std::vector<std::string>(argv+3, argv+argc), seconds) ? 0 : 1;
    }
    for(int i=1; i < argc; ++i)
    {
        if(!std::strcmp(argv[i], "--width-table") && argc == 2)
        {
            widthTable();
            return 0;
        }
        if(!std::strcmp(argv[i], "--split") && i+1 < argc)
            split=std::strtoul(argv[++i], nullptr, 10);
        else if(argv[i][0] != '-' && path.empty())
            path=argv[i];
        else
            return usage();
    }
    if(path.empty())
        return usage();
    std::string data;

    return readFile(path, data) && runStream(path, data, split) ? 0 : 1;
}
