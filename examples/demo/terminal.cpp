/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/terminal.h"

#include "gweni/anim.h"
#include "gweni/controls/button.h"
#include "gweni/controls/label.h"
#include "gweni/controls/segmentedButtons.h"
#include "gweni/platforms/platform.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace gweni
{

namespace
{

const char *const Reset="\x1b[0m";
const char *const Prompt="\x1b[1;32muser@gweni\x1b[0m:\x1b[1;34m~/gweni\x1b[0m$ ";
const char *const SiteUrl="https://caseymcc.github.io/gweni/";
const char *const SourceUrl="https://github.com/caseymcc/gweni";
const char *const DocsUrl="https://github.com/caseymcc/gweni/blob/main/docs/architecture.md";

std::string sgr(const std::string &codes)
{
    return "\x1b["+codes+"m";
}

//! An OSC 8 hyperlink round \p text
std::string link(const std::string &url, const std::string &text)
{
    return "\x1b]8;;"+url+"\x1b\\"+text+"\x1b]8;;\x1b\\";
}

//! A line built from coloured pieces, cut at a width of cells
class Line
{
public:
    explicit Line(int width): m_width(width) {}

    Line &add(const std::string &text, const std::string &codes="")
    {
        std::string kept;
        int cells=0;

        for(size_t i=0; i < text.size() && m_cells+cells < m_width;)
        {
            size_t length=1;
            const unsigned char c=static_cast<unsigned char>(text[i]);

            if(c >= 0xf0)
                length=4;
            else if(c >= 0xe0)
                length=3;
            else if(c >= 0xc0)
                length=2;
            kept+=text.substr(i, length);
            i+=length;
            ++cells;
        }
        if(!codes.empty())
            m_bytes+=sgr(codes)+kept+Reset;
        else
            m_bytes+=kept;
        m_cells+=cells;
        return *this;
    }

    //! Spaces (in \p codes) to \p cells from the start
    Line &padTo(int cells, const std::string &codes="")
    {
        const int spaces=std::min(cells, m_width)-m_cells;

        if(spaces > 0)
            add(std::string(static_cast<size_t>(spaces), ' '), codes);
        return *this;
    }

    Line &fill(const std::string &codes="") { return padTo(m_width, codes); }
    int cells() const { return m_cells; }
    const std::string &bytes() const { return m_bytes; }

private:
    int m_width;
    int m_cells=0;
    std::string m_bytes;
};

std::string repeat(const std::string &piece, int count)
{
    std::string out;

    for(int i=0; i < count; ++i)
        out+=piece;
    return out;
}

//! gweni-top's panel at update \p k: the whole screen inside a box, written
//! line by line as a TUI repaints, so only its changed lines draw anew
std::string panel(int rows, int cols, int k)
{
    const int width=std::max(cols, 24);
    const int inner=width-2;
    const std::string border="36";
    std::string out;
    int row=1;

    auto put=[&](const std::string &bytes)
        {
            out+="\x1b["+std::to_string(row++)+";1H"+bytes;
        };

    {
        Line top(width-1);

        top.add("\u250c\u2500", border).add(" gweni-top ", "1;36").add("\u2500 load 1.42 0.97 0.81 ", border);
        top.add(repeat("\u2500", width), border);
        put(top.bytes()+sgr(border)+"\u2510"+Reset);
    }

    auto boxed=[&](Line &line)
        {
            line.fill();
            put(sgr(border)+"\u2502"+Reset+line.bytes()+sgr(border)+"\u2502"+Reset);
        };

    // eight cores in two columns, each a bar of its load
    const int barWidth=std::max(4, inner/2-12);

    for(int pair=0; pair < 4; ++pair)
    {
        Line line(inner);

        for(int half=0; half < 2; ++half)
        {
            const int core=pair*2+half;
            const int load=(core*37+k*23+(core%3)*k*11)%97+3;
            const int filled=load*barWidth/100;
            const std::string colour=load > 80?"31":load > 50?"33":"32";

            line.padTo(half*(inner/2)+1);
            line.add(std::to_string(core), "36").add(" [");
            line.add(repeat("\u2588", filled), colour).add(std::string(static_cast<size_t>(barWidth-filled), ' '));
            line.add(std::string(load < 10?"  ":" ")+std::to_string(load)+"%]", "2");
        }
        boxed(line);
    }
    {
        Line line(inner);
        const int used=38+k*3;
        const int filled=used*(inner-20)/100;

        line.add(" Mem", "36").add(" [").add(repeat("\u2588", filled), "32");
        line.add(std::string(static_cast<size_t>(std::max(0, inner-20-filled)), ' '));
        line.add(" "+std::to_string(used*16/100)+".0G/16.0G]", "2");
        boxed(line);
    }
    {
        Line line(inner);

        boxed(line);
    }
    {
        Line line(inner);

        line.add("    PID USER       CPU%  MEM%   TIME+   COMMAND", "30;42").fill("30;42");
        boxed(line);
    }

    const char *const commands[]={"ControlTest --control TerminalDemo", "cmake --build build -j", "bash", "less AGENTS.md",
        "claude", "node tests/web/run.mjs", "ctest -LE gpu", "vim terminal.cpp"};
    const int body=rows-row-1;

    for(int i=0; i < body; ++i)
    {
        Line line(inner);
        const int p=i%8;
        const int cpu=(p*29+k*17*(p%2?1:3))%100;
        const std::string pid=std::to_string(1200+p*317+i/8);

        line.add(std::string(static_cast<size_t>(7-static_cast<int>(pid.size())), ' ')+pid+" ");
        line.add(p%3 == 0?"root     ":"user     ", p%3 == 0?"31":"");
        line.add("  "+std::string(cpu < 10?" ":"")+std::to_string(cpu)+".0 ", cpu > 60?"1;31":"");
        line.add("  "+std::to_string(1+p%5)+"."+std::to_string(p*3%10)+"  ");
        line.add(" 0:"+std::string(k+p < 10?"0":"")+std::to_string(k+p)+".42  ");
        line.add(i < 8?commands[p]:"[kworker]", i == 1?"1":p == 4?"1;35":"");
        boxed(line);
    }
    put(sgr(border)+"\u2514"+repeat("\u2500", width-2)+"\u2518"+Reset);

    {
        Line keys(width);

        keys.add("F1", "1").add("Help  ", "30;46").add("F2", "1").add("Setup ", "30;46");
        keys.add("F6", "1").add("Sort  ", "30;46").add("F10", "1").add("Quit  ", "30;46").fill("30;46");
        put(keys.bytes());
    }
    return out;
}

//! Claude Code's live region: a spinner line (or none), a blank line, the
//! input box and its status line, the cursor left in the box after "> "
std::string liveRegion(int cols, int tick, bool spinning)
{
    const int width=std::max(24, std::min(cols-1, 76));
    const std::string orange="38;2;215;119;87";
    const std::string grey="38;5;244";
    const char *const spinner[]={"\u00b7", "\u2722", "\u2733", "\u2736", "\u273b", "\u273d"};
    std::string out;

    if(spinning)
    {
        Line line(width);
        const int tenths=12+tick*3;

        line.add(spinner[tick%6], orange).add(" Testing\u2026 ", orange);
        line.add("("+std::to_string(tick/10+1)+"s \u00b7 \u2193 "+std::to_string(tenths/10)+"."+std::to_string(tenths%10)
            +"k tokens \u00b7 esc to interrupt)", grey);
        out+=line.bytes()+"\r\n\r\n";
    }
    out+=sgr(grey)+"\u256d"+repeat("\u2500", width-2)+"\u256e"+Reset+"\r\n";
    out+=Line(width).add("\u2502", grey).add(" > ").padTo(width-1).add("\u2502", grey).bytes()+"\r\n";
    out+=sgr(grey)+"\u2570"+repeat("\u2500", width-2)+"\u256f"+Reset+"\r\n";

    Line status(width);

    status.add("  \u23f5\u23f5 accept edits on", "38;2;175;135;255").add(" (shift+tab to cycle)", grey);
    status.padTo(width-19).add("\u29c9 3 lines selected", grey);
    out+=status.bytes();
    // into the box, after its "> "
    out+="\x1b[2A\x1b[5G";
    return out;
}

//! From the cursor in the box back to the live region's first line, erasing
//! it and everything below
std::string eraseRegion(bool spinning)
{
    return spinning?"\x1b[3A\r\x1b[J":"\x1b[1A\r\x1b[J";
}

// The animation playing the script. It waits for the next step's time, and
// while the demo is hidden for ever: its show marks the canvas, and the next
// frame runs it.
class ScriptAnimation: public anim::Animation
{
public:
    void think() override
    {
        static_cast<TerminalDemo *>(m_control)->play();
    }

    double nextThinkTime() const override
    {
        if(!m_control->visible())
            return std::numeric_limits<double>::infinity();
        return static_cast<TerminalDemo *>(m_control)->nextStepTime();
    }
};

}//namespace

const std::vector<TerminalDemo::Step> &TerminalDemo::script()
{
    static const std::vector<Step> steps=[]()
        {
            std::vector<Step> s;

            auto text=[&s](double at, const std::string &bytes)
                {
                    s.push_back({at, [bytes](int, int) { return bytes; }});
                };
            // a command typed at 30 characters a second, then its Return
            auto type=[&](double at, const std::string &command)
                {
                    for(size_t i=0; i < command.size(); ++i)
                        text(at+static_cast<double>(i)/30.0, command.substr(i, 1));
                    const double end=at+static_cast<double>(command.size())/30.0+0.1;

                    text(end, "\r\n");
                    return end;
                };

            // a session already under way
            text(0.0, std::string(Prompt)+"ls --color\r\n"
                "CMakeLists.txt  README.md  \x1b[1;34mbench\x1b[0m  \x1b[1;34mdocs\x1b[0m  \x1b[1;34mexamples\x1b[0m  "
                "\x1b[1;32mgenerate.sh\x1b[0m  \x1b[1;34minclude\x1b[0m  \x1b[1;34mresources\x1b[0m  "
                "\x1b[1;34msource\x1b[0m  \x1b[1;34mtests\x1b[0m\r\n"
                +Prompt+"git log --oneline -4\r\n"
                "\x1b[33mb358d40e\x1b[0m (\x1b[1;36mHEAD -> \x1b[1;32mterminal\x1b[0m) Terminal: mouse reporting, links and the IME\r\n"
                "\x1b[33mc6eafa0f\x1b[0m Terminal: selection, copy and the context menu\r\n"
                "\x1b[33mabc99908\x1b[0m Terminal: keys, paste and focus reports\r\n"
                "\x1b[33ma4b5af69\x1b[0m (\x1b[31morigin/main\x1b[0m) Fonts: the mono family's four faces\r\n"
                +Prompt);

            // a test run, its progress line redrawn in place
            double t=type(0.5, "ctest -LE gpu -j16");

            text(t+0.05, "Test project /home/user/gweni/build\r\n");
            for(int i=0; i < 8; ++i)
            {
                const int done=300*(i+1)+59*i;

                text(t+0.15+0.08*i, "\r\x1b[K\x1b[2m["+std::to_string(done)+"/2459]\x1b[0m unit:Terminal "
                    +(i%2?"input":"selection")+" ... \x1b[32mPassed\x1b[0m");
            }
            text(t+0.85, "\r\x1b[K\x1b[1;32m100% tests passed\x1b[0m, 0 tests failed out of 2459\r\n\r\n"
                "Total Test time (real) =  41.27 sec\r\n"+std::string(Prompt));

            t=type(t+1.1, "cat NOTES");
            text(t+0.05, "The site is at "+sgr("4;34")+link(SiteUrl, SiteUrl)+Reset+", the source at "
                +sgr("4;34")+link(SourceUrl, "github.com/caseymcc/gweni")+Reset+".\r\n"+Prompt);

            // a full-screen panel on the alternate screen, updated in place
            t=type(t+0.35, "gweni-top");
            s.push_back({t+0.05, [](int rows, int cols)
                {
                    return "\x1b[?1049h\x1b[?25l\x1b[H\x1b[2J"+panel(rows, cols, 0);
                }});
            for(int k=1; k < 4; ++k)
                s.push_back({t+0.05+0.4*k, [k](int rows, int cols) { return panel(rows, cols, k); }});
            text(t+1.65, std::string("\x1b[?25h\x1b[?1049l")+Prompt);

            // an agent's session: its welcome box, tool calls and a live region
            t=type(t+1.95, "claude");
            s.push_back({t+0.05, [](int, int cols)
                {
                    const int width=std::max(24, std::min(cols-1, 60));
                    const std::string orange="38;2;215;119;87";
                    const std::string grey="38;5;244";
                    std::string out=sgr(orange)+"\u256d"+repeat("\u2500", width-2)+"\u256e"+Reset+"\r\n";
                    const std::string lines[]={"\u273b Welcome to Claude Code!", "",
                        "  /help for help, /status for your current setup", "", "  cwd: /home/user/gweni"};

                    for(const std::string &line : lines)
                    {
                        Line boxed(width);

                        boxed.add("\u2502", orange).add(" ");
                        if(!line.empty() && line[0] != ' ')
                            boxed.add(line.substr(0, 3), orange).add(line.substr(3), "1");
                        else
                            boxed.add(line, grey);
                        boxed.padTo(width-1).add("\u2502", orange);
                        out+=boxed.bytes()+"\r\n";
                    }
                    out+=sgr(orange)+"\u2570"+repeat("\u2500", width-2)+"\u256f"+Reset+"\r\n\r\n";
                    out+=sgr(grey)+" Tips: \u23f8 plan mode, \u23f5\u23f5 auto-accept edits, \u29c9 the IDE's selection"
                        +Reset+"\r\n\r\n";
                    return out;
                }});
            text(t+0.35, sgr("38;5;246")+"> add a terminal control to gweni"+Reset+"\r\n\r\n");
            text(t+0.65, "\u23fa I'll read the emulator's interface first, then wire the control to it.\r\n\r\n");
            text(t+0.95, sgr("32")+"\u23fa"+Reset+" "+sgr("1")+"Read"+Reset+"(include/gweni/terminal/emulator.h)\r\n"
                "  \u23bf  Read "+sgr("1")+"412"+Reset+" lines "+sgr("2")+"(ctrl+r to expand)"+Reset+"\r\n\r\n");
            text(t+1.3, sgr("32")+"\u23fa"+Reset+" "+sgr("1")+"Update"+Reset+"(examples/demo/terminal.cpp)\r\n"
                "  \u23bf  Updated "+sgr("1")+"examples/demo/terminal.cpp"+Reset+" with "+sgr("1")+"1"+Reset
                +" addition and "+sgr("1")+"1"+Reset+" removal\r\n"
                "       "+sgr("2")+"311"+Reset+"   "+sgr("48;2;94;29;37")+"-    m_terminal->feed(sampleStream());"+Reset+"\r\n"
                "       "+sgr("2")+"311"+Reset+"   "+sgr("48;2;30;70;40")+"+    replay();"+Reset+"\r\n\r\n");
            text(t+1.7, sgr("32")+"\u23fa"+Reset+" "+sgr("1")+"Bash"+Reset+"(ctest --test-dir build -LE gpu)\r\n");

            // the live region: its spinner redrawn ten times a second
            const double live=t+1.8;
            const int ticks=16;

            s.push_back({live, [](int, int cols) { return liveRegion(cols, 0, true); }});
            for(int tick=1; tick < ticks; ++tick)
            {
                s.push_back({live+0.1*tick, [tick](int, int cols)
                    {
                        return eraseRegion(true)+liveRegion(cols, tick, true);
                    }});
            }
            s.push_back({live+0.1*ticks+0.2, [](int, int cols)
                {
                    return eraseRegion(true)+"  \u23bf  "+sgr("32")+"100% tests passed"+Reset
                        +", 0 tests failed out of 2459\r\n\r\n"
                        "\u23fa All 2459 tests pass \u2705 The control's write-up is in "+sgr("4;34")
                        +link(DocsUrl, "docs/architecture.md")+Reset+".\r\n\r\n"+liveRegion(cols, 0, false);
                }});
            return s;
        }();

    return steps;
}

double TerminalDemo::scriptLength()
{
    return script().back().at;
}

GWENI_CONTROL_CONSTRUCTOR(TerminalDemo)
{
    setDock(DockPosition::Center);
    setPadding(Padding(8, 8, 8, 8));

    controls::Base *bar=newChild<controls::Base>();

    bar->setDock(DockPosition::Top);
    bar->setHeight(24);
    bar->setMargin(Margin(0, 0, 0, 6));

    controls::Label *caption=bar->newChild<controls::Label>();

    caption->setText("Palette");
    caption->setDock(DockPosition::Left);
    caption->setTextAlignment(Alignment::Left|Alignment::CenterV);
    caption->setMargin(Margin(0, 0, 6, 0));

    m_palettes=bar->newChild<controls::SegmentedButtons>();
    m_palettes->setDock(DockPosition::Left);
    m_palettes->addSegment("Theme");
    m_palettes->addSegment("Solarized");
    m_palettes->addSegment("xterm");
    m_palettes->onSelectionChange.add(this, &TerminalDemo::onPalette);

    controls::Button *replayButton=bar->newChild<controls::Button>();

    replayButton->setText("Replay");
    replayButton->setDock(DockPosition::Left);
    replayButton->setWidth(70);
    replayButton->setMargin(Margin(10, 0, 0, 0));
    replayButton->onPressCaller.add(this, &TerminalDemo::onReplay);

    m_status=bar->newChild<controls::Label>();
    m_status->setDock(DockPosition::Center);
    m_status->setTextAlignment(Alignment::Left|Alignment::CenterV);
    m_status->setMargin(Margin(12, 0, 0, 0));
    m_status->setText("Links open in the browser");
    m_status->makeColorDark();

    m_terminal=newChild<controls::Terminal>();
    m_terminal->setName("TerminalDemoTerminal");
    m_terminal->setDock(DockPosition::Center);
    m_terminal->onLinkClicked.add(this, &TerminalDemo::onLink);

    m_hidden=!visible();
    replay();
}

void TerminalDemo::replay()
{
    const double now=platform::getTimeInSeconds();

    anim::cancel(this);
    m_terminal->reset();
    m_start=now;
    m_hiddenAt=now;
    m_next=0;
    m_playing=true;
    m_started=false;
    anim::add(this, new ScriptAnimation());
}

void TerminalDemo::stopScript()
{
    anim::cancel(this);
    m_playing=false;
    m_terminal->reset();
}

void TerminalDemo::onVisibleChanged()
{
    const double now=platform::getTimeInSeconds();

    if(!visible())
    {
        m_hidden=true;
        m_hiddenAt=now;
    }
    else if(m_hidden)
    {
        // the time hidden is not the script's
        m_hidden=false;
        m_start+=now-m_hiddenAt;
    }
}

double TerminalDemo::nextStepTime() const
{
    if(!m_playing || m_next >= script().size())
        return std::numeric_limits<double>::infinity();
    // waiting for the terminal's first layout: every frame
    if(!m_started)
        return -std::numeric_limits<double>::infinity();
    return m_start+script()[m_next].at;
}

void TerminalDemo::play()
{
    const std::vector<Step> &steps=script();

    if(!m_playing || m_hidden)
        return;
    // the script starts once the terminal has its grid, so what it writes is
    // laid out at the grid's width (the terminal does not reflow)
    if(!m_started)
    {
        if(m_terminal->getGridCols() <= 0)
            return;
        m_started=true;
        m_start=platform::getTimeInSeconds();
    }

    const double elapsed=platform::getTimeInSeconds()-m_start;
    std::string bytes;

    while(m_next < steps.size() && steps[m_next].at <= elapsed)
        bytes+=steps[m_next++].write(m_terminal->getGridRows(), m_terminal->getGridCols());
    if(!bytes.empty())
        m_terminal->feed(bytes);
    if(m_next >= steps.size())
    {
        m_playing=false;
        anim::cancel(this);
    }
}

controls::TerminalPalette TerminalDemo::palette(int index)
{
    controls::TerminalPalette palette;

    if(index == 1)
    {
        // Solarized Dark
        const Color ansi[16]={Color(7, 54, 66), Color(220, 50, 47), Color(133, 153, 0), Color(181, 137, 0),
            Color(38, 139, 210), Color(211, 54, 130), Color(42, 161, 152), Color(238, 232, 213),
            Color(0, 43, 54), Color(203, 75, 22), Color(88, 110, 117), Color(101, 123, 131),
            Color(131, 148, 150), Color(108, 113, 196), Color(147, 161, 161), Color(253, 246, 227)};

        std::copy(ansi, ansi+16, palette.ansi);
        palette.foreground=Color(131, 148, 150);
        palette.background=Color(0, 43, 54);
        palette.cursor=Color(147, 161, 161);
        palette.cursorText=Color(0, 43, 54);
        palette.selection=Color(7, 54, 66);
    }
    else
    {
        // xterm's own
        const Color ansi[16]={Color(0, 0, 0), Color(205, 0, 0), Color(0, 205, 0), Color(205, 205, 0),
            Color(0, 0, 238), Color(205, 0, 205), Color(0, 205, 205), Color(229, 229, 229),
            Color(127, 127, 127), Color(255, 0, 0), Color(0, 255, 0), Color(255, 255, 0),
            Color(92, 92, 255), Color(255, 0, 255), Color(0, 255, 255), Color(255, 255, 255)};

        std::copy(ansi, ansi+16, palette.ansi);
        palette.foreground=Color(229, 229, 229);
        palette.background=Color(0, 0, 0);
        palette.cursor=Color(229, 229, 229);
        palette.cursorText=Color(0, 0, 0);
        palette.selection=Color(70, 70, 110);
    }
    return palette;
}

void TerminalDemo::onPalette(event::Info)
{
    const int index=m_palettes->getSelectedIndex();

    if(index <= 0)
        m_terminal->clearPalette();
    else
        m_terminal->setPalette(palette(index));
}

void TerminalDemo::onReplay(event::Info)
{
    replay();
}

void TerminalDemo::onLink(event::Info info)
{
    const String url=info.string;

    platform::openUrl(url);
    m_status->setText("Opened "+url);
}

}//namespace gweni
