/*
 *  Gweni - the raw keys' names (gweni/platforms/inputEvent.h).
 *
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/platforms/inputEvent.h>

namespace gweni
{
namespace rawkeys
{

namespace
{

// In rawkeys:: order: tests/unit/rawKeys.cpp checks every one is named, once,
// and that --key takes the name for that key.
const char *const Names[]=
{
    "unknown",
    "space", "apostrophe", "comma", "minus", "period", "slash",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "semicolon", "equal",
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
    "left-bracket", "backslash", "right-bracket", "grave",
    "world-1", "world-2",
    "escape", "return", "tab", "backspace", "insert", "delete",
    "right", "left", "down", "up",
    "pageup", "pagedown", "home", "end",
    "caps-lock", "scroll-lock", "num-lock", "print-screen", "pause",
    "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10", "f11", "f12",
    "kp-0", "kp-1", "kp-2", "kp-3", "kp-4", "kp-5", "kp-6", "kp-7", "kp-8", "kp-9",
    "kp-decimal", "kp-divide", "kp-multiply", "kp-subtract", "kp-add", "kp-enter", "kp-equal",
    "shift", "control", "alt", "command",
    "right-shift", "right-control", "right-alt", "right-command",
    "menu",
};

static_assert(sizeof(Names)/sizeof(Names[0]) == Count, "a name for every raw key");

}//namespace

const char *name(int key)
{
    if(key <= Unknown || key >= Count)
        return Names[Unknown];
    return Names[key];
}

}//namespace rawkeys
}//namespace gweni
