// Gweni
// Copyright (c) 2010 Facepunch Studios
// MIT License, see LICENSE
//
// The parity harness's synthetic streams (tests/terminal/parity.mjs): bytes
// in the patterns of the two TUI stacks the Terminal control is for, written
// from their MIT sources, cut into chunks at seeded random points as a pty's
// reads would cut them, with a checkpoint after each step:
// - ink: Claude Code's Ink. Start-up (hidden cursor, bracketed paste, focus
//   reports, a background colour query and DA1), log-update frames in 2026
//   brackets (ansi-escapes eraseLines: ESC[2K and ESC[1A a line, then
//   ESC[G, and the new frame), a rounded box, a spinner in RGB, a prompt,
//   <Static> lines written above the live region, the transcript outgrowing
//   the screen and cleared with clearTerminal (ESC[2J ESC[3J ESC[H), and
//   the cursor shown at exit. Node writes it to a tty whose raw mode
//   (libuv's) keeps ONLCR, so its LFs arrive as CR LF.
// - crossterm: Codex's crossterm and ratatui. The kitty keyboard query and
//   DA1, a cursor position query, OSC 10/11 colour queries, bracketed
//   paste, focus and mouse capture (1000, 1002, 1003, 1015, 1006); an
//   inline viewport drawn with absolute moves and 256 and RGB colours in
//   2026 brackets; history lines inserted above it through a scroll region
//   (DECSTBM, LF at its bottom, CSI r); a resize and a redraw; then an
//   alternate-screen frame and the modes undone.
// - snapshot: a stream that starts with a reset to a size ("the screen so
//   far") and goes on, as the dashboard's reset frames do.

import { StreamWriter } from './stream.mjs';

const E = '\x1b';

function random(seed)
{
    let state = seed >>> 0;
    return n =>
    {
        state = (state * 1103515245 + 12345) >>> 0;
        return (state >>> 8) % n;
    };
}

// Writes text as chunks cut at seeded random points (UTF-8 and sequences
// split anywhere), then a checkpoint; onlcr, as a tty in libuv's raw mode
// keeps it (Ink's), makes each LF a CR LF
function step(w, rnd, text, label, onlcr = false)
{
    const bytes = Buffer.from(onlcr ? text.replace(/\n/g, '\r\n') : text, 'utf8');
    for(let at = 0; at < bytes.length;)
    {
        const n = 1 + rnd(rnd(4) ? 64 : 600);
        w.chunk(bytes.subarray(at, at + n));
        at += n;
    }
    w.checkpoint(label);
}

// ansi-escapes eraseLines(count)
function eraseLines(count)
{
    let out = '';
    for(let i = 0; i < count; i++)
        out += `${E}[2K` + (i < count - 1 ? `${E}[1A` : '');
    return count ? out + `${E}[G` : out;
}

function rgb(r, g, b)
{
    return `${E}[38;2;${r};${g};${b}m`;
}

// An Ink <Box borderStyle="round"> of width w around lines
function inkBox(lines, width, colour)
{
    const inner = width - 4;
    const pad = s => s + ' '.repeat(Math.max(0, inner - [...s].length));
    return [`${colour}╭${'─'.repeat(width - 2)}╮${E}[39m`,
        ...lines.map(l => `${colour}│${E}[39m ${pad(l)} ${colour}│${E}[39m`),
        `${colour}╰${'─'.repeat(width - 2)}╯${E}[39m`];
}

function inkStream(seed)
{
    const rnd = random(seed);
    const rows = 24, cols = 80;
    const w = new StreamWriter(rows, cols);
    step(w, rnd, `${E}[?25l${E}[?2004h${E}[?1004h${E}]11;?${E}\\${E}[c`, 'start-up');

    let previous = 0;
    const frame = (lines, label, staticLines = []) =>
    {
        const output = lines.join('\n') + '\n';
        const statics = staticLines.length ? staticLines.join('\n') + '\n' : '';
        step(w, rnd, `${E}[?2026h` + eraseLines(previous) + statics + output + `${E}[?2026l`, label, true);
        previous = output.split('\n').length;
    };
    const spinner = ['✻', '✶', '✳', '✢', '·'];
    const prompt = (text, time) => [
        `${rgb(215, 119, 87)}${spinner[time % 5]}${E}[39m ${rgb(215, 119, 87)}Thinking…${E}[39m ${E}[2m(${time}s · esc to interrupt)${E}[22m`,
        '',
        ...inkBox([`> ${text}`], cols - 2, rgb(136, 136, 136)),
        `  ${E}[2m? for shortcuts${E}[22m`];
    for(let t = 0; t < 4; t++)
        frame(prompt('write a terminal emulator'.slice(0, 6 + 6 * t), t), `frame ${t}`);

    // <Static> transcript lines above the live region, growing past the
    // screen; then clearTerminal and a full redraw
    const transcript = [];
    for(let i = 0; i < 9; i++)
    {
        const lines = [`${E}[1m⏺${E}[22m Read(${E}[1msource/terminal/file${i}.cpp${E}[22m)`,
            `  ⎿  Read ${100 + i} lines (ctrl+r to expand)`,
            `${rgb(80, 200, 120)}+${E}[39m added line ${i} 中文 é́`];
        transcript.push(...lines);
        frame(prompt('', 4 + i), `static ${i}`, lines);
    }
    previous = 0;
    step(w, rnd, `${E}[2J${E}[3J${E}[H`, 'clear terminal');
    frame([...transcript.slice(-12), ...prompt('/clear', 13)], 'redraw');
    step(w, rnd, eraseLines(previous) + `${E}[?2004l${E}[?1004l${E}[?25h`, 'exit');
    return w.toBuffer();
}

function crosstermStream(seed)
{
    const rnd = random(seed);
    let rows = 24, cols = 80;
    const w = new StreamWriter(rows, cols);
    // supports_keyboard_enhancement(): the kitty query, then DA1, which
    // answers when the terminal has no kitty protocol; cursor::position()
    step(w, rnd, `codex> starting\r\n${E}[?u${E}[c${E}[6n`, 'queries');
    step(w, rnd, `${E}]10;?${E}\\${E}]11;?${E}\\${E}[?2004h${E}[?1004h${E}[?1000h${E}[?1002h${E}[?1003h${E}[?1015h${E}[?1006h${E}[?25l`, 'modes');

    // an inline viewport of 8 rows at the bottom: room made with newlines
    const height = 8;
    let top = rows - height + 1;
    step(w, rnd, '\n'.repeat(height), 'viewport room');
    const viewport = (t, label) =>
    {
        let out = `${E}[?2026h`;
        for(let r = 0; r < height; r++)
        {
            out += `${E}[${top + r};1H`;
            if(r === 0)
                out += `${E}[38;5;${8 + t % 8}m${'─'.repeat(cols)}${E}[0m`;
            else if(r === 1)
                out += `${E}[1m›${E}[22m ${E}[48;2;30;30;46m explain the parser ${'.'.repeat(t)}${E}[0m${E}[K`;
            else if(r === height - 1)
                out += `${E}[2m⏎ send   ⇧⏎ newline   ⌃C quit   ${t}% context left${E}[0m${E}[K`;
            else
                out += `${E}[38;2;${100 + r * 10};${200 - r * 10};${t * 20 % 256}m  working line ${r}: ${'▮'.repeat((t + r) % 20)}${E}[0m${E}[K`;
        }
        out += `${E}[${top + 1};${4 + t}H${E}[?2026l`;
        step(w, rnd, out, label);
    };
    for(let t = 0; t < 5; t++)
        viewport(t, `viewport ${t}`);

    // insert_history_lines: a region above the viewport, each line written
    // at its bottom with a line feed scrolling it, then the region reset
    for(let h = 0; h < 6; h++)
    {
        let out = `${E}[1;${top - 1}r${E}[${top - 1};1H`;
        for(let i = 0; i < 3; i++)
            out += `\r\n${E}[38;5;${h * 3 + i + 1}m• history ${h}.${i}${E}[0m ${'中'.repeat(i + 1)} and text`;
        out += `${E}[r`;
        step(w, rnd, out, `history ${h}`);
        viewport(5 + h, `viewport after history ${h}`);
    }

    // a resize: the viewport moved to the new bottom and redrawn whole
    rows = 20;
    cols = 70;
    w.resize(rows, cols);
    top = rows - height + 1;
    step(w, rnd, `${E}[${top};1H${E}[J`, 'resized clear');
    viewport(12, 'redrawn after resize');

    // a full-screen frame on the alternate screen, then everything undone
    let alt = `${E}[?1049h${E}[2J${E}[H`;
    for(let r = 1; r <= rows; r++)
        alt += `${E}[${r};1H${E}[48;5;${r % 2 ? 236 : 234}m${E}[K${E}[38;2;200;200;255m row ${r} ${E}[1m bold ${E}[22;3m italic ${E}[23;4:3m curly ${E}[0m`;
    step(w, rnd, `${E}[?2026h${alt}${E}[?2026l`, 'alternate screen');
    step(w, rnd, `${E}[?1049l${E}[?1006l${E}[?1015l${E}[?1003l${E}[?1002l${E}[?1000l${E}[?1004l${E}[?2004l${E}[?25h${E}[0m`, 'exit');
    return w.toBuffer();
}

function snapshotStream(seed)
{
    const rnd = random(seed);
    const w = new StreamWriter(24, 80);
    step(w, rnd, 'before the reset\r\n', 'before');
    // the server's reset frame: a fresh emulator at the size the bytes after
    // it were written at, then the screen so far
    w.reset(30, 100);
    step(w, rnd, `${E}[H${E}[2J${E}[1;32mrestored line 1${E}[0m\r\n${E}[7m restored status ${E}[0m${E}[3;1H`, 'snapshot');
    step(w, rnd, 'and the live output goes on\r\n'.repeat(40), 'live');
    return w.toBuffer();
}

// Each stream: its name and its bytes
export function syntheticStreams(seed = 947)
{
    return [
        {name: 'ink', bytes: inkStream(seed)},
        {name: 'crossterm', bytes: crosstermStream(seed + 1)},
        {name: 'snapshot', bytes: snapshotStream(seed + 2)},
    ];
}
