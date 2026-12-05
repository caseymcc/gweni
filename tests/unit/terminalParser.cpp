/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal::Parser, the DEC ANSI state machine ported from xterm.js,
 *  through a handler that logs what it is told, each expected log written by
 *  hand from xterm.js 6.0.0's EscapeSequenceParser.ts, Params.ts,
 *  OscParser.ts, DcsParser.ts and TextDecoder.ts: printable runs and where
 *  they break; C0 and C1 controls, inside a CSI too; CSI parameters (ZDM
 *  empty ones, colon sub-parameters with -1 for an empty one, one prefix
 *  byte, intermediates, a prefix past the first byte ignoring the sequence,
 *  33 parameters keeping 32, a value clamped to 2^31-1); ESC sequences with
 *  intermediates and ST swallowed; OSC strings ended by BEL, ST, ESC and a
 *  C1 ST, their number (none: -1, a non-digit aborting it), their C0 bytes
 *  dropped, CAN and SUB aborting them and the payload limit; DCS strings with
 *  their parameters, ending and DEL bytes; C1 controls as UTF-8 codepoints (U+009B a
 *  CSI); UTF-8 decoding of invalid input as xterm.js decodes it unsplit.
 *  Then every corpus stream, and seeded random byte streams, fed a byte at a
 *  time and in random chunks, logs what it logs fed whole.
 */
#include <doctest/doctest.h>

#include <gweni/terminal/parser.h>

#include <cstdio>
#include <random>
#include <string>
#include <vector>

using gweni::terminal::Params;
using gweni::terminal::Parser;
using gweni::terminal::ParserHandler;

namespace
{

void appendUtf8(std::string &out, uint32_t cp)
{
    if(cp < 0x80)
        out+=static_cast<char>(cp);
    else if(cp < 0x800)
    {
        out+=static_cast<char>(0xc0 | cp >> 6);
        out+=static_cast<char>(0x80 | (cp & 0x3f));
    }
    else if(cp < 0x10000)
    {
        out+=static_cast<char>(0xe0 | cp >> 12);
        out+=static_cast<char>(0x80 | (cp >> 6 & 0x3f));
        out+=static_cast<char>(0x80 | (cp & 0x3f));
    }
    else
    {
        out+=static_cast<char>(0xf0 | cp >> 18);
        out+=static_cast<char>(0x80 | (cp >> 12 & 0x3f));
        out+=static_cast<char>(0x80 | (cp >> 6 & 0x3f));
        out+=static_cast<char>(0x80 | (cp & 0x3f));
    }
}

std::string identText(uint32_t ident)
{
    std::string text;

    for(int shift=24; shift >= 0; shift-=8)
        if(char c=static_cast<char>(ident >> shift & 0xff))
            text+=c;
    return text;
}

std::string paramsText(const Params &params)
{
    std::string text;

    for(int i=0; i < params.length(); ++i)
    {
        if(i)
            text+=';';
        text+=std::to_string(params.param(i));
        for(int s=0; s < params.subParamCount(i); ++s)
            text+=':'+std::to_string(params.subParams(i)[s]);
    }
    return text;
}

//! Logs each callback as one entry; consecutive prints join into one, so a
//! split print run logs what the whole one logs
struct Log: ParserHandler
{
    std::vector<std::string> entries;
    bool printing=false;

    void add(std::string entry)
    {
        entries.push_back(std::move(entry));
        printing=false;
    }

    void print(const uint32_t *codepoints, size_t start, size_t end) override
    {
        if(!printing)
            entries.push_back("P:");
        printing=true;
        for(size_t i=start; i < end; ++i)
            appendUtf8(entries.back(), codepoints[i]);
    }

    void execute(uint32_t code) override
    {
        char text[16];

        std::snprintf(text, sizeof(text), "X:%02x", code);
        add(text);
    }

    void csiDispatch(uint32_t ident, const Params &params) override
    {
        add("C:"+identText(ident)+"|"+paramsText(params));
    }

    void escDispatch(uint32_t ident) override
    {
        add("E:"+identText(ident));
    }

    void oscDispatch(int id, const std::string &data) override
    {
        add("O:"+std::to_string(id)+"|"+(data.size() > 64 ? "<"+std::to_string(data.size())+" bytes>" : data));
    }

    void dcsDispatch(uint32_t ident, const Params &params, const std::string &data) override
    {
        add("D:"+identText(ident)+"|"+paramsText(params)+"|"+data);
    }
};

std::vector<std::string> parse(const std::string &bytes)
{
    Log log;
    Parser parser(log);

    parser.feed(bytes.data(), bytes.size());
    return log.entries;
}

using Entries=std::vector<std::string>;

}//namespace

TEST_CASE("Terminal parser: printable runs, C0 and C1 controls")
{
    CHECK(parse("ab c") == Entries{"P:ab c"});
    // DEL is ignored in the ground state
    CHECK(parse("a\x7f" "b") == Entries{"P:ab"});
    CHECK(parse("a\nb\r\x07") == Entries{"P:a", "X:0a", "P:b", "X:0d", "X:07"});
    // a C0 control inside a CSI is executed and the CSI goes on
    CHECK(parse("\x1b[1\n;2H") == Entries{"X:0a", "C:H|1;2"});
    // C1 controls arrive as UTF-8 codepoints: U+0085 NEL executes, U+009B is
    // a CSI, U+009C ends nothing in the ground state
    CHECK(parse("x\xc2\x85y\xc2\x9b" "2J\xc2\x9cz") == Entries{"P:x", "X:85", "P:y", "C:J|2", "P:z"});
    // a non-ASCII codepoint is printable; U+00A0 is the first
    CHECK(parse("\xc2\xa0\xe4\xb8\xad") == Entries{"P:\xc2\xa0\xe4\xb8\xad"});
}

TEST_CASE("Terminal parser: CSI parameters, sub-parameters, prefix and intermediates")
{
    CHECK(parse("\x1b[H") == Entries{"C:H|0"});
    CHECK(parse("\x1b[;5H") == Entries{"C:H|0;5"});
    CHECK(parse("\x1b[1;;3m") == Entries{"C:m|1;0;3"});
    CHECK(parse("\x1b[38:2::10:20:30m") == Entries{"C:m|38:2:-1:10:20:30"});
    CHECK(parse("\x1b[4:3m") == Entries{"C:m|4:3"});
    CHECK(parse("\x1b[?1049h") == Entries{"C:?h|1049"});
    CHECK(parse("\x1b[>c") == Entries{"C:>c|0"});
    CHECK(parse("\x1b[5 q") == Entries{"C: q|5"});
    CHECK(parse("\x1b[?2004$p") == Entries{"C:?$p|2004"});
    // a prefix byte after the first parameter byte ignores the sequence
    CHECK(parse("\x1b[1?hX") == Entries{"P:X"});
    // a digit after an intermediate likewise
    CHECK(parse("\x1b[ 1qX") == Entries{"P:X"});
    // 33 parameters keep the first 32
    {
        std::string seq="\x1b[";

        for(int i=1; i <= 33; ++i)
            seq+=std::to_string(i)+(i < 33 ? ";" : "m");

        const Entries entries=parse(seq);

        REQUIRE(entries.size() == 1);
        CHECK(entries[0].find(";32") != std::string::npos);
        CHECK(entries[0].find(";33") == std::string::npos);
    }
    // a value past 2^31-1 is clamped to it
    CHECK(parse("\x1b[99999999999999A") == Entries{"C:A|2147483647"});
    // CAN aborts a CSI
    CHECK(parse("\x1b[12\x18" "A") == Entries{"X:18", "P:A"});
    // ESC inside a CSI starts over
    CHECK(parse("\x1b[12\x1b[3B") == Entries{"C:B|3"});
}

TEST_CASE("Terminal parser: ESC sequences, ST swallowed")
{
    CHECK(parse("\x1b" "7\x1b" "8") == Entries{"E:7", "E:8"});
    CHECK(parse("\x1b(0\x1b)B") == Entries{"E:(0", "E:)B"});
    CHECK(parse("\x1b#8") == Entries{"E:#8"});
    CHECK(parse("\x1b\\x") == Entries{"P:x"});
    CHECK(parse("\x1b" "c") == Entries{"E:c"});
    // a C0 control inside an ESC sequence is executed
    CHECK(parse("\x1b(\n0") == Entries{"X:0a", "E:(0"});
}

TEST_CASE("Terminal parser: OSC strings")
{
    CHECK(parse("\x1b]0;title\x07") == Entries{"O:0|title"});
    CHECK(parse("\x1b]2;t\x1b\\x") == Entries{"O:2|t", "P:x"});
    // ESC ends it with success, then starts an ESC sequence
    CHECK(parse("\x1b]2;t\x1b" "7") == Entries{"O:2|t", "E:7"});
    // the C1 ST
    CHECK(parse("\x1b]2;t\xc2\x9c") == Entries{"O:2|t"});
    // U+009D starts one
    CHECK(parse("\xc2\x9d" "8;;http://x\x07") == Entries{"O:8|;http://x"});
    // no number, no payload
    CHECK(parse("\x1b]\x07") == Entries{"O:-1|"});
    CHECK(parse("\x1b]10\x07") == Entries{"O:10|"});
    // a non-digit in the number aborts it
    CHECK(parse("\x1b]1a;x\x07y") == Entries{"P:y"});
    // C0 bytes inside it are dropped; UTF-8 is kept
    CHECK(parse("\x1b]0;a\x01" "b\x1f\xc3\xa9\x07") == Entries{"O:0|ab\xc3\xa9"});
    // CAN and SUB abort it
    CHECK(parse("\x1b]0;a\x18" "b") == Entries{"P:b"});
    CHECK(parse("\x1b]0;a\x1a" "b") == Entries{"P:b"});
    // a C1 control but ST inside it executes and leaves it unfinished
    CHECK(parse("\x1b]0;a\xc2\x85" "b\x07") == Entries{"X:85", "P:b", "X:07"});
}

TEST_CASE("Terminal parser: an OSC payload past the limit is dropped")
{
    const std::string at(Parser::PayloadLimit, 'x');

    CHECK(parse("\x1b]2;"+at+"\x07") == Entries{"O:2|<10000000 bytes>"});
    CHECK(parse("\x1b]2;"+at+"y\x07z") == Entries{"P:z"});
    // the limit counts UTF-16 code units: U+10000 is two
    CHECK(parse("\x1b]2;"+std::string(Parser::PayloadLimit-1, 'x')+"\xf0\x90\x80\x80\x07z") == Entries{"P:z"});
}

TEST_CASE("Terminal parser: DCS strings")
{
    CHECK(parse("\x1bP$qm\x1b\\") == Entries{"D:$q|0|m"});
    CHECK(parse("\x1bP$q q\x1b\\") == Entries{"D:$q|0| q"});
    CHECK(parse("\x1bP1;2|ab\xc2\x9c") == Entries{"D:||1;2|ab"});
    CHECK(parse("\x1bP>|x\x1b\\") == Entries{"D:>||0|x"});
    // CAN aborts it
    CHECK(parse("\x1bPqab\x18" "c") == Entries{"P:c"});
    // a prefix byte past the first parameter byte ignores it to its end
    CHECK(parse("\x1bP1>qab\x1b\\c") == Entries{"P:c"});
    // C0 bytes inside it are its data
    CHECK(parse("\x1bPq#0\n!\x1b\\") == Entries{"D:q|0|#0\n!"});
    // DEL is data but right after the hook, as xterm.js's put loop takes it
    // unsplit (its table ignores a DEL that starts a run)
    CHECK(parse("\x1bPq\x7f" "a\x7f" "b\x1b\\") == Entries{"D:q|0|a\x7f" "b"});
}

TEST_CASE("Terminal parser: invalid UTF-8 as xterm.js decodes it")
{
    // a lead byte without its continuation is dropped, the next byte read again
    CHECK(parse("\xc3(") == Entries{"P:("});
    CHECK(parse("\xe2\x82(") == Entries{"P:("});
    CHECK(parse("\xf0\x9f\x98(") == Entries{"P:("});
    // a stray continuation byte and F8..FF are skipped
    CHECK(parse("a\x80\xbf\xf8\xffz") == Entries{"P:az"});
    // overlong forms, surrogates, U+FEFF and past U+10FFFF are dropped whole
    CHECK(parse("a\xc0\x80z") == Entries{"P:az"});
    CHECK(parse("a\xe0\x80\x80z") == Entries{"P:az"});
    CHECK(parse("a\xed\xa0\x80z") == Entries{"P:az"});
    CHECK(parse("a\xef\xbb\xbfz") == Entries{"P:az"});
    CHECK(parse("a\xf4\x90\x80\x80z") == Entries{"P:az"});
    CHECK(parse("\xf0\x9f\x98\x80") == Entries{"P:\xf0\x9f\x98\x80"});
    // a raw C1 byte is no control: it is invalid UTF-8
    CHECK(parse("a\x9b" "2Jz") == Entries{"P:a2Jz"});
}

namespace
{

//! Every stream above, and a few that mix them
const std::vector<std::string> &corpus()
{
    static const std::vector<std::string> streams={
        "ab c\x7f" "b\nb\r\x07",
        "x\xc2\x85y\xc2\x9b" "2J\xc2\x9cz\xc2\xa0\xe4\xb8\xad\xe2\x80\x94\xe2\x80\xa6",
        "\x1b[;5H\x1b[38:2::10:20:30m\x1b[?1049h\x1b[>c\x1b[5 q\x1b[?2004$p\x1b[1?hX\x1b[ 1qX",
        "\x1b[99999999999999A\x1b[12\x18" "A\x1b[12\x1b[3B\x1b[1\n;2H",
        "\x1b" "7\x1b(0\x1b)B\x1b#8\x1b\\x\x1b(\n0\x1b" "c",
        "\x1b]0;title\x07\x1b]2;t\x1b\\x\x1b]2;t\x1b" "7\x1b]2;t\xc2\x9c\xc2\x9d" "8;;http://x\x07",
        "\x1b]\x07\x1b]10\x07\x1b]1a;x\x07y\x1b]0;a\x01" "b\x1f\xc3\xa9\x07\x1b]0;a\x18" "b\x1b]0;a\xc2\x85" "b\x07",
        "\x1bPq\x7f" "a\x7f\x7f" "b\x1b\\\x1bP$qm\x1b\\\x1bP1;2|ab\xc2\x9c\x1bPqab\x18" "c\x1bP1>qab\x1b\\c\x1bPq#0\n!\x1b\\",
        "\xc3(\xe2\x82(\xf0\x9f\x98(a\x80\xbf\xf8\xffz\xc0\x80\xe0\x80\x80\xed\xa0\x80\xef\xbb\xbf\xf4\x90\x80\x80\xf0\x9f\x98\x80\x9b",
        "\x1b]8;id=1;https://example.com/\xe2\x80\x94path\x1b\\link\x1b]8;;\x1b\\ \xe4\xb8\x80\xe4\xb8\x80x\xcc\x81"
    };

    return streams;
}

std::vector<std::string> parseInChunks(const std::string &bytes, std::mt19937 &random, size_t maxChunk)
{
    Log log;
    Parser parser(log);

    for(size_t at=0; at < bytes.size();)
    {
        const size_t size=std::min(bytes.size()-at, 1+random()%maxChunk);

        parser.feed(bytes.data()+at, size);
        at+=size;
    }
    return log.entries;
}

}//namespace

TEST_CASE("Terminal parser: a stream fed a byte at a time or in chunks logs what it logs whole")
{
    std::mt19937 random(947);

    for(const std::string &stream:corpus())
    {
        CAPTURE(stream);

        const Entries whole=parse(stream);

        CHECK(parseInChunks(stream, random, 1) == whole);
        for(int i=0; i < 20; ++i)
            CHECK(parseInChunks(stream, random, 7) == whole);
    }

    // seeded random streams over the bytes that matter to the state machine
    const std::string alphabet="\x1b[]P;:?>$ 0123456789mHq\\\x07\x18\x1a\n\x7f\x80\x9c\xc2\xe2\xf0\xbf\xa6\x9b\xed\xef\xbb" "abc";

    for(int seed=0; seed < 200; ++seed)
    {
        std::mt19937 bytes(static_cast<unsigned>(seed));
        std::string stream;

        for(int i=0; i < 300; ++i)
            stream+=alphabet[bytes()%alphabet.size()];
        CAPTURE(seed);

        const Entries whole=parse(stream);

        CHECK(parseInChunks(stream, random, 1) == whole);
        CHECK(parseInChunks(stream, random, 5) == whole);
    }
}
