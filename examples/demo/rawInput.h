/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_raw_input_example_h_
#define _gweni_raw_input_example_h_

#include <gweni/controls/label.h>

#include <array>
#include <string>

namespace gweni
{
namespace controls
{
class TextBox;
}

//! The pad of RawInputDemo: a Label that asks for raw keys
//! (Base::wantsRawKeys, docs/architecture.md -> "The raw key path") and
//! takes every key, the mouse's three buttons, the wheel and the right press
//! (no context menu opens on it). Its text is the last press, written as a
//! script names it ("f1", "ctrl+c", "alt+x", "insert", "middle x1", "left
//! x3"), so ControlTest's --expect-text reads it; every event goes to its
//! demo's log too.
class RawInputPad: public controls::Label
{
public:
    GWENI_CONTROL(RawInputPad, controls::Label);

public:
    bool wantsRawKeys() const override { return true; }
    bool onRawKey(const RawKeyEvent &event) override;
    bool onChar(UnicodeChar c) override;

    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseClickRight(int x, int y, bool down) override;
    void onMouseClickMiddle(int x, int y, bool down) override;
    void onMouseDoubleClickLeft(int x, int y) override;
    void onMouseDoubleClickRight(int x, int y) override;
    bool onMouseWheeled(int delta) override;
    bool onMouseWheeledH(int delta) override;
    bool takesRightPress() const override { return true; }

    //! \p mods (rawkeys::Mod* bits) as a chord's prefix: "ctrl+shift+".
    static std::string modifierPrefix(int mods);

private:
    void button(int button, bool down);
    void log(const std::string &line);
};

//! What a control that asks for raw input gets: a pad (RawInputPad) to
//! click and type on, a log of its last events, and a TextBox beside it that
//! does not ask, for comparison (ControlTest's --list, not the shell; the
//! web_input check drives both).
class RawInputDemo: public controls::Base
{
public:
    GWENI_CONTROL(RawInputDemo, controls::Base);

public:
    static constexpr int LogLines=8;

    RawInputPad *pad() const { return m_pad; }
    controls::TextBox *textBox() const { return m_textBox; }

    //! The newest event at the bottom, the oldest dropped.
    void log(const std::string &line);

private:
    RawInputPad *m_pad=nullptr;
    controls::TextBox *m_textBox=nullptr;
    std::array<controls::Label *, LogLines> m_log={};
};

}//namespace gweni

#endif//_gweni_raw_input_example_h_
