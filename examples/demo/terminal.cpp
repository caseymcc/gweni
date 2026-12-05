/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/terminal.h"

#include <string>

namespace gweni
{

std::string TerminalDemo::sampleStream()
{
    std::string out="\x1b[1mgweni terminal\x1b[0m: colours and attributes\r\n\r\n";

    // the 16 colours on the default background, then as backgrounds
    for(int i=0; i < 16; ++i)
        out+="\x1b["+std::to_string(i < 8?30+i:90+i-8)+"m "+(i < 10?" ":"")+std::to_string(i)+" ";
    out+="\x1b[0m\r\n";
    for(int i=0; i < 16; ++i)
        out+="\x1b["+std::to_string(i < 8?40+i:100+i-8)+"m "+(i < 10?" ":"")+std::to_string(i)+" ";
    out+="\x1b[0m\r\n\r\n";

    out+="\x1b[1mbold\x1b[0m \x1b[2mdim\x1b[0m \x1b[3mitalic\x1b[0m \x1b[4munderline\x1b[0m "
        "\x1b[4:2mdouble\x1b[0m \x1b[9mstrike\x1b[0m \x1b[53moverline\x1b[0m \x1b[7minverse\x1b[0m "
        "hidden:[\x1b[8msecret\x1b[0m] \x1b[1;31mbold red\x1b[0m \x1b[2;32mdim green\x1b[0m\r\n"
        "\x1b[1mbold\x1b[0m \x1b[3mitalic\x1b[0m \x1b[1;3mbold italic\x1b[0m, and the symbols "
        "\u23FA \u23BF \u23F5 \u23F8 \u29C9 \u2705 (\u23FA Read file  \u23BF done  \u2705 ok)\r\n\r\n";

    // the cube's six planes side by side, then the greys
    for(int g=0; g < 6; ++g)
    {
        for(int r=0; r < 6; ++r)
        {
            for(int b=0; b < 6; ++b)
                out+="\x1b[48;5;"+std::to_string(16+36*r+6*g+b)+"m ";
            out+="\x1b[0m ";
        }
        out+="\r\n";
    }
    for(int i=232; i < 256; ++i)
        out+="\x1b[48;5;"+std::to_string(i)+"m  ";
    out+="\x1b[0m\r\n";
    // a 24-bit ramp
    for(int i=0; i < 48; ++i)
        out+="\x1b[48;2;"+std::to_string(i*255/47)+";"+std::to_string(128)+";"+std::to_string(255-i*255/47)+"m ";
    out+="\x1b[0m\r\n\r\n";

    out+="\x1b[32muser@gweni\x1b[0m:\x1b[34m~/project\x1b[0m$ ls --color\r\n"
        "\x1b[1;34msrc\x1b[0m  \x1b[1;34mtests\x1b[0m  CMakeLists.txt  \x1b[1;32mbuild.sh\x1b[0m  README.md\r\n"
        "\x1b[32muser@gweni\x1b[0m:\x1b[34m~/project\x1b[0m$ echo hello";
    return out;
}

GWENI_CONTROL_CONSTRUCTOR(TerminalDemo)
{
    setDock(DockPosition::Center);
    setPadding(Padding(8, 8, 8, 8));

    m_terminal=newChild<controls::Terminal>();
    m_terminal->setName("TerminalDemoTerminal");
    m_terminal->setDock(DockPosition::Center);
    m_terminal->feed(sampleStream());
}

}//namespace gweni
