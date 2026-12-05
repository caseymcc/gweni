/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Ported from xterm.js (src/common/parser/EscapeSequenceParser.ts,
 *  Params.ts, OscParser.ts, DcsParser.ts and src/common/input/TextDecoder.ts):
 *  Copyright (c) 2018 The xterm.js authors. All rights reserved. MIT License.
 *
 *  The transition table is xterm.js's VT500_TRANSITION_TABLE, built the same
 *  way in the same order (a later rule overrides an earlier one), and the
 *  parse loop is its EscapeSequenceParser.parse() without the asynchronous
 *  handler stack: every handler here returns at once.
 */

#include <gweni/terminal/parser.h>

#include <algorithm>
#include <array>

namespace gweni
{
namespace terminal
{

namespace
{

enum State : uint8_t
{
    Ground,
    Escape,
    EscapeIntermediate,
    CsiEntry,
    CsiParam,
    CsiIntermediate,
    CsiIgnore,
    SosPmApcString,
    OscString,
    DcsEntry,
    DcsParam,
    DcsIgnore,
    DcsIntermediate,
    DcsPassthrough,
    StateCount
};

enum Action : uint8_t
{
    Ignore,
    Error,
    Print,
    Execute,
    OscStart,
    OscPut,
    OscEnd,
    CsiDispatch,
    Param,
    Collect,
    EscDispatch,
    Clear,
    DcsHook,
    DcsPut,
    DcsUnhook
};

//! The codepoint every printable one past U+009F looks up as
constexpr uint32_t NonAsciiPrintable=0xa0;

struct Table
{
    std::array<uint8_t, 4096> entries;

    void add(uint32_t code, int state, Action action, int next)
    {
        entries[static_cast<size_t>(state) << 8 | code]=static_cast<uint8_t>(action << 4 | next);
    }

    void addRange(uint32_t first, uint32_t end, int state, Action action, int next)
    {
        for(uint32_t code=first; code < end; ++code)
            add(code, state, action, next);
    }

    template<size_t N>
    void addMany(const uint32_t (&codes)[N], int state, Action action, int next)
    {
        for(uint32_t code:codes)
            add(code, state, action, next);
    }

    //! EXECUTABLES: 0x00..0x17, 0x19, 0x1c..0x1f
    void addExecutables(int state, Action action, int next)
    {
        addRange(0x00, 0x18, state, action, next);
        add(0x19, state, action, next);
        addRange(0x1c, 0x20, state, action, next);
    }

    //! PRINTABLES: 0x20..0x7e
    void addPrintables(int state, Action action, int next)
    {
        addRange(0x20, 0x7f, state, action, next);
    }

    Table()
    {
        entries.fill(static_cast<uint8_t>(Error << 4 | Ground));
        addPrintables(Ground, Print, Ground);
        for(int state=Ground; state < StateCount; ++state)
        {
            addMany({0x18, 0x1a, 0x99, 0x9a}, state, Execute, Ground);
            addRange(0x80, 0x90, state, Execute, Ground);
            addRange(0x90, 0x98, state, Execute, Ground);
            add(0x9c, state, Ignore, Ground);
            add(0x1b, state, Clear, Escape);
            add(0x9d, state, OscStart, OscString);
            addMany({0x98, 0x9e, 0x9f}, state, Ignore, SosPmApcString);
            add(0x9b, state, Clear, CsiEntry);
            add(0x90, state, Clear, DcsEntry);
        }
        addExecutables(Ground, Execute, Ground);
        addExecutables(Escape, Execute, Escape);
        add(0x7f, Escape, Ignore, Escape);
        addExecutables(OscString, Ignore, OscString);
        addExecutables(CsiEntry, Execute, CsiEntry);
        add(0x7f, CsiEntry, Ignore, CsiEntry);
        addExecutables(CsiParam, Execute, CsiParam);
        add(0x7f, CsiParam, Ignore, CsiParam);
        addExecutables(CsiIgnore, Execute, CsiIgnore);
        addExecutables(CsiIntermediate, Execute, CsiIntermediate);
        add(0x7f, CsiIntermediate, Ignore, CsiIntermediate);
        addExecutables(EscapeIntermediate, Execute, EscapeIntermediate);
        add(0x7f, EscapeIntermediate, Ignore, EscapeIntermediate);
        // osc
        add(0x5d, Escape, OscStart, OscString);
        addPrintables(OscString, OscPut, OscString);
        add(0x7f, OscString, OscPut, OscString);
        addMany({0x9c, 0x1b, 0x18, 0x1a, 0x07}, OscString, OscEnd, Ground);
        addRange(0x1c, 0x20, OscString, Ignore, OscString);
        // sos/pm/apc does nothing
        addMany({0x58, 0x5e, 0x5f}, Escape, Ignore, SosPmApcString);
        addPrintables(SosPmApcString, Ignore, SosPmApcString);
        addExecutables(SosPmApcString, Ignore, SosPmApcString);
        add(0x9c, SosPmApcString, Ignore, Ground);
        add(0x7f, SosPmApcString, Ignore, SosPmApcString);
        // csi entries
        add(0x5b, Escape, Clear, CsiEntry);
        addRange(0x40, 0x7f, CsiEntry, CsiDispatch, Ground);
        addRange(0x30, 0x3c, CsiEntry, Param, CsiParam);
        addMany({0x3c, 0x3d, 0x3e, 0x3f}, CsiEntry, Collect, CsiParam);
        addRange(0x30, 0x3c, CsiParam, Param, CsiParam);
        addRange(0x40, 0x7f, CsiParam, CsiDispatch, Ground);
        addMany({0x3c, 0x3d, 0x3e, 0x3f}, CsiParam, Ignore, CsiIgnore);
        addRange(0x20, 0x40, CsiIgnore, Ignore, CsiIgnore);
        add(0x7f, CsiIgnore, Ignore, CsiIgnore);
        addRange(0x40, 0x7f, CsiIgnore, Ignore, Ground);
        addRange(0x20, 0x30, CsiEntry, Collect, CsiIntermediate);
        addRange(0x20, 0x30, CsiIntermediate, Collect, CsiIntermediate);
        addRange(0x30, 0x40, CsiIntermediate, Ignore, CsiIgnore);
        addRange(0x40, 0x7f, CsiIntermediate, CsiDispatch, Ground);
        addRange(0x20, 0x30, CsiParam, Collect, CsiIntermediate);
        // esc_intermediate
        addRange(0x20, 0x30, Escape, Collect, EscapeIntermediate);
        addRange(0x20, 0x30, EscapeIntermediate, Collect, EscapeIntermediate);
        addRange(0x30, 0x7f, EscapeIntermediate, EscDispatch, Ground);
        addRange(0x30, 0x50, Escape, EscDispatch, Ground);
        addRange(0x51, 0x58, Escape, EscDispatch, Ground);
        addMany({0x59, 0x5a, 0x5c}, Escape, EscDispatch, Ground);
        addRange(0x60, 0x7f, Escape, EscDispatch, Ground);
        // dcs entry
        add(0x50, Escape, Clear, DcsEntry);
        addExecutables(DcsEntry, Ignore, DcsEntry);
        add(0x7f, DcsEntry, Ignore, DcsEntry);
        addRange(0x1c, 0x20, DcsEntry, Ignore, DcsEntry);
        addRange(0x20, 0x30, DcsEntry, Collect, DcsIntermediate);
        addRange(0x30, 0x3c, DcsEntry, Param, DcsParam);
        addMany({0x3c, 0x3d, 0x3e, 0x3f}, DcsEntry, Collect, DcsParam);
        addExecutables(DcsIgnore, Ignore, DcsIgnore);
        addRange(0x20, 0x80, DcsIgnore, Ignore, DcsIgnore);
        addRange(0x1c, 0x20, DcsIgnore, Ignore, DcsIgnore);
        addExecutables(DcsParam, Ignore, DcsParam);
        add(0x7f, DcsParam, Ignore, DcsParam);
        addRange(0x1c, 0x20, DcsParam, Ignore, DcsParam);
        addRange(0x30, 0x3c, DcsParam, Param, DcsParam);
        addMany({0x3c, 0x3d, 0x3e, 0x3f}, DcsParam, Ignore, DcsIgnore);
        addRange(0x20, 0x30, DcsParam, Collect, DcsIntermediate);
        addExecutables(DcsIntermediate, Ignore, DcsIntermediate);
        add(0x7f, DcsIntermediate, Ignore, DcsIntermediate);
        addRange(0x1c, 0x20, DcsIntermediate, Ignore, DcsIntermediate);
        addRange(0x20, 0x30, DcsIntermediate, Collect, DcsIntermediate);
        addRange(0x30, 0x40, DcsIntermediate, Ignore, DcsIgnore);
        addRange(0x40, 0x7f, DcsIntermediate, DcsHook, DcsPassthrough);
        addRange(0x40, 0x7f, DcsParam, DcsHook, DcsPassthrough);
        addRange(0x40, 0x7f, DcsEntry, DcsHook, DcsPassthrough);
        addExecutables(DcsPassthrough, DcsPut, DcsPassthrough);
        addPrintables(DcsPassthrough, DcsPut, DcsPassthrough);
        // xterm.js ignores DEL here, but its put loop takes a DEL that does
        // not start a run: only one right after the hook is ignored unsplit,
        // and that is what DcsPut does whatever the chunks (m_dcsAtStart)
        add(0x7f, DcsPassthrough, DcsPut, DcsPassthrough);
        addMany({0x1b, 0x9c, 0x18, 0x1a}, DcsPassthrough, DcsUnhook, Ground);
        // special handling of unicode chars
        add(NonAsciiPrintable, Ground, Print, Ground);
        add(NonAsciiPrintable, OscString, OscPut, OscString);
        add(NonAsciiPrintable, CsiIgnore, Ignore, CsiIgnore);
        add(NonAsciiPrintable, DcsIgnore, Ignore, DcsIgnore);
        add(NonAsciiPrintable, DcsPassthrough, DcsPut, DcsPassthrough);
    }
};

const Table &table()
{
    static const Table instance;

    return instance;
}

//! Whether a print, OSC or DCS run ends before code (xterm.js's read-ahead
//! loops' conditions)
inline bool endsPrint(uint32_t code)
{
    return code < 0x20 || (code > 0x7e && code < NonAsciiPrintable);
}

inline bool endsOscPut(uint32_t code)
{
    return code < 0x20 || (code > 0x7f && code < NonAsciiPrintable);
}

inline bool endsDcsPut(uint32_t code)
{
    return code == 0x18 || code == 0x1a || code == 0x1b || (code > 0x7f && code < NonAsciiPrintable);
}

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

//! Appends codepoints[start, end) to a string payload, as OscHandler and
//! DcsHandler do: once its UTF-16 length passes PayloadLimit it is dropped
//! and nothing more is kept
void appendPayload(std::string &data, size_t &units, bool &hitLimit, const uint32_t *codepoints, size_t start, size_t end)
{
    if(hitLimit)
        return;
    for(size_t i=start; i < end; ++i)
    {
        appendUtf8(data, codepoints[i]);
        units+=codepoints[i] > 0xffff ? 2 : 1;
    }
    if(units > Parser::PayloadLimit)
    {
        data.clear();
        data.shrink_to_fit();
        hitLimit=true;
    }
}

}//namespace

void Params::reset()
{
    m_length=0;
    m_subLength=0;
    m_rejectDigits=false;
    m_rejectSubDigits=false;
    m_digitIsSub=false;
}

void Params::addParam(int32_t value)
{
    m_digitIsSub=false;
    if(m_length >= MaxLength)
    {
        m_rejectDigits=true;
        return;
    }
    m_subIndex[m_length]=static_cast<uint16_t>(m_subLength << 8 | m_subLength);
    m_params[m_length++]=value;
}

void Params::addSubParam(int32_t value)
{
    m_digitIsSub=true;
    if(!m_length)
        return;
    if(m_rejectDigits || m_subLength >= MaxSubParams)
    {
        m_rejectSubDigits=true;
        return;
    }
    m_subParams[m_subLength++]=value;
    m_subIndex[m_length-1]++;
}

void Params::addDigit(int digit)
{
    const int length=m_digitIsSub ? m_subLength : m_length;

    if(m_rejectDigits || !length || (m_digitIsSub && m_rejectSubDigits))
        return;

    int32_t &current=(m_digitIsSub ? m_subParams : m_params)[length-1];

    current=current == -1 ? digit : static_cast<int32_t>(std::min<int64_t>(int64_t(current)*10+digit, MaxValue));
}

void Utf8Decoder::decode(const char *bytes, size_t size, std::vector<uint32_t> &out)
{
    for(size_t i=0; i < size; ++i)
    {
        const uint32_t byte=static_cast<unsigned char>(bytes[i]);

        if(m_need)
        {
            if((byte & 0xc0) == 0x80)
            {
                m_codepoint=m_codepoint << 6 | (byte & 0x3f);
                if(--m_need)
                    continue;

                const uint32_t cp=m_codepoint;
                const bool valid=m_length == 2 ? cp >= 0x80
                    : m_length == 3 ? cp >= 0x800 && !(cp >= 0xd800 && cp <= 0xdfff) && cp != 0xfeff
                    : cp >= 0x10000 && cp <= 0x10ffff;

                if(valid)
                    out.push_back(cp);
                continue;
            }
            // a wrong continuation: the lead and what came after it are
            // dropped, and this byte starts again
            m_need=0;
        }
        if(byte < 0x80)
            out.push_back(byte);
        else if((byte & 0xe0) == 0xc0)
        {
            m_codepoint=byte & 0x1f;
            m_length=2;
            m_need=1;
        }
        else if((byte & 0xf0) == 0xe0)
        {
            m_codepoint=byte & 0x0f;
            m_length=3;
            m_need=2;
        }
        else if((byte & 0xf8) == 0xf0)
        {
            m_codepoint=byte & 0x07;
            m_length=4;
            m_need=3;
        }
        // else a stray continuation byte or F8..FF: skipped
    }
}

Parser::Parser(ParserHandler &handler)
    : m_handler(handler)
{
    m_oscData.clear();
    m_dcsData.clear();
    reset();
}

void Parser::clear()
{
    m_params.reset();
    m_params.addParam(0);
    m_collect=0;
}

void Parser::reset()
{
    m_state=Ground;
    m_oscState=OscState::Start;
    m_oscId=-1;
    m_oscData.clear();
    m_oscUnits=0;
    m_oscHitLimit=false;
    m_dcsIdent=0;
    m_dcsParams.reset();
    m_dcsData.clear();
    m_dcsUnits=0;
    m_dcsHitLimit=false;
    clear();
    precedingJoinState=0;
}

void Parser::feed(const char *bytes, size_t size)
{
    m_codepoints.clear();
    m_decoder.decode(bytes, size, m_codepoints);
    parse(m_codepoints.data(), m_codepoints.size());
}

void Parser::oscPut(const uint32_t *codepoints, size_t start, size_t end)
{
    if(m_oscState == OscState::Abort)
        return;
    if(m_oscState == OscState::Id)
    {
        while(start < end)
        {
            const uint32_t code=codepoints[start++];

            if(code == ';')
            {
                m_oscState=OscState::Payload;
                break;
            }
            if(code < '0' || code > '9')
            {
                m_oscState=OscState::Abort;
                return;
            }
            if(m_oscId == -1)
                m_oscId=0;
            // OscParser's id is a JavaScript number: past 2^53 it stops
            // being exact, and no handler's id is that large
            if(m_oscId < 100000000)
                m_oscId=m_oscId*10+static_cast<int>(code-'0');
            else
                m_oscId=Params::MaxValue;
        }
    }
    if(m_oscState == OscState::Payload && end > start)
        appendPayload(m_oscData, m_oscUnits, m_oscHitLimit, codepoints, start, end);
}

void Parser::oscEnd(bool success)
{
    if(m_oscState == OscState::Start)
        return;
    if(m_oscState != OscState::Abort && success && !m_oscHitLimit)
        m_handler.oscDispatch(m_oscId, m_oscData);
    m_oscState=OscState::Start;
    m_oscId=-1;
    m_oscData.clear();
    m_oscUnits=0;
    m_oscHitLimit=false;
}

void Parser::dcsPut(const uint32_t *codepoints, size_t start, size_t end)
{
    appendPayload(m_dcsData, m_dcsUnits, m_dcsHitLimit, codepoints, start, end);
}

void Parser::dcsUnhook(bool success)
{
    if(success && !m_dcsHitLimit)
        m_handler.dcsDispatch(m_dcsIdent, m_dcsParams, m_dcsData);
    m_dcsIdent=0;
    m_dcsData.clear();
    m_dcsUnits=0;
    m_dcsHitLimit=false;
}

void Parser::parse(const uint32_t *data, size_t length)
{
    const Table &transitions=table();

    for(size_t i=0; i < length; ++i)
    {
        uint32_t code=data[i];
        uint8_t transition=transitions.entries[static_cast<size_t>(m_state) << 8 | (code < NonAsciiPrintable ? code : NonAsciiPrintable)];

        switch(transition >> 4)
        {
        case Print:
        {
            size_t j=i+1;

            while(j < length && !endsPrint(data[j]))
                ++j;
            m_handler.print(data, i, j);
            i=j-1;
            break;
        }
        case Execute:
            m_handler.execute(code);
            precedingJoinState=0;
            break;
        case Ignore:
        case Error:
            break;
        case CsiDispatch:
            m_handler.csiDispatch(m_collect << 8 | code, m_params);
            precedingJoinState=0;
            break;
        case Param:
            // digits, ';' and ':' in one go
            do
            {
                switch(code)
                {
                case 0x3b: m_params.addParam(0); break;
                case 0x3a: m_params.addSubParam(-1); break;
                default: m_params.addDigit(static_cast<int>(code-'0'));
                }
            } while(++i < length && (code=data[i]) > 0x2f && code < 0x3c);
            --i;
            break;
        case Collect:
            m_collect=m_collect << 8 | code;
            break;
        case EscDispatch:
        {
            const uint32_t ident=m_collect << 8 | code;

            // ST (ESC \) is swallowed, as xterm.js's parser registers it
            if(ident != '\\')
                m_handler.escDispatch(ident);
            precedingJoinState=0;
            break;
        }
        case Clear:
            clear();
            break;
        case DcsHook:
            // a new hook drops one left unfinished (DcsParser.reset())
            m_dcsIdent=m_collect << 8 | code;
            m_dcsParams=m_params;
            m_dcsData.clear();
            m_dcsUnits=0;
            m_dcsHitLimit=false;
            m_dcsAtStart=true;
            break;
        case DcsPut:
        {
            size_t j=i+1;

            while(j < length && !endsDcsPut(data[j]))
                ++j;
            dcsPut(data, code == 0x7f && m_dcsAtStart ? i+1 : i, j);
            m_dcsAtStart=false;
            i=j-1;
            break;
        }
        case DcsUnhook:
            dcsUnhook(code != 0x18 && code != 0x1a);
            if(code == 0x1b)
                transition|=Escape;
            clear();
            precedingJoinState=0;
            break;
        case OscStart:
            // a new start drops one left unfinished (OscParser.reset())
            m_oscState=OscState::Id;
            m_oscId=-1;
            m_oscData.clear();
            m_oscUnits=0;
            m_oscHitLimit=false;
            break;
        case OscPut:
        {
            size_t j=i+1;

            while(j < length && !endsOscPut(data[j]))
                ++j;
            oscPut(data, i, j);
            i=j-1;
            break;
        }
        case OscEnd:
            oscEnd(code != 0x18 && code != 0x1a);
            if(code == 0x1b)
                transition|=Escape;
            clear();
            precedingJoinState=0;
            break;
        }
        m_state=static_cast<uint8_t>(transition & 0x0f);
    }
}

}//namespace terminal
}//namespace gweni
