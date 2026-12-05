/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Ported from xterm.js (src/common/parser/EscapeSequenceParser.ts,
 *  Params.ts, OscParser.ts, DcsParser.ts and src/common/input/TextDecoder.ts):
 *  Copyright (c) 2018 The xterm.js authors. All rights reserved. MIT License.
 *
 *  gweni::terminal's parser: the DEC ANSI state machine of
 *  https://vt100.net/emu/dec_ansi_parser as xterm.js runs it (its transition
 *  table, ZDM parameters with colon sub-parameters, one prefix byte, C1
 *  controls as codepoints U+0080..U+009F), over a UTF-8 decoder that keeps a
 *  split character across feed() calls. OSC and DCS strings are collected
 *  whole, up to xterm.js's payload limit, and dispatched at their end.
 */

#ifndef _gweni_terminal_parser_h_
#define _gweni_terminal_parser_h_

#include <gweni/export.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gweni
{
namespace terminal
{

//! A CSI or DCS sequence's parameters: at most MaxLength, each with its colon
//! sub-parameters (at most MaxSubParams over all of them). An empty parameter
//! is 0 (ZDM), an empty sub-parameter -1, every value clamped to MaxValue.
class GWENI_EXPORT Params
{
public:
    static constexpr int MaxLength=32;
    static constexpr int MaxSubParams=32;
    static constexpr int32_t MaxValue=0x7fffffff;

    Params() {reset();}

    void reset();
    void addParam(int32_t value);
    void addSubParam(int32_t value);
    void addDigit(int digit);

    int length() const {return m_length;}
    int32_t param(int index) const {return m_params[index];}
    int subParamCount(int index) const {return (m_subIndex[index] & 0xff)-(m_subIndex[index] >> 8);}
    bool hasSubParams(int index) const {return subParamCount(index) > 0;}
    const int32_t *subParams(int index) const {return m_subParams+(m_subIndex[index] >> 8);}

private:
    int32_t m_params[MaxLength];
    int m_length;
    int32_t m_subParams[MaxSubParams];
    int m_subLength;
    //! Each parameter's sub-parameters, start << 8 | end
    uint16_t m_subIndex[MaxLength];
    bool m_rejectDigits;
    bool m_rejectSubDigits;
    bool m_digitIsSub;
};

//! UTF-8 to codepoints as xterm.js's Utf8ToUtf32 decodes an unsplit input: a
//! lead byte without its continuation bytes is dropped and the byte after it
//! read again, a stray continuation byte or F8..FF is skipped, and an
//! overlong form, a surrogate, U+FEFF or a codepoint past U+10FFFF is dropped
//! whole. A character split between two calls is kept and finished by the
//! next (xterm.js 6.0.0 loses one whose kept second byte is 0x80; gweni does
//! not).
class GWENI_EXPORT Utf8Decoder
{
public:
    //! Appends the codepoints of bytes to out
    void decode(const char *bytes, size_t size, std::vector<uint32_t> &out);
    void clear() {m_need=0;}

private:
    uint32_t m_codepoint=0;
    int m_need=0;
    int m_length=0;
};

//! What the parser recognised. ident is a sequence's prefix, intermediates
//! and final byte, a byte each from the highest (Parser::ident()).
class ParserHandler
{
public:
    virtual ~ParserHandler()=default;

    //! codepoints[start, end): printable characters, none below U+0020 and
    //! none in U+007F..U+009F
    virtual void print(const uint32_t *codepoints, size_t start, size_t end)=0;
    //! A C0 or C1 control
    virtual void execute(uint32_t code)=0;
    virtual void csiDispatch(uint32_t ident, const Params &params)=0;
    //! Every ESC sequence but ST (ESC \), which the parser swallows
    virtual void escDispatch(uint32_t ident)=0;
    //! A whole OSC string, its payload UTF-8; id is -1 for one with no
    //! number. Not called for one aborted (CAN, SUB, a non-digit in the
    //! number) or past the payload limit.
    virtual void oscDispatch(int id, const std::string &data)=0;
    //! A whole DCS string, likewise
    virtual void dcsDispatch(uint32_t ident, const Params &params, const std::string &data)=0;
};

class GWENI_EXPORT Parser
{
public:
    //! xterm.js's PAYLOAD_LIMIT, in UTF-16 code units as a JavaScript string
    //! counts them
    static constexpr size_t PayloadLimit=10000000;

    explicit Parser(ParserHandler &handler);

    //! Decodes and parses bytes
    void feed(const char *bytes, size_t size);
    //! Parses codepoints
    void parse(const uint32_t *codepoints, size_t length);
    //! Back to the ground state, dropping a sequence in progress (not the
    //! decoder's split character, as in xterm.js)
    void reset();

    //! The unicode join state of the last printed codepoint, which print()
    //! keeps and the other actions clear (xterm.js's precedingJoinState)
    uint32_t precedingJoinState=0;

    static constexpr uint32_t ident(char final, char prefix=0, char intermediate=0, char intermediate2=0)
    {
        uint32_t value=static_cast<unsigned char>(prefix);

        if(intermediate)
            value=value << 8 | static_cast<unsigned char>(intermediate);
        if(intermediate2)
            value=value << 8 | static_cast<unsigned char>(intermediate2);
        return value << 8 | static_cast<unsigned char>(final);
    }

private:
    enum class OscState : uint8_t
    {
        Start,
        Id,
        Payload,
        Abort
    };

    void clear();
    void oscPut(const uint32_t *codepoints, size_t start, size_t end);
    void oscEnd(bool success);
    void dcsPut(const uint32_t *codepoints, size_t start, size_t end);
    void dcsUnhook(bool success);

    ParserHandler &m_handler;
    Utf8Decoder m_decoder;
    std::vector<uint32_t> m_codepoints;
    uint8_t m_state;
    uint32_t m_collect;
    Params m_params;

    OscState m_oscState;
    int m_oscId;
    std::string m_oscData;
    size_t m_oscUnits;
    bool m_oscHitLimit;

    uint32_t m_dcsIdent;
    Params m_dcsParams;
    std::string m_dcsData;
    size_t m_dcsUnits;
    bool m_dcsHitLimit;
    //! No codepoint has been put since the hook
    bool m_dcsAtStart=false;
};

}//namespace terminal
}//namespace gweni

#endif//_gweni_terminal_parser_h_
