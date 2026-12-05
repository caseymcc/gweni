// Gweni
// Copyright (c) 2010 Facepunch Studios
// MIT License, see LICENSE
//
// terminal_xterm_parity: makes the generated streams and holds gweni's
// emulator to the pinned @xterm/headless on each (xtermParity.mjs):
// - the real programs of ptyStreams.py (less, bash, the curses htop-like
//   and vim-like screens, the vim-like one with IL/DL), run in a pty now;
// - the synthetic Ink, crossterm/ratatui and snapshot streams of
//   syntheticStreams.mjs.
// Each is compared at every checkpoint with gweni fed the stream's chunks,
// and again with gweni fed a byte at a time (the grid fed byte by byte must
// be the one fed in chunks, which both being xterm.js's shows). The
// accepted divergences are xtermParity.mjs's. Fails, naming each stream and
// its first differences, if any checkpoint differs.
//
//   node parity.mjs --dump <gweni_terminal_dump[.js]> --python <python3> --out <dir>

import { execFileSync } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { syntheticStreams } from './syntheticStreams.mjs';
import { compareStream, dumpWidthTable, loadXterm, widthProvider } from './xtermParity.mjs';

const here = dirname(fileURLToPath(import.meta.url));

function args(argv)
{
    const out = {};
    for(let i = 0; i < argv.length; i += 2)
        out[argv[i].replace(/^--/, '')] = argv[i + 1];
    if(!out.dump || !out.python || !out.out)
    {
        console.error('usage: node parity.mjs --dump <gweni_terminal_dump[.js]> --python <python3> --out <dir>');
        process.exit(2);
    }
    return out;
}

const options = args(process.argv.slice(2));
const xterm = loadXterm('terminal_xterm_parity');
const provider = widthProvider(dumpWidthTable(options.dump));

mkdirSync(options.out, {recursive: true});

const streams = execFileSync(options.python, [join(here, 'ptyStreams.py'), options.out], {encoding: 'utf8'})
    .split('\n').filter(Boolean);
for(const {name, bytes} of syntheticStreams())
{
    const path = join(options.out, `synthetic_${name}.stream`);
    writeFileSync(path, bytes);
    streams.push(path);
}

let failed = 0;
for(const path of streams)
    for(const split of [undefined, 1])
    {
        const failures = await compareStream(xterm, provider, options.dump, path, {split});
        const how = split ? 'fed a byte at a time' : 'in chunks';
        if(!failures.length)
        {
            console.log(`terminal_xterm_parity: ok ${path} (${how})`);
            continue;
        }
        failed++;
        console.log(`terminal_xterm_parity: FAIL ${path} (${how}): ${failures.length} checkpoint(s) differ`);
        for(const f of failures.slice(0, 3))
        {
            console.log(`  at checkpoint ${JSON.stringify(f.label)}:`);
            for(const d of f.diffs.slice(0, 8))
                console.log(`    ${d}`);
        }
    }
console.log(`terminal_xterm_parity: ${streams.length} streams against @xterm/headless ${xterm.version}, ${failed} failed`);
process.exitCode = failed ? 1 : 0;
