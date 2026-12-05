// Gweni
// Copyright (c) 2010 Facepunch Studios
// MIT License, see LICENSE
//
// terminal_xterm_fuzz: differential fuzzing of gweni::terminal against the
// pinned @xterm/headless (xtermParity.mjs). Each seed makes one stream from
// the sequence grammar below: a small screen (1..8 rows, 2..24 columns, now
// and then a scrollback of 0..5 lines), segments of random pieces mixing
// every family the emulator covers (text, wide characters, combining marks,
// C0 and C1 controls, cursor movement, tabs, charsets, erase, scroll regions,
// scrolling, editing, the alternate screens, modes, SGR in its colon forms,
// titles, OSC 8 links, colour queries, every query and DECRQSS, RIS and
// DECSTR, other strings and stray bytes), cut into chunks at random points,
// a checkpoint after each segment and between segments now and then a resize,
// a reset or a reset to a new size. Each is compared in its chunks and with
// gweni fed a byte at a time.
//
// Two of the accepted divergences xtermParity.mjs lists stop xterm.js's
// run, and a seed that reaches one is made again with what reached it left
// out, so every seed is compared (the summary counts them): xterm.js
// throwing on ED 1 at the bottom row with no scrollback (again with no
// ED 1), and its alternate buffer left shorter than its screen by a resize
// (again with no resize). A stream that differs only fed a byte at a time is
// fed so to xterm.js too: if the two then agree, the difference is
// xterm.js's own dependence on where its writes end (the third), counted
// and not a failure. A failing stream is saved in the out dir as fuzz_<seed>.stream and
// shrunk (shrink()) to fuzz_<seed>.shrunk.stream: the shortest prefix of its
// records and of its last chunk that still differs, its chunks merged, then
// byte ranges and records dropped while it still differs; its bytes and
// differences are printed.
//
//   node fuzz.mjs --dump <gweni_terminal_dump[.js]> --out <dir>
//        [--seeds <first>-<last>] [--no-split] [--max-failures N] [--verbose]
//
// The fixed seeds of ctest are its default (1-150); a long run by hand is
// --seeds 1-100000.

import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { parseStream, StreamWriter } from './stream.mjs';
import { compareStream, dumpWidthTable, loadXterm, widthProvider } from './xtermParity.mjs';

const E = '\x1b';

// mulberry32
export function random(seed)
{
    let state = seed >>> 0;
    const next = () =>
    {
        state = (state + 0x6d2b79f5) >>> 0;
        let t = state;
        t = Math.imul(t ^ (t >>> 15), t | 1);
        t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
        return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
    const int = n => Math.floor(next() * n);
    return {int, pick: a => a[int(a.length)], chance: p => next() < p};
}

// The grammar: each family a weight and a maker of one piece of text (a
// string of code points, written as UTF-8; the stray bytes are latin1 in
// Buffer form). ed1 false leaves ED 1 out (see the header).
function families(r, ed1)
{
    const {int, pick} = r;
    // huge counts only where both emulators clamp them: xterm.js's REP
    // allocates its text times the count, and its CHT, CBT, SU and SD step
    // count times (gweni's CHT and CBT stop once a step does nothing,
    // tests/unit/terminalTabs.cpp)
    const num = () => pick(['', '0', '1', '2', '3', '5', String(int(30)), '99', '65535', '2147483648']);
    const count = () => pick(['', '0', '1', '2', '3', '5', String(int(30)), '99']);
    const params = n => Array.from({length: n}, num).join(';');
    const text = () => pick(['a', 'bc', 'defgh', 'ijklmnopqrstuvwxyz', 'ABCDEFGHIJ', '0123', ' ', '  ', '~', 'q', 'x']);
    const wide = () => pick(['中', '文字', '日本語', '✓', '⚡', '🙂', '가', 'ｗ']);
    const mark = () => pick(['́', '̣', '̣́', '‍', '️', '⃝']);
    const control = () => pick(['\r', '\n', '\b', '\t', '\x0b', '\x0c', '\x0e', '\x0f', '\x07', '\x00', '\x05', '\x7f']);
    const c1 = () => pick(['\u0084', '\u0085', '\u0088', '\u008d', '\u009b1m', '\u009b2;3H', '\u009d0;c1\u009c', '\u0090$qm\u009c']);
    const sgr = () => pick(['0', '1', '2', '3', '4', '4:0', '4:1', '4:2', '4:3', '4:4', '4:5', '4:', '5', '7', '8', '9',
        '21', '22', '23', '24', '25', '27', '28', '29', '30', '31', '37', '39', '40', '42', '47', '49', '53', '55',
        '90', '93', '97', '100', '104', '107', '38;5;' + int(256), '48;5;' + int(256), '38;2;' + int(256) + ';' + int(256) + ';' + int(256),
        '48;2;' + int(256) + ';7;' + int(256), '38:2::1:2:3', '48:2:0:10:20:30', '38:5:' + int(256), '58:5:3', '58;2;1;2;3', '59',
        '38;5', '38;2;1', '1;31;42', '']);
    return [
        [30, () => text()],
        [8, () => wide()],
        [5, () => pick(['e', 'x', '中', '']) + mark()],
        [8, () => control()],
        [2, () => c1()],
        [10, () => `${E}[${num()}${pick(['A', 'B', 'C', 'D', 'E', 'F', 'G', 'd', 'e', 'a', '`'])}`],
        [2, () => `${E}[${count()}${pick(['I', 'Z'])}`],
        [5, () => `${E}[${params(int(3))}${pick(['H', 'f'])}`],
        [4, () => pick([`${E}7`, `${E}8`, `${E}[s`, `${E}[u`, `${E}D`, `${E}E`, `${E}M`, `${E}H`, `${E}#8`])],
        [3, () => `${E}[${pick(['', '0', '3', '5'])}g`],
        [4, () => pick([`${E}(${pick(['0', 'B', 'A', 'K', '4', 'X', '<'])}`, `${E})${pick(['0', 'B'])}`, `${E}*0`, `${E}+0`,
            `${E}${pick(['n', 'o', '|', '}', '~'])}`, `${E}%G`, `${E}%@`])],
        [6, () => `${E}[${pick(ed1 ? ['', '0', '1', '2', '3', '?0', '?1', '?2'] : ['', '0', '2', '3', '?0', '?2'])}J`],
        [5, () => `${E}[${pick(['', '0', '1', '2', '?0', '?1', '?2'])}K`],
        [5, () => pick([`${E}[${params(2)}r`, `${E}[r`, `${E}[${count()}S`, `${E}[${count()}T`, `${E}[?6${pick(['h', 'l'])}`])],
        [8, () => `${E}[${count()}${pick(['L', 'M', '@', 'P', 'X', 'b'])}`],
        [5, () => `${E}[?${pick(['47', '1047', '1048', '1049'])}${pick(['h', 'l'])}`],
        [6, () => `${E}[?${pick(['1', '3', '5', '6', '7', '9', '12', '25', '45', '66', '1000', '1002', '1003', '1004', '1005',
            '1006', '1015', '1016', '2004', '2026', '1;1000;1006', '1049;25'])}${pick(['h', 'l'])}`],
        [3, () => pick([`${E}[${pick(['4', '20', '4;20', '2', '12'])}${pick(['h', 'l'])}`, `${E}=`, `${E}>`,
            `${E}[${pick(['', '0', '1', '2', '3', '4', '5', '6', '7'])} q`])],
        [10, () => `${E}[${sgr()}${int(4) ? '' : ';' + sgr()}m`],
        [4, () => pick([`${E}[c`, `${E}[0c`, `${E}[>c`, `${E}[=c`, `${E}[5n`, `${E}[6n`, `${E}[?6n`, `${E}[?u`, `${E}[18t`,
            `${E}[${pick(['2', '4', '20', '12', '99'])}$p`, `${E}[?${pick(['1', '6', '7', '25', '47', '1000', '1006', '1049', '2004', '2026', '9999'])}$p`])],
        [3, () => `${E}P$q${pick(['m', 'r', ' q', '"q', '"p', 's', 'x', ''])}${pick([`${E}\\`, '\x07'])}`],
        [3, () => `${E}]${pick(['0', '1', '2'])};${pick(['t', 'title ' + int(9), '中文', '', 'a;b'])}${pick(['\x07', `${E}\\`])}`],
        [4, () => `${E}]8;${pick(['', 'id=a', 'id=b', 'id=b:x=y', 'x'])};${pick(['', 'http://a', 'http://b/', 'file:///c'])}${pick(['\x07', `${E}\\`])}`],
        [3, () => pick([`${E}]${pick(['10', '11', '12'])};${pick(['?', '#abc', 'rgb:1/2/3', '?;?', 'bad'])}\x07`,
            `${E}]4;${int(300)};${pick(['?', '#a1b2c3', 'rgb:ff/0/80'])}${pick(['', `;${int(16)};?`])}\x07`,
            `${E}]${pick(['104', '104;3', '104;3;300', '110', '111', '112'])}\x07`])],
        [2, () => pick([`${E}[!p`, `${E}c`])],
        [2, () => pick([`${E}P1;2|abc${E}\\`, `${E}Pq#0;2;0;0;0${E}\\`, `${E}_apc${E}\\`, `${E}^pm${E}\\`, `${E}Xsos${E}\\`,
            `${E}]777;x\x07`, `${E}]${'x'.repeat(int(300))}\x07`])],
        [2, () => pick([`${E}[1;2\x18`, `${E}[3\x1a`, `${E}[1${E}[2m`, `${E}[?1;2;3;4;5;6;7;8;9;10;11;12;13;14;15;16;17;18;19;20;21;22;23;24;25;26;27;28;29;30;31;32;33;34m`,
            `${E}[1:2:3:4:5:6:7:8:9:10:11:12:13:14:15:16:17:18:19:20:21:22:23:24:25:26:27:28:29:30:31:32:33:34m`,
            `${E}[0;${'9'.repeat(12)}H`, `${E}[ !p`, `${E}[>1;2m`, `${E}[?$p`])],
        [1, () => Buffer.from([pick([0x80, 0x9f, 0xc0, 0xc3, 0xe2, 0xe4, 0xf0, 0xf5, 0xff]), ...(int(2) ? [0x41] : [])])],
    ];
}

// One piece of the grammar, weighted
function piece(r, table)
{
    const total = table.reduce((sum, [weight]) => sum + weight, 0);
    let at = r.int(total);
    for(const [weight, make] of table)
    {
        if(at < weight)
            return make();
        at -= weight;
    }
    return table[0][1]();
}

const size = r => [1 + r.int(8), 2 + r.int(23)];

// The stream of one seed; {ed1: false} leaves ED 1 out and {resize: false}
// the resizes (made as the same draws, so the rest is the same)
export function generateStream(seed, {ed1 = true, resize = true} = {})
{
    const r = random(seed);
    const table = families(r, ed1);
    const [rows, cols] = size(r);
    const w = new StreamWriter(rows, cols, r.chance(0.3) ? r.int(6) : undefined);
    const segments = 3 + r.int(6);
    for(let s = 0; s < segments; s++)
    {
        const parts = [];
        const count = 10 + r.int(50);
        for(let i = 0; i < count; i++)
        {
            const p = piece(r, table);
            parts.push(typeof p === 'string' ? Buffer.from(p, 'utf8') : p);
        }
        const bytes = Buffer.concat(parts);
        for(let at = 0; at < bytes.length;)
        {
            const n = 1 + r.int(r.chance(0.8) ? 16 : 200);
            w.chunk(bytes.subarray(at, at + n));
            at += n;
        }
        w.checkpoint(`segment ${s}`);
        const between = r.int(12);
        if(between === 0)
        {
            const [rows, cols] = size(r);
            if(resize)
                w.resize(rows, cols);
        }
        else if(between === 1)
            w.reset();
        else if(between === 2)
            w.reset(...size(r));
    }
    return w.toBuffer();
}

// The accepted divergence a failure is, and the generator's option that
// leaves it out; or nothing
function xtermStopped(failures)
{
    if(failures.length !== 1 || failures[0].label !== '(xterm.js)')
        return undefined;
    if(/setting 'isWrapped'/.test(failures[0].diffs[0]))
        return 'ed1';
    if(/buffer is shorter than its screen/.test(failures[0].diffs[0]))
        return 'resize';
    return undefined;
}

// The records of a stream as a stream with one checkpoint at its end
function build(head, records)
{
    const w = new StreamWriter(head.rows, head.cols, head.scrollback);
    for(const record of records)
    {
        if(record.kind === 'chunk') w.chunk(record.bytes);
        else if(record.kind === 'resize') w.resize(record.rows, record.cols);
        else if(record.kind === 'reset') w.reset(record.rows, record.cols);
    }
    w.checkpoint('end');
    return w.toBuffer();
}

// The shortest stream that still fails, from a failing one: fails(buffer)
// says whether a stream differs. Returns {buffer, attempts}.
export async function shrink(data, fails)
{
    const stream = parseStream(data);
    const head = {rows: stream.rows, cols: stream.cols, scrollback: stream.scrollback};
    let records = stream.records.filter(r => r.kind !== 'checkpoint');
    let attempts = 0;
    const test = async candidate => { attempts++; return fails(build(head, candidate)); };

    // the shortest prefix of the records, then of the last chunk's bytes
    let n = 1;
    while(n < records.length && !await test(records.slice(0, n)))
        n++;
    records = records.slice(0, n);
    const last = records[n - 1];
    if(last.kind === 'chunk')
    {
        let lo = 1, hi = last.bytes.length;
        while(lo < hi)
        {
            const mid = (lo + hi) >> 1;
            if(await test([...records.slice(0, n - 1), {kind: 'chunk', bytes: last.bytes.subarray(0, mid)}]))
                hi = mid;
            else
                lo = mid + 1;
        }
        records = [...records.slice(0, n - 1), {kind: 'chunk', bytes: last.bytes.subarray(0, lo)}];
    }

    // runs of chunks merged into one, where that still fails
    const merged = [];
    for(const record of records)
    {
        const prev = merged[merged.length - 1];
        if(record.kind === 'chunk' && prev && prev.kind === 'chunk')
            merged[merged.length - 1] = {kind: 'chunk', bytes: Buffer.concat([prev.bytes, record.bytes])};
        else
            merged.push(record);
    }
    if(merged.length < records.length && await test(merged))
        records = merged;

    // records dropped, then byte ranges halving down to single bytes, while
    // it still fails
    for(let i = records.length - 1; i >= 0; i--)
    {
        const candidate = [...records.slice(0, i), ...records.slice(i + 1)];
        if(candidate.length && await test(candidate))
            records = candidate;
    }
    for(let i = 0; i < records.length; i++)
    {
        if(records[i].kind !== 'chunk')
            continue;
        for(let span = records[i].bytes.length >> 1; span >= 1; span >>= 1)
            for(let at = 0; at + span <= records[i].bytes.length;)
            {
                const bytes = Buffer.concat([records[i].bytes.subarray(0, at), records[i].bytes.subarray(at + span)]);
                const candidate = [...records.slice(0, i), ...(bytes.length ? [{kind: 'chunk', bytes}] : []), ...records.slice(i + 1)];
                if(bytes.length && await test(candidate))
                    records = candidate;
                else
                    at += span;
            }
    }
    return {buffer: build(head, records), attempts};
}

function args(argv)
{
    const out = {seeds: '1-150', split: true, maxFailures: 5};
    for(let i = 0; i < argv.length; i++)
    {
        if(argv[i] === '--dump') out.dump = argv[++i];
        else if(argv[i] === '--out') out.out = argv[++i];
        else if(argv[i] === '--seeds') out.seeds = argv[++i];
        else if(argv[i] === '--no-split') out.split = false;
        else if(argv[i] === '--verbose') out.verbose = true;
        else if(argv[i] === '--max-failures') out.maxFailures = Number(argv[++i]);
        else
            out.bad = argv[i];
    }
    const range = /^(\d+)(?:-(\d+))?$/.exec(out.seeds || '');
    if(out.bad || !out.dump || !out.out || !range)
    {
        console.error('usage: node fuzz.mjs --dump <gweni_terminal_dump[.js]> --out <dir> [--seeds <first>-<last>] [--no-split] [--max-failures N] [--verbose]');
        process.exit(2);
    }
    out.first = Number(range[1]);
    out.last = Number(range[2] ?? range[1]);
    return out;
}

async function main()
{
    const options = args(process.argv.slice(2));
    const xterm = loadXterm('terminal_xterm_fuzz');
    const provider = widthProvider(dumpWidthTable(options.dump));
    mkdirSync(options.out, {recursive: true});
    const scratch = join(options.out, 'scratch.stream');
    const compare = async (buffer, split, xtermSplit) =>
    {
        writeFileSync(scratch, buffer);
        return compareStream(xterm, provider, options.dump, scratch, {split, xtermSplit});
    };

    let failed = 0, bytes = 0, last = options.first - 1;
    const remade = {ed1: 0, resize: 0};
    const splitDependent = [];
    for(let seed = options.first; seed <= options.last && failed < options.maxFailures; seed++)
    {
        if(options.verbose)
            console.error(`terminal_xterm_fuzz: seed ${seed}`);
        last = seed;
        const without = {};
        let buffer = generateStream(seed);
        let failures = await compare(buffer);
        for(let stopped; (stopped = xtermStopped(failures)) && without[stopped] === undefined;)
        {
            remade[stopped]++;
            without[stopped] = false;
            buffer = generateStream(seed, without);
            failures = await compare(buffer);
        }
        let split;
        if(!failures.length && options.split)
        {
            failures = await compare(buffer, split = 1);
            if(failures.length && !(await compare(buffer, 1, 1)).length)
            {
                splitDependent.push(seed);
                failures = [];
            }
        }
        bytes += buffer.length;
        if(!failures.length)
            continue;

        failed++;
        const how = split ? 'fed a byte at a time' : 'in chunks';
        const path = join(options.out, `fuzz_${seed}.stream`);
        writeFileSync(path, buffer);
        console.log(`terminal_xterm_fuzz: FAIL seed ${seed} (${how}), saved as ${path}:`);
        for(const f of failures.slice(0, 2))
        {
            console.log(`  at checkpoint ${JSON.stringify(f.label)}:`);
            for(const d of f.diffs.slice(0, 6))
                console.log(`    ${d}`);
        }
        const fails = async candidate => { const f = await compare(candidate, split); return f.length > 0 && !xtermStopped(f); };
        const {buffer: shrunk, attempts} = await shrink(buffer, fails);
        const shrunkPath = join(options.out, `fuzz_${seed}.shrunk.stream`);
        writeFileSync(shrunkPath, shrunk);
        const records = parseStream(shrunk);
        const input = Buffer.concat(records.records.filter(r => r.kind === 'chunk').map(r => r.bytes));
        console.log(`  shrunk in ${attempts} runs to ${shrunkPath}: ${records.rows}x${records.cols}` +
            `${records.records.some(r => r.kind !== 'chunk' && r.kind !== 'checkpoint') ? ' (with a resize or reset)' : ''}, ` +
            `${input.length} bytes ${JSON.stringify(input.toString('latin1'))}`);
        for(const f of (await compare(shrunk, split)).slice(0, 1))
            for(const d of f.diffs.slice(0, 6))
                console.log(`    ${d}`);
    }
    rmSync(scratch, {force: true});
    const count = last - options.first + 1;
    console.log(`terminal_xterm_fuzz: seeds ${options.first}-${last} (${count} streams, ${(bytes / 1024).toFixed(0)} KiB, ` +
        `${options.split ? 'in chunks and a byte at a time' : 'in chunks'}) against @xterm/headless ${xterm.version}, ` +
        `${failed} failed${failed >= options.maxFailures ? ' (stopped there)' : ''}; made again: ${remade.ed1} without ED 1, ` +
        `${remade.resize} without resizes; ${splitDependent.length} fed a byte at a time as xterm.js's own split gives` +
        `${splitDependent.length ? ` (seeds ${splitDependent.slice(0, 10).join(', ')}${splitDependent.length > 10 ? ', ...' : ''})` : ''}`);
    process.exitCode = failed ? 1 : 0;
}

if(process.argv[1] && process.argv[1].endsWith('fuzz.mjs'))
    await main();
