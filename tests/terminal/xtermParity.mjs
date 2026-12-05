// Gweni
// Copyright (c) 2010 Facepunch Studios
// MIT License, see LICENSE
//
// The terminal parity harness: feeds the same stream files (stream.mjs) to
// gweni::terminal, through gweni_terminal_dump (tests/terminal/dump.cpp), and
// to the pinned @xterm/headless, and compares them at every checkpoint: each
// line's wrapped flag and each cell's text, width, fg, bg (default, 16, 256,
// RGB), flags (underline style included) and OSC 8 link; the cursor's
// position, visibility, shape and blink; the active buffer, the title, the
// bell count, the modes, the scrollback line count and the replies.
//
//   node xtermParity.mjs --dump <gweni_terminal_dump[.js]> [--split N]
//        [--keep <dir>] <stream>...
//
// A .js dump (the web tree's) runs on this node. --split N has gweni's side
// fed N bytes at a time (xterm.js always gets the stream's own chunks), which
// holds a stream fed byte by byte to the grids of its chunks. --keep writes
// each side's checkpoints there as <stream>.<gweni|xterm>.jsonl.
//
// The oracle is @xterm/headless at the Dockerfile's XTERM_VERSION, found
// through NODE_PATH (/opt/playwright/node_modules in the image); without it,
// or at another version, the run fails with one line saying so.
//
// What it reads of xterm.js beyond the public API (the version is pinned, so
// these are stable until it is bumped on purpose):
// - a cell's attribute words and extended attributes (`cell.fg`'s
//   FgFlags.UNDERLINE, `cell.extended.ext`'s ExtFlags.UNDERLINE_STYLE bits,
//   `.urlId`) and a link's URI, `_core._oscLinkService.getLinkData(id)`;
// - the cursor's visibility, shape and blink, `_core.coreService
//   .isCursorHidden` and `.decPrivateModes.cursorStyle`/`.cursorBlink`
//   (undefined until a DECSCUSR: then the options' block and no blink);
// - the mouse modes, `_core.coreMouseService.activeProtocol`/`.activeEncoding`;
// - `Buffer._isReflowEnabled`, made false (withoutReflow());
// - `_core._inputHandler.onColor`: OSC 4/10/11/12 colour queries, which
//   @xterm/headless parses but does not answer. The browser Terminal answers
//   them from its ThemeService (src/browser/CoreBrowserTerminal.ts,
//   _handleColorEvent); colourReply() below is that function over the theme
//   the stream gives both emulators (ThemeService's defaults otherwise:
//   foreground #ffffff, background #000000, cursor #ffffff, the ansi colours
//   of src/browser/Types.ts DEFAULT_ANSI_COLORS), and was checked against
//   @xterm/xterm 6.0.0 in a Playwright page (#947).
//
// Accepted divergences, each with its reason:
// - A UTF-8 character split between two writes: xterm.js 6.0.0's
//   Utf8ToUtf32 (src/common/input/TextDecoder.ts) rebuilds the kept bytes in
//   a loop that stops at a continuation byte of 0x80 (`tmp = interim[++pos] &
//   0x3F` is 0), so a character such as U+2014 (E2 80 94) split after E2 80
//   is lost. gweni decodes it, as it must for a stream fed a byte at a time
//   to give the grid of its chunks, so xterm.js is written each chunk with
//   no UTF-8 sequence split at its end (xtermWrites(): the split bytes go
//   with the next chunk, and a chunk past InputHandler's 131072-byte parse
//   buffer, which it slices itself, is cut at a character's start).
// - ED 1 (CSI 1 J) with the cursor at or past the last column: xterm.js
//   clears the wrapped flag of `lines.get(j + 1)` (InputHandler.
//   eraseInDisplay), an index into its whole list with no ybase. gweni does
//   the same (the scrollback's line j + 1 while the scrollback is that long),
//   but on the bottom row with no scrollback that line is undefined and
//   xterm.js throws a TypeError, dropping the rest of the write; gweni goes
//   on. The harness reports a throw as "xterm.js threw" (writeXterm()); the
//   pty and synthetic streams do not make that case, and the fuzzer makes a
//   seed that does again with no ED 1 (fuzz.mjs).
// - An alternate buffer grown past its stale capacity: xterm.js's alternate
//   buffer keeps the capacity of the rows it was cleared at (gweni ports
//   that); a resize that grows the rows while it holds lines above the
//   screen raises the capacity to the new rows alone and appends blank lines
//   up to rows + ybase, the last append into the full list trimming its
//   first line with ybase left as it was (Buffer.resize), so its list is a
//   line shorter than ybase + rows, a screen row with no line (a write there
//   throws). gweni keeps the line above the screen. The harness reports the
//   state as an xterm.js failure at the resize (runXterm()), and the fuzzer
//   makes a seed that reaches it again with no resize.
// - Wide characters at the margin with wraparound off: each print call
//   (InputHandler.print) starts by erasing a cell of width 2 left of the
//   cursor, and there the cursor stays at the last column, so what the next
//   write prints depends on where the writes end: a mark joined after a
//   wide character that did not fit (the cell before the cursor takes the
//   width 2, and a second mark in the next write erases the first), or a
//   character after a wide one in the last two columns. xterm.js's grid
//   depends on where its writes end; gweni's on where its feed() calls do,
//   as xterm.js's, so a stream fed a byte at a time gives xterm.js's grid
//   fed a byte at a time, not its chunks' (fuzz.mjs checks that; the
//   20 000-seed run found 57 such streams, each with wraparound off).
// - Reflow on resize (#945's "later"): gweni resizes as xterm.js's
//   Buffer.resize() does with reflow off, its path for a buffer with no
//   scrollback: lines are not rewrapped, and cells a narrower width hides are
//   kept and shown again by a wider one. The harness turns xterm.js's reflow
//   off (withoutReflow(): the internal Buffer._isReflowEnabled getter), so
//   everything else a resize does is compared.

import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync, mkdirSync, realpathSync } from 'node:fs';
import { createRequire } from 'node:module';
import { basename, dirname, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

import { parseStream } from './stream.mjs';

const require = createRequire(import.meta.url);
const here = dirname(fileURLToPath(import.meta.url));

// The version the image pins, read from the Dockerfile so there is one place
export function pinnedXtermVersion()
{
    const match = /^ARG XTERM_VERSION=(\S+)$/m.exec(readFileSync(join(here, '..', '..', 'Dockerfile'), 'utf8'));
    if(!match)
        throw new Error('the Dockerfile has no ARG XTERM_VERSION');
    return match[1];
}

export function loadXterm(tool = 'xtermParity')
{
    const version = pinnedXtermVersion();
    let found;
    try
    {
        found = require('@xterm/headless/package.json').version;
    }
    catch(e)
    {
        console.error(`${tool}: FAIL: cannot load @xterm/headless ${version} (NODE_PATH=${process.env.NODE_PATH ?? ''}); the image pins it in /opt/playwright (rebuild it: ./run_docker.sh -r)`);
        process.exit(1);
    }
    if(found !== version)
    {
        console.error(`${tool}: FAIL: @xterm/headless is ${found}, the Dockerfile pins ${version} (NODE_PATH=${process.env.NODE_PATH ?? ''})`);
        process.exit(1);
    }
    return {Terminal: require('@xterm/headless').Terminal, version};
}

// gweni's text::cellCount as an xterm.js unicode provider, from the dump's
// --width-table (the compiled table, so the widths are equal by
// construction). charProperties is UnicodeV6's rule over it: a zero-width
// codepoint joins the cell before it, keeping that cell's width.
export function widthProvider(table)
{
    const bmp = new Uint8Array(0x10000).fill(1);
    const high = [];
    for(const [first, last, width] of table)
    {
        if(first < 0x10000)
            bmp.fill(width, first, Math.min(last, 0xffff) + 1);
        if(last >= 0x10000)
            high.push([Math.max(first, 0x10000), last, width]);
    }
    const wcwidth = cp =>
    {
        if(cp < 0x10000)
            return bmp[cp];
        let lo = 0, hi = high.length - 1;
        while(lo <= hi)
        {
            const mid = (lo + hi) >> 1;
            if(cp < high[mid][0])
                hi = mid - 1;
            else if(cp > high[mid][1])
                lo = mid + 1;
            else
                return high[mid][2];
        }
        return 1;
    };
    // UnicodeService.createPropertyValue / extractWidth
    const value = (width, join) => ((width & 3) << 1) | (join ? 1 : 0);
    return {
        version: 'gweni',
        wcwidth,
        charProperties(cp, preceding)
        {
            let width = wcwidth(cp);
            let join = width === 0 && preceding !== 0;
            if(join)
            {
                const old = (preceding >> 1) & 3;
                if(old === 0)
                    join = false;
                else if(old > width)
                    width = old;
            }
            return value(width, join);
        }
    };
}

// A gweni_terminal_dump run that crashes, fails or takes more than a
// minute (a loop that never ends) is thrown as GweniFailed
export class GweniFailed extends Error {}

function runDump(dump, args)
{
    const command = dump.endsWith('.js') ? process.execPath : dump;
    const argv = dump.endsWith('.js') ? [dump, ...args] : args;
    try
    {
        return execFileSync(command, argv, {maxBuffer: 1 << 30, timeout: 60000, stdio: ['ignore', 'pipe', 'pipe']}).toString('utf8');
    }
    catch(error)
    {
        const why = error.signal ? (error.code === 'ETIMEDOUT' || error.signal === 'SIGTERM' ? 'took over a minute' : `died of ${error.signal}`)
            : error.status === null || error.status === undefined ? `could not run (${error.code})` : `exited ${error.status}`;
        throw new GweniFailed(`gweni_terminal_dump ${why}: ${(error.stderr || '').toString().trim().split('\n').slice(-3).join(' | ')}`);
    }
}

export function dumpWidthTable(dump)
{
    return JSON.parse(runDump(dump, ['--width-table']));
}

export function runGweni(dump, path, split)
{
    const out = runDump(dump, split ? ['--split', String(split), path] : [path]);
    return out.split('\n').filter(l => l.length).map(l => JSON.parse(l));
}

const hex = c => c.toString(16).padStart(2, '0');

function defaultTheme()
{
    const ansi = ['2e3436', 'cc0000', '4e9a06', 'c4a000', '3465a4', '75507b', '06989a', 'd3d7cf',
        '555753', 'ef2929', '8ae234', 'fce94f', '729fcf', 'ad7fa8', '34e2e2', 'eeeeec']
        .map(h => [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4), 16)]);
    const v = [0x00, 0x5f, 0x87, 0xaf, 0xd7, 0xff];
    for(let i = 0; i < 216; i++)
        ansi.push([v[(i / 36) % 6 | 0], v[(i / 6) % 6 | 0], v[i % 6]]);
    for(let i = 0; i < 24; i++)
    {
        const c = 8 + i * 10;
        ansi.push([c, c, c]);
    }
    return {foreground: [255, 255, 255], background: [0, 0, 0], cursor: [255, 255, 255], ansi};
}

// CoreBrowserTerminal._handleColorEvent over a theme: the reply bytes of one
// onColor event (REPORT 0, SET 1, RESTORE 2; index 256, 257, 258 the
// foreground, background and cursor), the sets and restores applied
function colourReply(event, colours, restore)
{
    const rgb = c => `rgb:${hex(c[0]).repeat(2)}/${hex(c[1]).repeat(2)}/${hex(c[2]).repeat(2)}`;
    const names = {256: ['foreground', '10'], 257: ['background', '11'], 258: ['cursor', '12']};
    let out = '';
    for(const req of event)
    {
        const special = names[req.index];
        switch(req.type)
        {
        case 0:
            out += `\x1b]${special ? special[1] : '4;' + req.index};${rgb(special ? colours[special[0]] : colours.ansi[req.index])}\x1b\\`;
            break;
        case 1:
            if(special)
                colours[special[0]] = req.color.slice(0, 3);
            else
                colours.ansi[req.index] = req.color.slice(0, 3);
            break;
        case 2:
            if(req.index === undefined)
                colours.ansi = restore.ansi.map(c => c.slice());
            else if(special)
                colours[special[0]] = restore[special[0]].slice();
            else
                colours.ansi[req.index] = restore.ansi[req.index].slice();
            break;
        }
    }
    return out;
}

// The dump's colour text for a cell's colour mode and value
function colourText(mode, value)
{
    switch(mode)
    {
    case 0x1000000: return `16:${value}`;
    case 0x2000000: return `256:${value}`;
    case 0x3000000: return `rgb:${value.toString(16).padStart(6, '0')}`;
    default: return 'd';
    }
}

function flagText(cell)
{
    let text = '';
    if(cell.isBold()) text += 'b';
    if(cell.isDim()) text += 'f';
    if(cell.isItalic()) text += 'i';
    // the style SGR 4 set: ExtendedAttrs.underlineStyle reads DASHED for any
    // OSC 8 link cell (how xterm.js draws links), so the bits themselves
    // (ExtFlags.UNDERLINE_STYLE) and FgFlags.UNDERLINE
    const style = cell.hasExtendedAttrs() ? (cell.extended._ext & 0x1c000000) >> 26 : 0;
    if((cell.fg & 0x10000000) || style) text += 'u' + (style || 1);
    if(cell.isInverse()) text += 'v';
    if(cell.isStrikethrough()) text += 's';
    if(cell.isInvisible()) text += 'h';
    if(cell.isBlink()) text += 'k';
    if(cell.isOverline()) text += 'o';
    return text;
}

// xterm.js's side of one checkpoint, in the dump's form
function snapshot(term, label, state)
{
    const core = term._core;
    const buffer = term.buffer.active;
    const modes = term.modes;
    const dec = core.coreService.decPrivateModes;
    const lines = [];
    for(let y = 0; y < buffer.length; y++)
    {
        const line = buffer.getLine(y);
        const cells = [];
        for(let x = 0; x < term.cols; x++)
        {
            const cell = line.getCell(x);
            const urlId = cell.extended?.urlId ?? 0;
            cells.push([cell.getChars(), cell.getWidth(), colourText(cell.getFgColorMode(), cell.getFgColor()),
                colourText(cell.getBgColorMode(), cell.getBgColor()), flagText(cell),
                urlId ? core._oscLinkService.getLinkData(urlId)?.uri ?? '' : '']);
        }
        lines.push({wrapped: line.isWrapped, cells});
    }
    const result = {
        label, rows: term.rows, cols: term.cols, buffer: buffer.type,
        cursor: {row: buffer.cursorY, col: buffer.cursorX, visible: !core.coreService.isCursorHidden,
            shape: dec.cursorStyle ?? term.options.cursorStyle, blink: dec.cursorBlink ?? term.options.cursorBlink},
        title: state.title, bells: state.bells,
        modes: {
            applicationCursorKeys: modes.applicationCursorKeysMode, applicationKeypad: modes.applicationKeypadMode,
            bracketedPaste: modes.bracketedPasteMode, insert: modes.insertMode, origin: modes.originMode,
            wraparound: modes.wraparoundMode, reverseWraparound: modes.reverseWraparoundMode,
            sendFocus: modes.sendFocusMode, synchronizedOutput: modes.synchronizedOutputMode,
            mouseProtocol: core.coreMouseService.activeProtocol.toLowerCase(),
            mouseEncoding: core.coreMouseService.activeEncoding.toLowerCase()
        },
        replies: state.replies, scrollback: buffer.length - term.rows, lines
    };
    state.replies = '';
    return result;
}

// xterm.js without reflow on resize (see "Accepted divergences"): its
// Buffer's _isReflowEnabled getter, on the prototype every buffer shares, is
// false, so Buffer.resize() takes the path it takes for a buffer with no
// scrollback, which gweni ports
function withoutReflow(term)
{
    const prototype = Object.getPrototypeOf(term._core.buffers.normal);
    if(!Object.getOwnPropertyDescriptor(prototype, '_isReflowEnabled')?.get?.gweniNoReflow)
    {
        const get = () => false;
        get.gweniNoReflow = true;
        Object.defineProperty(prototype, '_isReflowEnabled', {get, configurable: true});
    }
}

// The length of bytes' start that ends on a whole UTF-8 sequence: a lead
// byte in the last three whose sequence is not complete is held back
function utf8WholeLength(bytes)
{
    for(let back = 1; back <= Math.min(3, bytes.length); back++)
    {
        const byte = bytes[bytes.length - back];
        if((byte & 0xc0) === 0x80)
            continue;
        const need = (byte & 0xe0) === 0xc0 ? 2 : (byte & 0xf0) === 0xe0 ? 3 : (byte & 0xf8) === 0xf0 ? 4 : 1;
        return need > back ? bytes.length - back : bytes.length;
    }
    return bytes.length;
}

// What xterm.js is written for one chunk (see "Accepted divergences"): the
// bytes held back from the chunk before and this one's, up to its last whole
// UTF-8 sequence, in writes of at most InputHandler's parse buffer, each cut
// on a whole sequence; state.held keeps the rest for the next chunk
export function xtermWrites(state, bytes)
{
    const MaxWrite = 131072;
    const data = Buffer.concat([state.held, bytes]);
    const end = utf8WholeLength(data);
    const writes = [];
    state.held = Buffer.from(data.subarray(end));
    for(let at = 0; at < end;)
    {
        let cut = Math.min(end, at + MaxWrite);
        if(cut < end)
            cut = at + utf8WholeLength(data.subarray(at, cut));
        writes.push(data.subarray(at, cut));
        at = cut;
    }
    return writes;
}

// One write, resolved once xterm.js has parsed it; an exception xterm.js
// throws while parsing (from its write buffer's timer, so uncaught) rejects
// it as XtermThrew, with the message
export class XtermThrew extends Error {}

function writeXterm(term, bytes)
{
    return new Promise((resolve, reject) =>
    {
        const threw = error =>
        {
            process.off('uncaughtException', threw);
            reject(new XtermThrew(`xterm.js threw: ${error.message}`));
        };
        process.on('uncaughtException', threw);
        try
        {
            term.write(bytes, () =>
            {
                process.off('uncaughtException', threw);
                resolve();
            });
        }
        catch(error)
        {
            threw(error);
        }
    });
}

// xterm.js's checkpoints of a parsed stream
export async function runXterm(Terminal, provider, stream)
{
    const scrollback = stream.scrollback ?? 10000;
    const theme = defaultTheme();
    const state = {replies: '', title: '', bells: 0, held: Buffer.alloc(0)};
    const out = [];
    let term;
    const open = (rows, cols) =>
    {
        term?.dispose();
        // logLevel off: it logs a parse error for each DEL in the ground state
        term = new Terminal({rows, cols, scrollback, allowProposedApi: true, logLevel: 'off'});
        withoutReflow(term);
        term.unicode.register(provider);
        term.unicode.activeVersion = 'gweni';
        const colours = {foreground: theme.foreground.slice(), background: theme.background.slice(),
            cursor: theme.cursor.slice(), ansi: theme.ansi.map(c => c.slice())};
        state.title = '';
        state.bells = 0;
        state.held = Buffer.alloc(0);
        term.onData(d => { state.replies += d; });
        term.onTitleChange(t => { state.title = t; });
        term.onBell(() => { state.bells++; });
        term._core._inputHandler.onColor(event =>
        {
            const reply = colourReply(event, colours, theme);
            if(reply)
                term._core.coreService.triggerDataEvent(reply);
        });
    };
    open(stream.rows, stream.cols);
    for(const record of stream.records)
    {
        switch(record.kind)
        {
        case 'chunk':
            for(const bytes of xtermWrites(state, record.bytes))
                await writeXterm(term, bytes);
            break;
        case 'checkpoint':
            out.push(snapshot(term, record.label, state));
            break;
        case 'resize':
        {
            term.resize(record.cols, record.rows);
            const buffer = term._core.buffer;
            if(buffer.lines.length < buffer.ybase + term.rows)
                throw new XtermThrew(`xterm.js's buffer is shorter than its screen after a resize to ${record.rows}x${record.cols} ` +
                    `(${buffer.lines.length} lines, ybase ${buffer.ybase})`);
            break;
        }
        case 'reset':
            open(record.rows ?? term.rows, record.cols ?? term.cols);
            break;
        }
    }
    term.dispose();
    return out;
}

// The differences between two checkpoints, as lines of text (at most limit)
export function diffCheckpoint(gweni, xterm, limit = 20)
{
    const diffs = [];
    const add = text => { if(diffs.length < limit) diffs.push(text); };
    const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
    for(const key of ['rows', 'cols', 'buffer', 'title', 'bells', 'replies', 'scrollback'])
        if(!same(gweni[key], xterm[key]))
            add(`${key}: gweni ${JSON.stringify(gweni[key])}, xterm.js ${JSON.stringify(xterm[key])}`);
    for(const group of ['cursor', 'modes'])
        for(const key of Object.keys(xterm[group]))
            if(!same(gweni[group][key], xterm[group][key]))
                add(`${group}.${key}: gweni ${JSON.stringify(gweni[group][key])}, xterm.js ${JSON.stringify(xterm[group][key])}`);
    const fields = ['text', 'width', 'fg', 'bg', 'flags', 'link'];
    const lines = Math.max(gweni.lines.length, xterm.lines.length);
    for(let y = 0; y < lines; y++)
    {
        const a = gweni.lines[y], b = xterm.lines[y];
        const where = y < xterm.scrollback ? `scrollback ${y}` : `row ${y - xterm.scrollback}`;
        if(!a || !b)
        {
            add(`${where}: only in ${a ? 'gweni' : 'xterm.js'}`);
            continue;
        }
        if(a.wrapped !== b.wrapped)
            add(`${where} wrapped: gweni ${a.wrapped}, xterm.js ${b.wrapped}`);
        for(let x = 0; x < Math.max(a.cells.length, b.cells.length); x++)
        {
            const ca = a.cells[x], cb = b.cells[x];
            if(same(ca, cb))
                continue;
            if(!ca || !cb)
            {
                add(`${where} col ${x}: only in ${ca ? 'gweni' : 'xterm.js'}`);
                continue;
            }
            const parts = fields.filter((f, i) => !same(ca[i], cb[i]))
                .map(f => `${f} gweni ${JSON.stringify(ca[fields.indexOf(f)])}, xterm.js ${JSON.stringify(cb[fields.indexOf(f)])}`);
            add(`${where} col ${x}: ${parts.join('; ')}`);
        }
    }
    return diffs;
}

// The stream with each chunk cut into chunks of n bytes (xterm.js is still
// written no UTF-8 sequence split, xtermWrites())
export function splitStream(stream, n)
{
    const records = [];
    for(const record of stream.records)
        if(record.kind === 'chunk')
            for(let at = 0; at < record.bytes.length; at += n)
                records.push({kind: 'chunk', bytes: record.bytes.subarray(at, at + n)});
        else
            records.push(record);
    return {...stream, records};
}

// Both sides of one stream file: the differences, by checkpoint. split has
// gweni fed that many bytes at a time; xtermSplit cuts xterm.js's chunks so
// too (splitStream()).
export async function compareStream(xterm, provider, dump, path, {split, xtermSplit, keep} = {})
{
    const stream = parseStream(readFileSync(path));
    let ours;
    try
    {
        ours = runGweni(dump, path, split);
    }
    catch(error)
    {
        if(!(error instanceof GweniFailed))
            throw error;
        return [{label: '(gweni)', diffs: [error.message]}];
    }
    let theirs;
    try
    {
        theirs = await runXterm(xterm.Terminal, provider, xtermSplit ? splitStream(stream, xtermSplit) : stream);
    }
    catch(error)
    {
        if(!(error instanceof XtermThrew))
            throw error;
        return [{label: '(xterm.js)', diffs: [error.message]}];
    }
    if(keep)
    {
        mkdirSync(keep, {recursive: true});
        const name = basename(path);
        writeFileSync(join(keep, `${name}.gweni.jsonl`), ours.map(c => JSON.stringify(c)).join('\n') + '\n');
        writeFileSync(join(keep, `${name}.xterm.jsonl`), theirs.map(c => JSON.stringify(c)).join('\n') + '\n');
    }
    const failures = [];
    if(ours.length !== theirs.length)
        failures.push({label: '(all)', diffs: [`checkpoints: gweni ${ours.length}, xterm.js ${theirs.length}`]});
    for(let i = 0; i < Math.min(ours.length, theirs.length); i++)
    {
        const diffs = diffCheckpoint(ours[i], theirs[i]);
        if(diffs.length)
            failures.push({label: theirs[i].label, diffs});
    }
    return failures;
}

async function main(argv)
{
    let dump, split, keep;
    const streams = [];
    for(let i = 0; i < argv.length; i++)
    {
        if(argv[i] === '--dump') dump = argv[++i];
        else if(argv[i] === '--split') split = Number(argv[++i]);
        else if(argv[i] === '--keep') keep = argv[++i];
        else if(!argv[i].startsWith('--')) streams.push(argv[i]);
        else
        {
            console.error(`xtermParity: unknown argument ${argv[i]}`);
            return 2;
        }
    }
    if(!dump || !streams.length)
    {
        console.error('usage: node xtermParity.mjs --dump <gweni_terminal_dump[.js]> [--split N] [--keep <dir>] <stream>...');
        return 2;
    }
    const xterm = loadXterm();
    const provider = widthProvider(dumpWidthTable(dump));
    let failed = 0;
    for(const path of streams)
    {
        const failures = await compareStream(xterm, provider, dump, path, {split, keep});
        if(!failures.length)
        {
            console.log(`xtermParity: ok ${path} (@xterm/headless ${xterm.version}${split ? `, gweni fed ${split} byte(s) at a time` : ''})`);
            continue;
        }
        failed++;
        console.log(`xtermParity: FAIL ${path} (@xterm/headless ${xterm.version}): ${failures.length} checkpoint(s) differ`);
        for(const f of failures)
        {
            console.log(`  at checkpoint ${JSON.stringify(f.label)}:`);
            for(const d of f.diffs)
                console.log(`    ${d}`);
        }
    }
    return failed ? 1 : 0;
}

if(process.argv[1] && import.meta.url === pathToFileURL(realpathSync(process.argv[1])).href)
    process.exitCode = await main(process.argv.slice(2));
