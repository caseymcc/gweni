// Gweni
// Copyright (c) 2010 Facepunch Studios
// MIT License, see LICENSE
//
// The stream file the terminal parity harness feeds to both emulators
// (gweni_terminal_dump, tests/terminal/dump.cpp, and @xterm/headless in
// xtermParity.mjs): a byte stream with its chunk boundaries and the points at
// which the two are compared. A text record a line, each chunk's bytes raw
// after its record:
//
//   gweni-terminal-stream 1            the first line
//   size <rows> <cols> [<scrollback>]  the emulator, before any other record
//   chunk <n>                          then n bytes and a newline: one feed()
//   checkpoint <label>                 compare the two here
//   resize <rows> <cols>
//   reset [<rows> <cols>]              a fresh emulator (at that size)
//
// The bytes need not be stable from one image to the next: both emulators
// get the same file, which the generators make at test time.

export const StreamVersion = 1;

export class StreamWriter
{
    constructor(rows, cols, scrollback)
    {
        this.parts = [Buffer.from(`gweni-terminal-stream ${StreamVersion}\nsize ${rows} ${cols}` +
            (scrollback === undefined ? '' : ` ${scrollback}`) + '\n')];
    }

    chunk(bytes)
    {
        const data = typeof bytes === 'string' ? Buffer.from(bytes, 'utf8') : Buffer.from(bytes);
        this.parts.push(Buffer.from(`chunk ${data.length}\n`), data, Buffer.from('\n'));
        return this;
    }

    checkpoint(label)
    {
        if(/[\n]/.test(label))
            throw new Error(`a checkpoint label holds a newline: ${JSON.stringify(label)}`);
        this.parts.push(Buffer.from(`checkpoint ${label}\n`));
        return this;
    }

    resize(rows, cols)
    {
        this.parts.push(Buffer.from(`resize ${rows} ${cols}\n`));
        return this;
    }

    reset(rows, cols)
    {
        this.parts.push(Buffer.from(rows === undefined ? 'reset\n' : `reset ${rows} ${cols}\n`));
        return this;
    }

    toBuffer()
    {
        return Buffer.concat(this.parts);
    }
}

// The stream as {rows, cols, scrollback, records}: each record {kind:
// 'chunk', bytes}, {kind: 'checkpoint', label}, {kind: 'resize', rows, cols}
// or {kind: 'reset', rows, cols} (no size: the same). Throws on a bad file.
export function parseStream(data)
{
    let pos = 0;
    const line = () =>
    {
        const end = data.indexOf(0x0a, pos);
        if(end < 0)
            throw new Error(`a record with no newline at byte ${pos}`);
        const text = data.subarray(pos, end).toString('latin1');
        pos = end + 1;
        return text;
    };
    const ints = (words, record) =>
    {
        const values = words.map(Number);
        if(values.some(v => !Number.isInteger(v) || v <= 0))
            throw new Error(`a bad record: ${record}`);
        return values;
    };

    if(line() !== `gweni-terminal-stream ${StreamVersion}`)
        throw new Error(`not a gweni-terminal-stream ${StreamVersion} file`);
    const size = line().split(' ');
    if(size[0] !== 'size' || size.length < 3 || size.length > 4)
        throw new Error(`the second record is not size <rows> <cols> [<scrollback>]`);
    const [rows, cols] = ints(size.slice(1, 3), size.join(' '));
    const stream = {rows, cols, scrollback: size.length > 3 ? Number(size[3]) : undefined, records: []};

    while(pos < data.length)
    {
        const record = line();
        const words = record.split(' ');
        switch(words[0])
        {
        case 'chunk':
        {
            const n = Number(words[1]);
            if(!Number.isInteger(n) || n < 0 || pos + n + 1 > data.length || data[pos + n] !== 0x0a)
                throw new Error(`a bad chunk record: ${record}`);
            stream.records.push({kind: 'chunk', bytes: data.subarray(pos, pos + n)});
            pos += n + 1;
            break;
        }
        case 'checkpoint':
            stream.records.push({kind: 'checkpoint', label: record.slice('checkpoint '.length)});
            break;
        case 'resize':
        {
            const [r, c] = ints(words.slice(1), record);
            stream.records.push({kind: 'resize', rows: r, cols: c});
            break;
        }
        case 'reset':
            if(words.length === 1)
                stream.records.push({kind: 'reset'});
            else
            {
                const [r, c] = ints(words.slice(1), record);
                stream.records.push({kind: 'reset', rows: r, cols: c});
            }
            break;
        default:
            throw new Error(`an unknown record: ${record}`);
        }
    }
    return stream;
}
