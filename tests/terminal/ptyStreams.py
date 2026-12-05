#!/usr/bin/env python3
# Gweni
# Copyright (c) 2010 Facepunch Studios
# MIT License, see LICENSE
#
# Makes the parity harness's streams of real programs (tests/terminal/
# parity.mjs): each run in a pty of 24 x 80 with TERM=xterm-256color, its
# output kept as the reads gave it (each read one chunk of the stream file,
# tests/terminal/stream.mjs's format), with a checkpoint each time it has
# settled (written nothing for a moment) after a step of its script:
# - less: less -R over a file of colours, attributes, wide characters and
#   long lines, paged down, back, searched, to the end and the start;
# - bash: an interactive bash with a fixed prompt running a scripted
#   session: coloured printf and ls, a long wrapping line, wide characters,
#   tput moves, a loop scrolling into the scrollback, clear (ED 3);
# - htop: a Python curses screen like htop's: meters, a header in colour
#   pairs, a process table redrawn over frames, box drawing;
# - vim: a Python curses screen like vim's: a text buffer scrolled with a
#   scroll region, lines inserted and deleted, a reverse status line;
# - vim_il: the same with a terminfo that has no scroll region (csr), so
#   ncurses inserts and deletes lines with IL and DL.
# Both emulators get the same bytes, so they need not be the same from one
# image to the next. Run as: ptyStreams.py <out dir> [name ...]

import fcntl
import os
import select
import signal
import struct
import subprocess
import sys
import tempfile
import termios
import time

ROWS = 24
COLS = 80
SETTLE = 0.25
STEP_TIMEOUT = 10.0


class Stream:
    def __init__(self, rows, cols):
        self.parts = [f'gweni-terminal-stream 1\nsize {rows} {cols}\n'.encode()]
        self.checkpoints = 0

    def chunk(self, data):
        self.parts.append(f'chunk {len(data)}\n'.encode() + data + b'\n')

    def checkpoint(self, label):
        self.parts.append(f'checkpoint {label}\n'.encode())
        self.checkpoints += 1

    def write(self, path):
        with open(path, 'wb') as f:
            f.write(b''.join(self.parts))


class Pty:
    """A program in a pty of ROWS x COLS, its reads kept as chunks"""

    def __init__(self, argv, env, cwd):
        self.master, slave = os.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', ROWS, COLS, 0, 0))
        self.process = subprocess.Popen(argv, stdin=slave, stdout=slave, stderr=slave, env=env, cwd=cwd,
                                        start_new_session=True, preexec_fn=lambda: fcntl.ioctl(0, termios.TIOCSCTTY, 0))
        os.close(slave)
        self.stream = Stream(ROWS, COLS)

    def settle(self, label, timeout=STEP_TIMEOUT):
        """Reads until nothing comes for SETTLE seconds, then a checkpoint"""
        end = time.monotonic() + timeout
        last = time.monotonic()
        got = False
        while time.monotonic() < end:
            ready, _, _ = select.select([self.master], [], [], 0.05)
            if ready:
                try:
                    data = os.read(self.master, 4096)
                except OSError:
                    break
                if not data:
                    break
                self.stream.chunk(data)
                last = time.monotonic()
                got = True
            elif time.monotonic()-last > SETTLE and (got or time.monotonic()-last > 2*SETTLE):
                break
        self.stream.checkpoint(label)

    def send(self, data, label):
        os.write(self.master, data)
        self.settle(label)

    def close(self):
        try:
            self.process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(self.process.pid, signal.SIGKILL)
            self.process.wait()
        # drain what is left
        while True:
            ready, _, _ = select.select([self.master], [], [], 0.05)
            if not ready:
                break
            try:
                data = os.read(self.master, 4096)
            except OSError:
                break
            if not data:
                break
            self.stream.chunk(data)
        self.stream.checkpoint('exit')
        os.close(self.master)


def environment(home):
    return {'TERM': 'xterm-256color', 'LANG': 'C.UTF-8', 'LC_ALL': 'C.UTF-8', 'HOME': home, 'PATH': '/usr/bin:/bin',
            'LESSHISTFILE': '-', 'LESS': '', 'COLUMNS': str(COLS), 'LINES': str(ROWS)}


def colouredText():
    lines = []
    for i in range(120):
        colour = 31+i % 7
        lines.append(f'\x1b[{colour}mline {i:3}\x1b[0m \x1b[1mbold\x1b[0m \x1b[4munder\x1b[0m '
                     f'\x1b[38;5;{i % 256}m256\x1b[0m \x1b[48;2;{i};{2*i % 256};40mrgb\x1b[0m '
                     f'中文 {i} é́ ' + ('long ' * (i % 25)))
    return '\n'.join(lines)+'\n'


def lessStream(work):
    path = os.path.join(work, 'coloured.txt')
    with open(path, 'w') as f:
        f.write(colouredText())
    p = Pty(['less', '-R', path], environment(work), work)
    p.settle('start')
    for keys, label in [(b' ', 'page down'), (b'jjj', 'three lines'), (b'b', 'page back'), (b'/line 7\r', 'search'),
                        (b'n', 'next match'), (b'G', 'end'), (b'g', 'start'), (b'q', 'quit')]:
        p.send(keys, label)
    p.close()
    return p.stream


BASH_SESSION = [
    "printf '\\e[1;32mgreen\\e[0m \\e[38;5;208morange\\e[0m \\e[48;2;20;40;200m rgb \\e[0m\\n'",
    "mkdir -p d/sub && touch d/a.txt d/b.sh && chmod +x d/b.sh && ln -sf a.txt d/link && ls --color=always -l --time-style=+ d | sed 's/ [0-9][0-9]* [a-z]* [a-z]* / /'",
    "printf '%0.s0123456789' $(seq 1 25); echo",
    "echo '中文字符 and é and a wide ✓ mark'",
    "tput cup 5 10; printf 'here'; tput cup 20 0",
    "for i in $(seq 1 40); do echo \"row $i $(printf '%*s' $i '' | tr ' ' '=')\"; done",
    "printf '\\e]0;bash title\\a'; echo titled",
    "clear",
    "printf 'after clear\\n'",
]


def bashStream(work):
    env = environment(work)
    env['PS1'] = 'gweni$ '
    env['PROMPT_COMMAND'] = ''
    p = Pty(['bash', '--norc', '--noprofile', '-i'], env, work)
    p.settle('start')
    for i, command in enumerate(BASH_SESSION):
        p.send(command.encode()+b'\r', f'command {i}')
    p.send(b'exit\r', 'exit command')
    p.close()
    return p.stream


HTOP = r'''
import curses, sys
frames = int(sys.argv[1])

def main(screen):
    curses.start_color()
    curses.use_default_colors()
    for i, (fg, bg) in enumerate([(curses.COLOR_GREEN, -1), (curses.COLOR_RED, -1), (curses.COLOR_BLACK, curses.COLOR_CYAN),
                                  (curses.COLOR_YELLOW, curses.COLOR_BLUE), (curses.COLOR_WHITE, curses.COLOR_RED)], 1):
        curses.init_pair(i, fg, bg)
    curses.curs_set(0)
    rows, cols = screen.getmaxyx()
    for frame in range(frames):
        for cpu in range(4):
            used = (frame*7+cpu*13) % 40
            screen.addstr(cpu, 0, f'{cpu:2}[', curses.A_BOLD)
            screen.addstr(cpu, 4, '|'*used, curses.color_pair(1))
            screen.addstr(cpu, 4+used, ' '*(40-used))
            screen.addstr(cpu, 44, f'{used*2.5:5.1f}%]')
        screen.addstr(5, 0, f' Tasks: {80+frame} total, {frame % 5} running'.ljust(cols-1))
        screen.addstr(7, 0, '  PID USER      PRI  NI  VIRT   RES S CPU% MEM%  Command'.ljust(cols-1), curses.color_pair(3))
        for row in range(8, rows-2):
            pid = 1000+(row*31+frame*3) % 500
            cpu = (row*frame) % 100
            attr = curses.color_pair(2) if cpu > 80 else 0
            line = f'{pid:5} user       20   0 {row*123:5}M {row*7:4}M S {cpu:4.1f} {row/3:4.1f}  /usr/bin/prog{row}'
            screen.addstr(row, 0, line[:cols-1], attr)
        screen.addstr(rows-1, 0, 'F1Help  F2Setup F3Search F9Kill  F10Quit'.ljust(cols-1), curses.color_pair(4))
        screen.border()
        screen.refresh()
        screen.getch()
    screen.addstr(10, 20, ' Kill 1234? ', curses.color_pair(5) | curses.A_BOLD)
    win = curses.newwin(6, 30, 12, 25)
    win.box()
    win.addstr(2, 2, 'a dialog over it')
    win.refresh()
    win.getch()

curses.wrapper(main)
'''

VIM = r'''
import curses, sys

def main(screen):
    curses.start_color()
    curses.init_pair(1, curses.COLOR_BLUE, curses.COLOR_BLACK)
    curses.init_pair(2, curses.COLOR_YELLOW, curses.COLOR_BLACK)
    rows, cols = screen.getmaxyx()
    text = [f'{i:4} def function_{i}(arg): return arg * {i}  # comment {"x"*(i % 30)}' for i in range(200)]
    body = curses.newwin(rows-1, cols, 0, 0)
    body.scrollok(True)
    body.idlok(True)
    status = curses.newwin(1, cols, rows-1, 0)
    def show(top):
        for row in range(rows-1):
            body.move(row, 0)
            body.clrtoeol()
            line = text[top+row] if top+row < len(text) else '~'
            body.addstr(row, 0, line[:cols-1], curses.color_pair(1) if line == '~' else 0)
        body.refresh()
    def bar(message):
        status.erase()
        status.addstr(0, 0, message.ljust(cols-1)[:cols-1], curses.A_REVERSE)
        status.refresh()
    top = 0
    show(top)
    bar('"file.py" 200L')
    for step in range(30):
        # scroll down a line with the scroll region, as vim does with idlok
        body.scroll(1)
        top += 1
        body.addstr(rows-2, 0, text[top+rows-2][:cols-1])
        body.refresh()
        bar(f'line {top}')
        if step % 10 == 9:
            status.getch()
    for step in range(5):
        body.scroll(-1)
        top -= 1
        body.addstr(0, 0, text[top][:cols-1])
        body.refresh()
    status.getch()
    # insert and delete lines in the middle
    body.move(5, 0)
    body.insertln()
    body.addstr(5, 0, 'an inserted line', curses.color_pair(2) | curses.A_BOLD)
    body.refresh()
    body.move(10, 0)
    body.deleteln()
    body.refresh()
    body.move(3, 0)
    body.insdelln(3)
    body.refresh()
    body.move(3, 0)
    body.insdelln(-2)
    body.refresh()
    status.getch()
    bar('-- INSERT --')
    body.move(12, 10)
    body.insstr('typed ')
    body.refresh()
    status.getch()

curses.wrapper(main)
'''


def withoutScrollRegion(work, env):
    """env with a TERMINFO of xterm-256color less csr (DECSTBM), so ncurses
    moves lines with IL and DL (il, il1, dl, dl1) instead"""
    entry = subprocess.run(['infocmp', '-x', 'xterm-256color'], capture_output=True, text=True, check=True).stdout
    entry = '\n'.join(','.join(f for f in line.split(',') if not f.strip().startswith('csr=')) for line in entry.split('\n'))
    path = os.path.join(work, 'xterm-256color.src')
    with open(path, 'w') as f:
        f.write(entry)
    terminfo = os.path.join(work, 'terminfo')
    subprocess.run(['tic', '-x', '-o', terminfo, path], check=True, capture_output=True)
    env = dict(env)
    env['TERMINFO'] = terminfo
    return env


def cursesStream(work, name, source, keys, args=(), env=None):
    """The program's screens: it waits for a key after each, which the
    driver sends once the screen has settled"""
    path = os.path.join(work, name+'.py')
    with open(path, 'w') as f:
        f.write(source)
    p = Pty([sys.executable, path, *args], env or environment(work), work)
    p.settle('start')
    for i in range(keys):
        p.send(b'x', f'screen {i}')
    p.close()
    return p.stream


STREAMS = {
    'less': lessStream,
    'bash': bashStream,
    'htop': lambda work: cursesStream(work, 'htop', HTOP, 9, ['8']),
    'vim': lambda work: cursesStream(work, 'vim', VIM, 6),
    'vim_il': lambda work: cursesStream(work, 'vim', VIM, 6, env=withoutScrollRegion(work, environment(work))),
}


def main():
    if len(sys.argv) < 2:
        print('usage: ptyStreams.py <out dir> [name ...]', file=sys.stderr)
        return 2
    out = sys.argv[1]
    names = sys.argv[2:] or list(STREAMS)
    os.makedirs(out, exist_ok=True)
    for name in names:
        with tempfile.TemporaryDirectory() as work:
            stream = STREAMS[name](work)
        path = os.path.join(out, f'pty_{name}.stream')
        stream.write(path)
        print(path)
    return 0


if __name__ == '__main__':
    sys.exit(main())
