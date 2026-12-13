//
//  Gweni
//  Copyright (c) 2010 Facepunch Studios
//  MIT License, see LICENSE
//
//  web_input: the interactive pages, ControlTest's window and the OpenGLCore
//  demo, driven in the image's headless Chromium with real input events
//  (Playwright's mouse and keyboard, which the page receives as a person's).
//
//      node tests/web/interactive.mjs [--out <dir>] [--only <check>,...] <dir holding ControlTest.html and OpenGLCore.html>
//
//  Each page runs its window (app::initGlfwContext on emscripten-glfw, one
//  idle loop through app::runWindowLoop, a frame only when the canvas has
//  work); the script waits after each input for the page to settle: drawn,
//  then a tick with nothing to draw (frames.mjs, gweniRun.frames and .ticks,
//  web/pre.js),
//  reads the page's pixels as a screenshot of the canvas, and reads
//  ControlTest's state through what it exports (Module.ccall:
//  gweni_web_bounds_listing, the --dump-bounds listing of the window's canvas
//  as it is; gweni_web_focused_text) and OpenGLCore's (gweni_web_stats_overlay,
//  its stats overlay's state; gweni_web_depth_view, its depth view's). The
//  checks, each one "interactive.mjs: <check>: ok" line or a
//  "interactive.mjs: FAIL: <check>: ..." one:
//    button     ButtonDemo: a press on the "Text" button changes the pixels in
//               its bounds, and the release with the mouse moved off gives the
//               idle pixels back
//    typing     TextBoxDemo: a click on the first TextBox focuses it, and End,
//               "abc" and "é" (on no key of Playwright's US layout, so sent as
//               the browser's own key event, Input.dispatchKeyEvent, as a French
//               keyboard's "2" key sends it) leave its text as it was with
//               "abcé" after it
//    codeeditor CodeEditorDemo: a press on a line gives the editor the focus,
//               Tab puts spaces after the caret line's text and Ctrl+Z (after
//               "q" typed) undoes in the editor, the document's focus staying
//               where it was and both keydowns' defaults prevented by the
//               time they bubble to the window, so the browser moves no focus
//               and runs no undo of its own (read through
//               gweni_web_focused_text, a CodeEditor's caret line)
//    rawinput   RawInputDemo: a click on its pad (which asks for raw keys)
//               then F1..F8 and Ctrl+R, L, F, S and P: the pad's text is each
//               key as --key names it (gweni_web_focused_text) and each
//               keydown's default is prevented by the time it bubbles to the
//               window; F9..F12, ControlTest's tool keys, pressed twice each,
//               prevented too; over the demo's TextBox, which does not ask,
//               the same keys prevented as they always were (emscripten-glfw
//               prevents every keydown it handles but Ctrl+C, V and X) and
//               Ctrl+Shift+V's default left alone, so the browser fires the
//               paste event gweni's paste reads
//    terminal   TerminalDemo, its script stopped and what its Terminal sends
//               recorded (ControlTest's gweni_web_terminal), two lines with
//               an OSC 8 link fed to it: a click focuses it and the page's
//               text field (platform::setTextInputRect); "ls -la", "é" and
//               Return are sent as their UTF-8 and a CR; F1..F8 and Ctrl+R,
//               L, F, S and P send xterm's bytes, each keydown prevented;
//               F9..F12 (the tools', each pressed twice) send nothing and are
//               prevented; a double-click selects "hello" (the primary),
//               after which Ctrl+C still sends ^C and leaves the clipboard
//               alone and Ctrl+Shift+C puts "hello" there (read back with
//               navigator.clipboard.readText()); Ctrl+Shift+V sends the
//               clipboard's text, bracketed once mode 2004 is set, and a
//               middle click the selection; an input method's composition
//               through CDP (Input.imeSetComposition) shows in the pixels and
//               sends nothing, its commit (Input.insertText) its UTF-8; the
//               mouse on the link makes the canvas's cursor "pointer" and a
//               click on it tells onLinkClicked its url once; nothing on the
//               page's stderr
//    xterm      the same page with @xterm/xterm (the image's XTERM_VERSION)
//               loaded into it: each of a list of keys and chords (printable
//               keys, the editing and cursor keys with modifiers, F1..F8,
//               control and Alt chords), pressed into xterm.js's own textarea
//               and then into the focused Terminal, sends the same bytes
//               (xterm.js's onData, the Terminal's onInput), and again for
//               the cursor and keypad keys with the application cursor and
//               keypad modes written to both; xterm.js sending nothing for a
//               key fails it too (the page did not reach it)
//    wheel      ScrollControlDemo: a wheel notch over the first ScrollControl
//               moves its inner panel up
//    board      BoardDemo: a horizontal wheel (mouse.wheel(100, 0), the
//               browser's deltaX, which emscripten-glfw gives as GLFW's x
//               offset) over the first column's body moves the Board's inner
//               panel left, and not in y
//    cursor     CheckBoxDemo: the pointer over a LabelClickable makes the
//               canvas's CSS cursor "pointer", and off it "default"
//               (platform::setCursor on the web)
//    hidpi      ButtonDemo at devicePixelRatio 2 in a 640x480 CSS container: a
//               1280x960 canvas backing store, the canvas 640x480 logical and
//               its listing the one a capture at --size 640x480 --scale 2
//               lists in the same browser, and a press on "Text" changes its
//               pixels (the cursor mapped through the scale)
//    resize     the same page with the viewport grown so the container is
//               800x600 CSS: a 1600x1200 backing store and the listing of a
//               capture at --size 800x600 --scale 2
//    scale      ?scale=1.5 at devicePixelRatio 2 (an effective 3): a 1280x960
//               backing store, a 427x320 logical canvas (1280/3 rounded) and
//               the listing of a capture at --size 427x320 --scale 3
//    usage      ?bogus: the run ends with exit status 1 and ControlTest's
//               "unknown argument: --bogus" and usage on stderr, shown on the
//               page's #output panel
//    opengl     the OpenGLCore demo at 1024x768 CSS: a 1024x768 backing
//               store, and a click on the demo list's "Label" entry (found
//               through gweni_web_demo_entry) shows LabelDemo and changes the
//               canvas
//    stats      OpenGLCore.html?stats-overlay at 1024x768 CSS: the overlay is
//               open and the shell's Stats button on; a click on the button
//               closes it and turns the button off, changing the canvas, and a
//               second click opens it and turns the button on again (read
//               through OpenGLCore's gweni_web_stats_overlay export)
//    inspector  OpenGLCore: visible Inspector access; real mouse/key picking,
//               row reveal, complete gestures, empty clicks, held Escape/F12,
//               subsequent normal input and independent lookup inactivity
//    depth      OpenGLCore.html at 1024x768 CSS: the depth view is closed and
//               the shell's Depth button off; a click on the button opens the
//               view and turns the button on, changing the canvas, and Escape
//               (the view has the mouse) closes it and turns the button off
//               (read through OpenGLCore's gweni_web_depth_view export)
//    clipboard  TextBoxDemo with clipboard-read and clipboard-write granted:
//               in the first box, Ctrl+A over "copy me" and "é" typed, then
//               Ctrl+C, puts that text on the browser's clipboard
//               (navigator.clipboard.readText() in the page), written in the
//               copy event (Module.gweniClipboard.writes); text the page
//               put on the clipboard (writeText) since, pasted with Ctrl+A
//               and Ctrl+V, is in the box in that keystroke, not the text
//               copied before it, and was answered by the page's paste event
//               (Module.gweniClipboard.answers: the headless shell fires a
//               native paste event for Playwright's Ctrl+V, so no synthetic
//               ClipboardEvent is dispatched; without one the check fails,
//               saying so); a PNG the page put on the clipboard
//               (navigator.clipboard.write), pasted with Ctrl+V while the page
//               has Module.gweniPasteFiles, is answered 'files', gives that
//               function the one image/png File and leaves the box's text as
//               it was; Ctrl+A and Ctrl+X empty the box and put its text
//               on the clipboard, written in the cut event; and a click on the demo's Copy button
//               (platform::setClipboardText from its press, written through
//               navigator.clipboard.writeText) puts the first box's text there.
//               No line on the page's stderr (the in-process clipboard's
//               "in-process only" line included)
//    codeview   CodeViewDemo with clipboard-read and clipboard-write granted:
//               the mouse over the install command's view shows its copy
//               button (internal::CodeViewCopyButton, visible in the listing
//               inside the view); with the mouse moved off, one move straight
//               onto the button and a press and release with no move between
//               (platform::setClipboardText from its press) put the whole
//               command on the browser's
//               clipboard (navigator.clipboard.readText()), with no line on
//               the page's stderr
//    image      ControlTest.html?control=ImageGridDemo: the page fetch()es a
//               64x48 PNG served beside it (its left half orange, its right
//               teal), copies it into a Module._malloc buffer and hands it to
//               ControlTest's gweni_web_set_image for the grid's empty cell
//               (ImagePanel::setImageData), freeing the buffer after; the cell
//               then shows both halves where Fit places them
//    idle       ControlTest.html?control=ButtonDemo, settled: over 30 more
//               animation-frame callbacks (gweniRun.ticks) it draws no frame
//               (gweniRun.frames stands still), and a post through
//               ControlTest's gweni_web_post (Canvas::post of a redraw(), as a
//               page's own callback would post) draws exactly one, the next
//               30 ticks none
//    cjk        ControlTest.html?control=UnicodeTextDemo, its lazy CJK face's
//               request held: the first frame asks for resources-lazy/ once
//               (SlotRenderer::lazyFacePending, the CJK line drawn) and, while
//               it is held, the window draws its CJK as missing glyphs: its
//               listing is that of a capture whose face is an empty file (the
//               glyphs all missing) and the CJK labels' pixels are that
//               capture's; released, the face arrives (gweni_web_glyph_fallback:
//               fetched once, arrived once), textLayoutSerial() is raised once,
//               and the listing and the CJK labels' pixels are those of a
//               capture that has the face, with no second request
//    nocjk      ButtonDemo (idle) and the lazy OpenGLCore demo shell (opengl):
//               neither asks for anything under resources-lazy/
//    cjkfail    UnicodeTextDemo with the face's request failing (aborted): one
//               request, one stderr line saying it could not be fetched, the
//               window's listing that of the missing-face capture, and no
//               second request after CJK typed into the demo's TextBox misses
//               the face again
//    cjkshell   OpenGLCore.html?eager-pages builds UnicodeTextDemo hidden at
//               start-up and measures its CJK labels: nothing under
//               resources-lazy/ is asked for until its URL-changed handler (a
//               pushState and a popstate, as back and forward show a page)
//               shows that page, which then asks for the face once, and it
//               arrives
//  It also fails on any console error or uncaught exception in any page, and
//  unless every page made a WebGL 2 context on ANGLE's SwiftShader with at
//  least 24 depth bits (run.mjs' conditions). The page's container is the
//  viewport less the shell's 96 CSS px #output panel (web/shell.html).
//  --out keeps the screenshots of each check there.
//

import { inspectorWorkflow } from './inspector.mjs';

import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { mkdirSync, mkdtempSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { extname, join, normalize, resolve, sep } from 'node:path';

import { firstFrame, settle } from './frames.mjs';
import { decodePng, encodePng } from './png.mjs';
import { isSwiftShader, launchOptions, loadPlaywright } from './probe.mjs';
import { runPage } from './run.mjs';

const usage = 'usage: node interactive.mjs [--out <dir>] [--only <check>,...] <dir holding ControlTest.html and OpenGLCore.html>';
const outputPanel = 96;     // the shell's #output height, CSS px

let failures = 0;
function fail(check, message)
{
    ++failures;
    console.error(`interactive.mjs: FAIL: ${check}: ${message}`);
}
function pass(check, detail)
{
    console.log(`interactive.mjs: ${check}: ok${detail ? `, ${detail}` : ''}`);
}

const mimeTypes = {
    '.html': 'text/html',
    '.js': 'text/javascript',
    '.wasm': 'application/wasm',
    '.data': 'application/octet-stream',
    '.png': 'image/png',
};

// The page directory on a loopback port, nothing outside it, and \a extra:
// files of no build served beside the pages, by name.
function serve(root, extra = {})
{
    const server = createServer((request, response) =>
    {
        const name = decodeURIComponent(new URL(request.url, 'http://localhost').pathname).replace(/^\//, '');
        const path = normalize(join(root, name));
        let body = null;
        try
        {
            if(Object.prototype.hasOwnProperty.call(extra, name))
                body = extra[name];
            else if((path === root || path.startsWith(root + sep)) && statSync(path).isFile())
                body = readFileSync(path);
        }
        catch(e)
        {
            body = null;
        }
        if(body === null)
        {
            response.writeHead(404);
            response.end();
            return;
        }
        response.writeHead(200, { 'Content-Type': mimeTypes[extname(path)] ?? 'application/octet-stream', 'Cache-Control': 'no-store' });
        response.end(body);
    });
    return new Promise((resolvePromise, reject) =>
    {
        server.once('error', reject);
        server.listen(0, '127.0.0.1', () => resolvePromise(server));
    });
}

// The controls of a --dump-bounds listing with their bounds made absolute
// (each line's bounds are in its parent's coordinates), in the listing's order.
function parseListing(listing)
{
    const controls = [];
    const origins = [];
    for(const line of listing.split('\n'))
    {
        const match = /^( *)(\S+) bounds=\((-?\d+), (-?\d+), (-?\d+), (-?\d+)\).* visible=(yes|no)( inner)?$/.exec(line);
        if(!match)
            continue;
        const depth = match[1].length/2;
        const parent = depth > 0 ? origins[depth - 1] : { x: 0, y: 0 };
        const x = parent.x + Number(match[3]), y = parent.y + Number(match[4]);
        origins[depth] = { x, y };
        controls.push({ type: match[2], x, y, w: Number(match[5]), h: Number(match[6]), visible: match[7] === 'yes', inner: !!match[8], depth });
    }
    return controls;
}

function listingSize(listing)
{
    const match = /^# control=\S+ size=(\d+)x(\d+)/.exec(listing);
    return match ? `${match[1]}x${match[2]}` : null;
}

// The line where two listings first differ, for a failure.
function firstDifference(a, b)
{
    const x = a.split('\n'), y = b.split('\n');
    for(let i = 0; i < Math.max(x.length, y.length); ++i)
        if(x[i] !== y[i])
            return `line ${i + 1}: window "${x[i] ?? '(none)'}", capture "${y[i] ?? '(none)'}"`;
    return null;
}

class Session
{
    constructor(browser, base, out)
    {
        this.browser = browser;
        this.base = base;
        this.out = out;
        this.errors = [];
        this.lazyRequests = {};
    }

    // A page of the build dir at a viewport (CSS px) and devicePixelRatio,
    // once it has drawn and settled (or, \a untilExit, once its run has
    // ended); null after a failure of the check.
    async open(check, path, viewport, deviceScaleFactor = 1, untilExit = false, permissions = [], setup = null)
    {
        const context = await this.browser.newContext({ viewport, deviceScaleFactor });
        if(permissions.length)
            await context.grantPermissions(permissions, { origin: this.base });
        if(setup)
            await setup(context);
        const page = await context.newPage();
        this.lazyRequests[check] = 0;
        page.on('request', request => { if(request.url().includes('/resources-lazy/')) ++this.lazyRequests[check]; });
        page.on('console', msg => { if(msg.type() === 'error') this.errors.push(`${check}: console error: ${msg.text()}`); });
        page.on('pageerror', err => this.errors.push(`${check}: uncaught exception: ${err.stack || err.message}`));
        await page.goto(`${this.base}/${path}`, { waitUntil: 'commit' });
        try
        {
            if(untilExit)
                await page.waitForFunction(() => window.gweniRun && window.gweniRun.done, null, { timeout: 300000, polling: 100 });
            else
                await firstFrame(page);
        }
        catch(e)
        {
            fail(check, untilExit ? `${path} did not end in 300 s` : `${path} drew no frames in 300 s`);
            await context.close();
            return null;
        }
        if(untilExit)
            return { page, context };
        const webgl = await page.evaluate(() => window.gweniRun.webgl);
        if(!webgl || !webgl.webgl2)
            fail(check, `${path} made no WebGL 2 context`);
        else if(!isSwiftShader(webgl.renderer))
            fail(check, `${path}: asked for ANGLE on SwiftShader, got ${webgl.renderer}`);
        else if(!(webgl.depthBits >= 24))
            fail(check, `${path}'s WebGL 2 context has DEPTH_BITS ${webgl.depthBits}`);
        return { page, context };
    }

    // Waits until the page has drawn \a count more frames, or settled
    // (frames.mjs: the window's loop is idle, so a settled page draws none).
    async frames(page, count = 3)
    {
        await settle(page, count);
    }

    // The canvas inside a rect (CSS px), as PNG bytes, kept under --out.
    async shot(page, rect, name)
    {
        const png = await page.screenshot({ clip: rect });
        if(this.out)
            writeFileSync(join(this.out, `${name}.png`), png);
        return png;
    }
}

const listingOf = page => page.evaluate(() => Module.ccall('gweni_web_bounds_listing', 'string', [], []));
const focusedText = page => page.evaluate(() => Module.ccall('gweni_web_focused_text', 'string', [], []));
const backingSize = page => page.evaluate(() => `${Module.canvas.width}x${Module.canvas.height}`);

// A control's rect in CSS px, from its logical bounds at \a unit CSS px per
// logical unit.
function cssRect(control, unit = 1)
{
    return { x: control.x*unit, y: control.y*unit, width: control.w*unit, height: control.h*unit };
}
const centre = rect => ({ x: rect.x + rect.width/2, y: rect.y + rect.height/2 });

// The --dump-bounds listing of a capture in the same browser (run.mjs).
async function captureListing(page, control, size, scale)
{
    const out = mkdtempSync(join(tmpdir(), 'gweni-web-input-'));
    const status = await runPage({ page, args: ['--headless', '--control', control, '--size', size, '--scale', String(scale), '--dump-bounds', '/out/bounds.txt'],
        out, mounts: [], timeout: 300, swiftShader: true, webgl2: true, quiet: true });
    if(status !== 0)
        return null;
    return readFileSync(join(out, 'bounds.txt'), 'utf8');
}

// \a count more animation-frame callbacks after \a start (gweniRun's frames
// and ticks then); the frames drawn meanwhile. A start read in the same
// evaluate as an input or a post sees no tick between them.
async function framesOverTicks(page, count, start = null)
{
    if(!start)
        start = await page.evaluate(() => ({ frames: gweniRun.frames, ticks: gweniRun.ticks }));
    await page.waitForFunction(target => gweniRun.ticks >= target, start.ticks + count, { timeout: 60000, polling: 16 });
    return (await page.evaluate(() => gweniRun.frames)) - start.frames;
}

async function checkIdle(s)
{
    const opened = await s.open('idle', 'ControlTest.html?control=ButtonDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const idleFrames = await framesOverTicks(page, 30);
    // the post and the counts it starts from in one task, between two ticks
    const start = await page.evaluate(() => ({ frames: gweniRun.frames, ticks: gweniRun.ticks,
        posted: Module.ccall('gweni_web_post', 'string', [], []) }));
    const posted = start.posted;
    const postFrames = await framesOverTicks(page, 30, start);
    const afterFrames = await framesOverTicks(page, 30);

    if(idleFrames !== 0)
        fail('idle', `the settled page drew ${idleFrames} frame(s) over 30 ticks`);
    else if(posted !== 'posted')
        fail('idle', `gweni_web_post said "${posted}"`);
    else if(postFrames !== 1)
        fail('idle', `the post drew ${postFrames} frame(s) over the next 30 ticks, not 1`);
    else if(afterFrames !== 0)
        fail('idle', `${afterFrames} frame(s) were drawn over the 30 ticks after the post's`);
    else
        pass('idle', 'no frame over 30 idle ticks, one for a post, then none');
    if(s.lazyRequests.idle !== 0)
        fail('nocjk', `ButtonDemo asked for resources-lazy/ ${s.lazyRequests.idle} time(s)`);
    else
        pass('nocjk', 'ButtonDemo asked for nothing under resources-lazy/');
    await context.close();
}

async function checkButton(s)
{
    const opened = await s.open('button', 'ControlTest.html?control=ButtonDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const buttons = parseListing(await listingOf(page)).filter(c => c.type === 'Button' && c.visible);
    if(buttons.length < 2)
        return fail('button', `ButtonDemo lists ${buttons.length} visible Button(s)`);
    const rect = cssRect(buttons[1]);   // "Text"
    await page.mouse.move(600, 400);
    await s.frames(page);
    const idle = await s.shot(page, rect, 'button-idle');
    await page.mouse.move(centre(rect).x, centre(rect).y);
    await page.mouse.down();
    await s.frames(page);
    const pressed = await s.shot(page, rect, 'button-pressed');
    await page.mouse.up();
    await page.mouse.move(600, 400);
    await s.frames(page);
    const released = await s.shot(page, rect, 'button-released');
    if(idle.equals(pressed))
        fail('button', 'a press on the "Text" button left its pixels as they were');
    else if(!idle.equals(released))
        fail('button', 'the release with the mouse moved off did not give back the idle pixels');
    else
        pass('button', `"Text" at (${rect.x}, ${rect.y}, ${rect.width}, ${rect.height})`);
    await context.close();
}

async function checkTyping(s)
{
    const opened = await s.open('typing', 'ControlTest.html?control=TextBoxDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const box = parseListing(await listingOf(page)).find(c => c.type === 'TextBox' && c.visible);
    if(!box)
        return fail('typing', 'TextBoxDemo lists no visible TextBox');
    const at = centre(cssRect(box));
    await page.mouse.click(at.x, at.y);
    await s.frames(page);
    const before = await focusedText(page);
    await page.keyboard.press('End');
    await page.keyboard.type('abc');
    // "é" is on no key of Playwright's US layout, so it is sent as the browser's
    // own key event, as a French keyboard's "2" key sends it
    const cdp = await context.newCDPSession(page);
    for(const type of ['keyDown', 'keyUp'])
        await cdp.send('Input.dispatchKeyEvent', { type, key: 'é', code: 'Digit2', windowsVirtualKeyCode: 50,
            ...(type === 'keyDown' ? { text: 'é', unmodifiedText: 'é' } : {}) });
    await s.frames(page);
    const after = await focusedText(page);
    if(after !== before + 'abcé')
        fail('typing', `the focused TextBox holds ${JSON.stringify(after)}, not ${JSON.stringify(before + 'abcé')}`);
    else
        pass('typing', `${JSON.stringify(before)} became ${JSON.stringify(after)}`);
    await context.close();
}

async function checkWheel(s)
{
    const opened = await s.open('wheel', 'ControlTest.html?control=ScrollControlDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const innerOf = controls =>
    {
        const i = controls.findIndex(c => c.type === 'ScrollControl' && c.visible);
        return i < 0 ? null : { scroll: controls[i], inner: controls.slice(i + 1).find(c => c.inner && c.depth === controls[i].depth + 1) };
    };
    const before = innerOf(parseListing(await listingOf(page)));
    if(!before || !before.inner)
        return fail('wheel', 'ScrollControlDemo lists no visible ScrollControl with an inner panel');
    const at = centre(cssRect(before.scroll));
    await page.mouse.move(at.x, at.y);
    await page.mouse.wheel(0, 100);
    await s.frames(page);
    const after = innerOf(parseListing(await listingOf(page)));
    if(!(after && after.inner && after.inner.y < before.inner.y))
        fail('wheel', `the inner panel stayed at y=${before.inner.y}${after && after.inner ? ` (now ${after.inner.y})` : ''}`);
    else
        pass('wheel', `inner panel y ${before.inner.y} -> ${after.inner.y}`);
    await context.close();
}

// A horizontal wheel (the browser's deltaX, GLFW's x offset) over a column's
// body: the body's own wheel is vertical, so the board takes it.
async function checkBoard(s)
{
    const opened = await s.open('board', 'ControlTest.html?control=BoardDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const parts = controls =>
    {
        const i = controls.findIndex(c => c.type === 'Board' && c.visible);
        const body = controls.find(c => c.type === 'BoardColumnBody' && c.visible);
        return i < 0 ? null : { board: controls[i], body,
            inner: controls.slice(i + 1).find(c => c.inner && c.depth === controls[i].depth + 1) };
    };
    const before = parts(parseListing(await listingOf(page)));
    if(!before || !before.inner || !before.body)
        return fail('board', 'BoardDemo lists no visible Board with an inner panel and a column body');
    const at = centre(cssRect(before.body));
    await page.mouse.move(at.x, at.y);
    await s.frames(page);
    await page.mouse.wheel(100, 0);
    await s.frames(page);
    const after = parts(parseListing(await listingOf(page)));
    if(!(after && after.inner && after.inner.x < before.inner.x))
        fail('board', `the board's inner panel stayed at x=${before.inner.x}${after && after.inner ? ` (now ${after.inner.x})` : ''}`);
    else if(after.inner.y !== before.inner.y)
        fail('board', `the board's inner panel moved in y, ${before.inner.y} -> ${after.inner.y}`);
    else
        pass('board', `inner panel x ${before.inner.x} -> ${after.inner.x}`);
    await context.close();
}

async function checkCursor(s)
{
    const opened = await s.open('cursor', 'ControlTest.html?control=CheckBoxDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const label = parseListing(await listingOf(page)).find(c => c.type === 'LabelClickable' && c.visible);
    if(!label)
        return fail('cursor', 'CheckBoxDemo lists no visible LabelClickable');
    const at = centre(cssRect(label));
    await page.mouse.move(at.x, at.y);
    await s.frames(page);
    const over = await page.evaluate(() => Module.canvas.style.cursor);
    await page.mouse.move(630, 470);
    await s.frames(page);
    const off = await page.evaluate(() => Module.canvas.style.cursor);
    if(over !== 'pointer' || off !== 'default')
        fail('cursor', `the canvas's CSS cursor is "${over}" over a LabelClickable and "${off}" off it, not "pointer" and "default"`);
    else
        pass('cursor', '"pointer" over a LabelClickable, "default" off it');
    await context.close();
}

// The window's backing store and listing against a capture's.
async function checkWindowSize(s, check, page, backing, logical, captureSize, scale, controlPage)
{
    const size = await backingSize(page);
    const listing = await listingOf(page);
    const captured = await captureListing(controlPage, 'ButtonDemo', captureSize, scale);
    if(size !== backing)
        return fail(check, `the canvas's backing store is ${size}, not ${backing}`);
    if(listingSize(listing) !== logical)
        return fail(check, `the canvas is ${listingSize(listing)} logical, not ${logical}`);
    if(captured === null)
        return fail(check, `the capture at --size ${captureSize} --scale ${scale} failed`);
    const difference = firstDifference(listing, captured);
    if(difference)
        return fail(check, `the listing is not the capture's at --size ${captureSize} --scale ${scale}: ${difference}`);
    pass(check, `backing store ${size}, ${logical} logical, the listing of a capture at --size ${captureSize} --scale ${scale}`);
}

async function checkHiDpi(s, controlPage)
{
    const opened = await s.open('hidpi', 'ControlTest.html?control=ButtonDemo', { width: 640, height: 480 + outputPanel }, 2);
    if(!opened)
        return;
    const { page, context } = opened;
    await checkWindowSize(s, 'hidpi', page, '1280x960', '640x480', '640x480', 2, controlPage);

    // the cursor through the scale: a press on "Text" changes its pixels
    const rect = cssRect(parseListing(await listingOf(page)).filter(c => c.type === 'Button' && c.visible)[1]);
    await page.mouse.move(600, 400);
    await s.frames(page);
    const idle = await s.shot(page, rect, 'hidpi-idle');
    await page.mouse.move(centre(rect).x, centre(rect).y);
    await page.mouse.down();
    await s.frames(page);
    const pressed = await s.shot(page, rect, 'hidpi-pressed');
    await page.mouse.up();
    if(idle.equals(pressed))
        fail('hidpi', 'a press on the "Text" button at devicePixelRatio 2 left its pixels as they were');
    else
        pass('hidpi', 'a press on "Text" changes its pixels');

    await page.setViewportSize({ width: 800, height: 600 + outputPanel });
    await page.waitForFunction(() => Module.canvas.width === 1600, null, { timeout: 60000 }).catch(() => {});
    await s.frames(page);
    await checkWindowSize(s, 'resize', page, '1600x1200', '800x600', '800x600', 2, controlPage);
    await context.close();
}

async function checkScale(s, controlPage)
{
    const opened = await s.open('scale', 'ControlTest.html?control=ButtonDemo&scale=1.5', { width: 640, height: 480 + outputPanel }, 2);
    if(!opened)
        return;
    const { page, context } = opened;
    await checkWindowSize(s, 'scale', page, '1280x960', '427x320', '427x320', 3, controlPage);
    await context.close();
}

async function checkUsage(s)
{
    const opened = await s.open('usage', 'ControlTest.html?bogus', { width: 640, height: 480 + outputPanel }, 1, true);
    if(!opened)
        return;
    const { page, context } = opened;
    const run = await page.evaluate(() => ({ exitCode: gweniRun.exitCode, done: gweniRun.done,
        stderr: gweniRun.output.filter(l => l.stream === 'stderr').map(l => l.text).join('\n'),
        panel: document.getElementById('output').textContent }));
    if(!run.done || run.exitCode !== 1)
        fail('usage', `?bogus ended with exit status ${run.exitCode}, not 1`);
    else if(!run.stderr.includes('ControlTest: unknown argument: --bogus') || !/usage/i.test(run.stderr))
        fail('usage', `stderr was ${JSON.stringify(run.stderr.slice(0, 200))}`);
    else if(!run.panel.includes('unknown argument: --bogus'))
        fail('usage', 'the page\'s #output panel does not show the error');
    else
        pass('usage', 'exit status 1, the error and usage on stderr and the page');
    await context.close();
}

async function checkOpenGLCore(s)
{
    const opened = await s.open('opengl', 'OpenGLCore.html', { width: 1024, height: 768 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const size = await backingSize(page);
    const whole = { x: 0, y: 0, width: 1024, height: 768 };
    await page.mouse.move(1000, 750);
    await s.frames(page);
    const before = await s.shot(page, whole, 'opengl-before');
    // the demo list's "Label" entry, under "Basic", found from the shell
    // (gweni_web_demo_entry), so a new row above it does not move the click
    const entry = await page.evaluate(() => Module.ccall('gweni_web_demo_entry', 'string', ['string'], ['LabelDemo']));
    const [ex, ey, ew, eh] = entry.split(',').map(Number);
    if(!entry || [ex, ey, ew, eh].some(Number.isNaN))
    {
        await context.close();
        return fail('opengl', `the shell shows no LabelDemo entry (gweni_web_demo_entry gave ${JSON.stringify(entry)})`);
    }
    const origin = await page.evaluate(() => { const r = Module.canvas.getBoundingClientRect(); return { x: r.left, y: r.top }; });
    await page.mouse.click(origin.x + ex + ew/2, origin.y + ey + eh/2);
    await s.frames(page, 5);
    const after = await s.shot(page, whole, 'opengl-after');
    const shown = /^demo=(\S*)/.exec(await page.evaluate(() => Module.ccall('gweni_web_navigation', 'string', [], [])));
    if(size !== '1024x768')
        fail('opengl', `the canvas's backing store is ${size}, not 1024x768`);
    else if(!shown || shown[1] !== 'LabelDemo')
        fail('opengl', `a click on the demo list's Label entry shows ${shown ? shown[1] : 'nothing'}, not LabelDemo`);
    else if(before.equals(after))
        fail('opengl', 'a click on the demo list changed nothing');
    else
        pass('opengl', 'backing store 1024x768, a click on the demo list\'s Label entry shows LabelDemo and changes the canvas');
    if(s.lazyRequests.opengl !== 0)
        fail('nocjk', `the OpenGLCore demo shell asked for resources-lazy/ ${s.lazyRequests.opengl} time(s)`);
    else
        pass('nocjk', 'the lazy OpenGLCore demo shell asked for nothing under resources-lazy/');
    await context.close();
}

const statsOverlayState = page => page.evaluate(() => Module.ccall('gweni_web_stats_overlay', 'string', [], []));

// "overlay=open button=on rect=x,y,w,h" -> { overlay, button, rect }
function parseStatsState(text)
{
    const match = /^overlay=(\w+) button=(\w+) rect=(-?\d+),(-?\d+),(\d+),(\d+)$/.exec(text);
    if(!match)
        return null;
    const [x, y, w, h] = match.slice(3).map(Number);
    return { overlay: match[1], button: match[2], rect: { x, y, width: w, height: h } };
}

async function checkStatsButton(s)
{
    const opened = await s.open('stats', 'OpenGLCore.html?stats-overlay', { width: 1024, height: 768 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const whole = { x: 0, y: 0, width: 1024, height: 768 };
    const first = parseStatsState(await statsOverlayState(page));
    if(!first)
    {
        fail('stats', `gweni_web_stats_overlay gave no state`);
        await context.close();
        return;
    }
    // the canvas is 1024x768 logical at devicePixelRatio 1: a unit is a CSS px
    const at = centre(first.rect);
    const open = await s.shot(page, whole, 'stats-open');
    await page.mouse.click(at.x, at.y);
    await s.frames(page, 5);
    const second = parseStatsState(await statsOverlayState(page));
    const closed = await s.shot(page, whole, 'stats-closed');
    await page.mouse.click(at.x, at.y);
    await s.frames(page, 5);
    const third = parseStatsState(await statsOverlayState(page));
    const describe = state => state ? `overlay ${state.overlay}, button ${state.button}` : 'no state';

    if(first.overlay !== 'open' || first.button !== 'on')
        fail('stats', `?stats-overlay started with ${describe(first)}, not overlay open, button on`);
    else if(!second || second.overlay !== 'closed' || second.button !== 'off')
        fail('stats', `a click on the Stats button left ${describe(second)}, not overlay closed, button off`);
    else if(open.equals(closed))
        fail('stats', 'closing the overlay with the Stats button changed nothing on the canvas');
    else if(!third || third.overlay !== 'open' || third.button !== 'on')
        fail('stats', `a second click left ${describe(third)}, not overlay open, button on`);
    else
        pass('stats', `the Stats button at (${first.rect.x}, ${first.rect.y}) closes the overlay and opens it again`);
    await context.close();
}

// gweni_web_depth_view(on): -1 only reads, "view=open button=on rect=x,y,w,h"
const depthViewState = page => page.evaluate(() => Module.ccall('gweni_web_depth_view', 'string', ['number'], [-1]));

function parseDepthState(text)
{
    const match = /^view=(\w+) button=(\w+) rect=(-?\d+),(-?\d+),(\d+),(\d+)$/.exec(text);
    if(!match)
        return null;
    const [x, y, w, h] = match.slice(3).map(Number);
    return { view: match[1], button: match[2], rect: { x, y, width: w, height: h } };
}

async function checkDepthButton(s)
{
    const opened = await s.open('depth', 'OpenGLCore.html', { width: 1024, height: 768 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const whole = { x: 0, y: 0, width: 1024, height: 768 };
    const first = parseDepthState(await depthViewState(page));
    if(!first)
    {
        fail('depth', `gweni_web_depth_view gave no state`);
        await context.close();
        return;
    }
    const at = centre(first.rect);
    const before = await s.shot(page, whole, 'depth-before');
    await page.mouse.click(at.x, at.y);
    await s.frames(page, 5);
    const second = parseDepthState(await depthViewState(page));
    const open = await s.shot(page, whole, 'depth-open');
    // the view has the mouse: the way out is Escape
    await page.keyboard.press('Escape');
    await s.frames(page, 5);
    const third = parseDepthState(await depthViewState(page));
    const describe = state => state ? `view ${state.view}, button ${state.button}` : 'no state';

    if(first.view !== 'closed' || first.button !== 'off')
        fail('depth', `the demo started with ${describe(first)}, not view closed, button off`);
    else if(!second || second.view !== 'open' || second.button !== 'on')
        fail('depth', `a click on the Depth button left ${describe(second)}, not view open, button on`);
    else if(before.equals(open))
        fail('depth', 'opening the depth view with the Depth button changed nothing on the canvas');
    else if(!third || third.view !== 'closed' || third.button !== 'off')
        fail('depth', `Escape left ${describe(third)}, not view closed, button off`);
    else
        pass('depth', `the Depth button at (${first.rect.x}, ${first.rect.y}) opens the view and Escape closes it, the button following`);
    await context.close();
}

// inspector: visible shell entry, temporary picking and complete input gestures.
async function checkInspector(s)
{
    const opened = await s.open('inspector', 'OpenGLCore.html?demo=ButtonDemo', { width: 1280, height: 800 + outputPanel });
    if(!opened) return;
    const { page, context } = opened;
    const buttonState = () => page.evaluate(() => Module.ccall('gweni_web_inspector_button', 'string', [], []).split(','));
    try
    {
        await inspectorWorkflow(page, {
            openVisible: async () => {
                const [x, y, w, h] = (await buttonState()).slice(0, 4).map(Number);
                await page.mouse.click(x+w/2, y+h/2);
            },
            followsOpen: async open => (await buttonState())[4] === (open ? 'on' : 'off'),
            settle: () => s.frames(page, 8),
            shot: name => s.shot(page, { x: 0, y: 0, width: 1280, height: 800 }, `inspector-${name}`)
        });
        pass('inspector', 'visible access, hover/pick/reveal, empty click, held Escape/F12, normal input and lookup inactivity');
    }
    catch(e) { fail('inspector', e.message); }
    finally { await context.close(); }
}

// RawInputDemo: its pad asks for raw keys (docs/architecture.md -> "The raw
// key path"), so F1..F8 and Ctrl+R, L, F, S and P reach it as the keyboard
// names them (its text is the last press, read through
// gweni_web_focused_text), each keydown's default prevented by the time it
// bubbles to the window, so the browser neither reloads, finds, saves nor
// prints. F9..F12 are ControlTest's tool keys, before the canvas: each is
// pressed twice (open, close) and prevented too. Then the same keys over the
// demo's TextBox, which does not ask: their defaults as they were before the
// raw key path (emscripten-glfw prevents every keydown it handles but Ctrl+C,
// Ctrl+V and Ctrl+X), and Ctrl+Shift+V's default left alone, so the browser
// still fires the paste event gweni's paste reads.
const rawKeys = [
    ...['F1', 'F2', 'F3', 'F4', 'F5', 'F6', 'F7', 'F8'].map(key => ({ press: key, name: key.toLowerCase() })),
    ...['r', 'l', 'f', 's', 'p'].map(key => ({ press: `Control+${key}`, name: `ctrl+${key}` })),
];
const toolKeys = ['F9', 'F10', 'F11', 'F12'];

async function checkRawInput(s)
{
    const opened = await s.open('rawinput', 'ControlTest.html?control=RawInputDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const listed = parseListing(await listingOf(page));
    const pad = listed.find(c => c.type === 'RawInputPad' && c.visible);
    const box = listed.find(c => c.type === 'TextBox' && c.visible);
    if(!pad || !box)
        return fail('rawinput', `RawInputDemo lists ${pad ? '' : 'no visible RawInputPad'}${!pad && !box ? ' and ' : ''}${box ? '' : 'no visible TextBox'}`);
    await page.evaluate(() =>
    {
        window.gweniKeys = [];
        window.addEventListener('keydown', e => window.gweniKeys.push({ key: e.key, ctrl: e.ctrlKey, shift: e.shiftKey, prevented: e.defaultPrevented }));
    });
    const lastKey = () => page.evaluate(() => window.gweniKeys[window.gweniKeys.length - 1] || null);

    const padAt = centre(cssRect(pad));
    await page.mouse.click(padAt.x, padAt.y);
    await s.frames(page);
    const problems = [];
    for(const { press, name } of rawKeys)
    {
        await page.keyboard.press(press);
        await s.frames(page);
        const shown = await focusedText(page);
        const key = await lastKey();
        if(shown !== name)
            problems.push(`${press} left the pad's text ${JSON.stringify(shown)}, not ${JSON.stringify(name)}`);
        if(!key || !key.prevented)
            problems.push(`${press}'s keydown over the pad ${key ? 'was not prevented' : 'never reached the window'}`);
    }
    for(const press of toolKeys)
    {
        for(let i = 0; i < 2; ++i)
        {
            await page.keyboard.press(press);
            await s.frames(page);
            const key = await lastKey();
            if(!key || !key.prevented)
                problems.push(`${press}'s keydown (a tool key) ${key ? 'was not prevented' : 'never reached the window'}`);
        }
    }

    // the TextBox, which does not ask
    const boxAt = centre(cssRect(box));
    await page.mouse.click(boxAt.x, boxAt.y);
    await s.frames(page);
    const overBox = [];
    for(const { press } of rawKeys)
    {
        await page.keyboard.press(press);
        await s.frames(page);
        const key = await lastKey();
        overBox.push(`${press}=${key ? (key.prevented ? 'prevented' : 'default') : 'none'}`);
    }
    await page.keyboard.press('Control+Shift+v');
    await s.frames(page);
    const paste = await lastKey();
    if(!paste || paste.prevented)
        problems.push(`Ctrl+Shift+V's keydown over the TextBox ${paste ? 'was prevented, so no paste event comes' : 'never reached the window'}`);
    const unprevented = overBox.filter(entry => !entry.endsWith('=prevented'));
    if(unprevented.length)
        problems.push(`over the TextBox, as before the raw key path, every one of these keydowns is prevented by emscripten-glfw, but: ${unprevented.join(', ')}`);

    if(problems.length)
        fail('rawinput', problems.join('; '));
    else
        pass('rawinput', `the pad got ${rawKeys.map(k => k.name).join(', ')}, every keydown prevented (and F9..F12's, the tools'); over the TextBox ${overBox.join(', ')}, Ctrl+Shift+V left to the browser`);
    await context.close();
}

// CodeEditorDemo: Tab and Ctrl+Z are the editor's, not the browser's. A
// keydown listener on the window records whether each key's default was
// prevented by the time it bubbled there (emscripten-glfw's handlers run
// first), so the browser neither moved its focus nor ran its own undo.
async function checkCodeEditor(s)
{
    const opened = await s.open('codeeditor', 'ControlTest.html?control=CodeEditorDemo', { width: 640, height: 480 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const listed = parseListing(await listingOf(page));
    const editor = listed.find(c => c.type === 'CodeEditor' && c.visible);
    if(!editor)
        return fail('codeeditor', 'CodeEditorDemo lists no visible CodeEditor');
    // the rows on screen, top down: the fourth is the fourth line's
    const rows = listed.filter(c => c.type === 'CodeLine' && c.visible && c.y >= editor.y).sort((a, b) => a.y - b.y);
    if(rows.length < 4)
        return fail('codeeditor', `CodeEditorDemo lists ${rows.length} visible CodeLine rows, not 4 or more`);
    await page.evaluate(() =>
    {
        window.gweniKeys = [];
        window.addEventListener('keydown', e => window.gweniKeys.push({ key: e.key, ctrl: e.ctrlKey, prevented: e.defaultPrevented }));
    });
    const activeElement = () => page.evaluate(() => document.activeElement ? `${document.activeElement.tagName}#${document.activeElement.id}` : '(none)');
    // a press on the fourth line, right of its end: the caret at that end
    const rect = cssRect(editor);
    await page.mouse.click(rect.x + rect.width*0.8, centre(cssRect(rows[3])).y);
    await s.frames(page);
    const before = await focusedText(page);
    const focusBefore = await activeElement();

    await page.keyboard.press('Tab');
    await s.frames(page);
    const tabbed = await focusedText(page);
    const focusTabbed = await activeElement();

    await page.keyboard.type('q');
    await s.frames(page);
    const typed = await focusedText(page);
    await page.keyboard.press('Control+z');
    await s.frames(page);
    const undone = await focusedText(page);
    const focusUndone = await activeElement();
    const keys = await page.evaluate(() => window.gweniKeys);
    const tabKey = keys.find(k => k.key === 'Tab');
    const undoKey = keys.find(k => k.ctrl && k.key.toLowerCase() === 'z');

    if(!before)
        fail('codeeditor', 'the press did not give the CodeEditor the focus (no caret line)');
    else if(!(tabbed.startsWith(before) && tabbed.length > before.length && /^ +$/.test(tabbed.slice(before.length))))
        fail('codeeditor', `Tab left the caret line ${JSON.stringify(tabbed)}, not ${JSON.stringify(before)} and spaces`);
    else if(focusTabbed !== focusBefore || focusUndone !== focusBefore)
        fail('codeeditor', `the browser's focus moved from ${focusBefore} to ${focusTabbed}, then ${focusUndone}`);
    else if(!tabKey || !tabKey.prevented)
        fail('codeeditor', `Tab's keydown ${tabKey ? 'was not prevented' : 'never reached the window'}: the browser would move its focus`);
    else if(typed !== tabbed + 'q')
        fail('codeeditor', `typing "q" left ${JSON.stringify(typed)}`);
    else if(undone !== tabbed && undone !== before)
        fail('codeeditor', `Ctrl+Z left ${JSON.stringify(undone)}, neither ${JSON.stringify(tabbed)} nor ${JSON.stringify(before)}`);
    else if(!undoKey || !undoKey.prevented)
        fail('codeeditor', `Ctrl+Z's keydown ${undoKey ? 'was not prevented' : 'never reached the window'}: the page's undo would run`);
    else
        pass('codeeditor', `${JSON.stringify(before)} -> Tab ${JSON.stringify(tabbed)} -> Ctrl+Z ${JSON.stringify(undone)}, the focus on ${focusBefore}`);
    await context.close();
}


// The browser's own key event for "é", on no key of Playwright's US layout
// (as checkTyping sends it).
async function typeEAcute(context, page)
{
    const cdp = await context.newCDPSession(page);
    for(const type of ['keyDown', 'keyUp'])
        await cdp.send('Input.dispatchKeyEvent', { type, key: 'é', code: 'Digit2', windowsVirtualKeyCode: 50,
            ...(type === 'keyDown' ? { text: 'é', unmodifiedText: 'é' } : {}) });
}

async function checkClipboard(s)
{
    const opened = await s.open('clipboard', 'ControlTest.html?control=TextBoxDemo', { width: 640, height: 480 + outputPanel },
        1, false, ['clipboard-read', 'clipboard-write']);
    if(!opened)
        return;
    const { page, context } = opened;
    const readClipboard = () => page.evaluate(() => navigator.clipboard.readText());
    const writeClipboard = text => page.evaluate(t => navigator.clipboard.writeText(t), text);
    const answers = () => page.evaluate(() => (Module.gweniClipboard ? Module.gweniClipboard.answers.slice() : null));
    const writes = () => page.evaluate(() => (Module.gweniClipboard ? Module.gweniClipboard.writes.slice() : null));

    const controls = parseListing(await listingOf(page));
    const box = controls.find(c => c.type === 'TextBox' && c.visible);
    const button = controls.find(c => c.type === 'Button' && c.visible);
    if(!box || !button)
        return fail('clipboard', `TextBoxDemo lists ${box ? 'no visible Button' : 'no visible TextBox'}`);
    const at = centre(cssRect(box));
    await page.mouse.click(at.x, at.y);
    await s.frames(page);

    // copy
    await page.keyboard.press('Control+A');
    await page.keyboard.type('copy me');
    await typeEAcute(context, page);
    await page.keyboard.press('Control+A');
    await page.keyboard.press('Control+C');
    await s.frames(page);
    const copied = await readClipboard();
    if(copied !== 'copy meé')
        return fail('clipboard', `Ctrl+C over "copy meé" left ${JSON.stringify(copied)} on the clipboard`);
    if(JSON.stringify(await writes()) !== '["copy"]')
        return fail('clipboard', `Ctrl+C was written in the events ${JSON.stringify(await writes())}, not one copy event`);

    // paste: the clipboard's text at the keystroke, not the one copied before
    const pasted = 'pasted ü ✓ 日';
    await writeClipboard(pasted);
    const before = (await answers()).length;
    await page.keyboard.press('Control+A');
    await page.keyboard.press('Control+V');
    await s.frames(page);
    const after = await focusedText(page);
    const how = (await answers()).slice(before);
    if(how.length !== 1 || how[0] !== 'paste')
        return fail('clipboard', `the paste was answered by ${JSON.stringify(how)}, not the page's paste event`
            + ' (none reached gweni\'s listener: the headless shell fired no native paste event for Ctrl+V,'
            + ' or the listener did not take it)');
    if(after !== pasted)
        return fail('clipboard', `Ctrl+V of ${JSON.stringify(pasted)} left ${JSON.stringify(after)} in the box`);

    // a picture pasted: no text, its File given to the page's Module.gweniPasteFiles
    await page.evaluate(async () => {
        window.gweniPastedFiles = [];
        Module.gweniPasteFiles = files => window.gweniPastedFiles.push(files.map(f => f.type));
        const canvas = document.createElement('canvas');
        canvas.width = 3;
        canvas.height = 2;
        const png = await new Promise(done => canvas.toBlob(done, 'image/png'));
        await navigator.clipboard.write([new ClipboardItem({ 'image/png': png })]);
    });
    const beforeFiles = (await answers()).length;
    await page.keyboard.press('Control+V');
    await s.frames(page);
    const filesHow = (await answers()).slice(beforeFiles);
    const given = await page.evaluate(() => window.gweniPastedFiles);
    const afterFiles = await focusedText(page);
    await page.evaluate(() => { delete Module.gweniPasteFiles; });
    if(JSON.stringify(filesHow) !== '["files"]' || JSON.stringify(given) !== '[["image/png"]]')
        return fail('clipboard', `a PNG pasted was answered by ${JSON.stringify(filesHow)} and gave `
            + `Module.gweniPasteFiles ${JSON.stringify(given)}, not one image/png File`);
    if(afterFiles !== pasted)
        return fail('clipboard', `pasting a PNG changed the box from ${JSON.stringify(pasted)} to ${JSON.stringify(afterFiles)}`);

    // cut
    await writeClipboard('not cut');
    await page.keyboard.press('Control+A');
    await page.keyboard.press('Control+X');
    await s.frames(page);
    const cutBox = await focusedText(page);
    const cut = await readClipboard();
    if(cutBox !== '' || cut !== pasted)
        return fail('clipboard', `Ctrl+X left ${JSON.stringify(cutBox)} in the box and ${JSON.stringify(cut)} on the clipboard`);
    if(JSON.stringify(await writes()) !== '["copy","cut"]')
        return fail('clipboard', `Ctrl+X was written in the events ${JSON.stringify(await writes())}, not one cut event after the copy`);

    // a Copy button: setClipboardText from its press
    await page.keyboard.type('from the button');
    await writeClipboard('not the button');
    const press = centre(cssRect(button));
    await page.mouse.click(press.x, press.y);
    await s.frames(page);
    const fromButton = await readClipboard();
    if(fromButton !== 'from the button')
        return fail('clipboard', `a click on Copy left ${JSON.stringify(fromButton)} on the clipboard`);

    const output = await page.evaluate(() => window.gweniRun.output.filter(line => line.stream !== 'stdout').map(line => line.text));
    if(output.length)
        return fail('clipboard', `the page wrote to stderr: ${JSON.stringify(output)}`);
    pass('clipboard', `copied ${JSON.stringify(copied)}, pasted ${JSON.stringify(after)} from the paste event, a PNG given to Module.gweniPasteFiles, cut, and the Copy button copied`);
    await context.close();
}

async function checkCodeViewCopy(s)
{
    const opened = await s.open('codeview', 'ControlTest.html?control=CodeViewDemo', { width: 640, height: 480 + outputPanel },
        1, false, ['clipboard-read', 'clipboard-write']);
    if(!opened)
        return;
    const { page, context } = opened;
    const expected = './run.sh -b controltest';

    // the install command's view is the last CodeView
    const views = parseListing(await listingOf(page)).filter(c => c.type === 'CodeView' && c.visible);
    if(views.length !== 3)
        return fail('codeview', `CodeViewDemo lists ${views.length} visible CodeViews, not 3`);
    const install = views[views.length - 1];
    await page.mouse.move(install.x + 6, install.y + install.h/2);
    await s.frames(page);

    const inside = c => c.x >= install.x && c.y >= install.y && c.x + c.w <= install.x + install.w
        && c.y + c.h <= install.y + install.h;
    const button = parseListing(await listingOf(page)).find(c => c.type === 'CodeViewCopyButton' && c.visible && inside(c));
    if(!button)
        return fail('codeview', 'the mouse over the install command showed no copy button inside it');

    // off the view, then one move straight onto where the button shows and a
    // press with no move between: the browser sends no move for a mouse at
    // rest, so the hover must be the button's once it has shown under it
    await page.mouse.move(2, 2);
    await s.frames(page);
    await page.evaluate(() => navigator.clipboard.writeText('not the command'));
    const press = centre(cssRect(button));
    await page.mouse.move(press.x, press.y, { steps: 1 });
    await s.frames(page);
    await page.mouse.down();
    await s.frames(page);
    await page.mouse.up();
    await s.frames(page);
    const copied = await page.evaluate(() => navigator.clipboard.readText());
    if(copied !== expected)
        return fail('codeview', `a click on the copy button left ${JSON.stringify(copied)} on the clipboard, not ${JSON.stringify(expected)}`);

    const output = await page.evaluate(() => window.gweniRun.output.filter(line => line.stream !== 'stdout').map(line => line.text));
    if(output.length)
        return fail('codeview', `the page wrote to stderr: ${JSON.stringify(output)}`);
    pass('codeview', `the copy button shown on hover copied ${JSON.stringify(copied)}`);
    await context.close();
}

// The PNG the image check serves beside the pages: 64x48, its left half
// orange and its right half teal.
const fetchedImageName = 'gweni-web-image.png';
const fetchedLeft = [255, 128, 0];
const fetchedRight = [0, 160, 160];
function fetchedImage()
{
    const width = 64, height = 48;
    const rgba = Buffer.alloc(width*height*4);
    for(let y = 0; y < height; ++y)
        for(let x = 0; x < width; ++x)
        {
            const c = x < width/2 ? fetchedLeft : fetchedRight;
            rgba.set([...c, 255], (y*width + x)*4);
        }
    return encodePng(width, height, rgba);
}

// A pixel of a screenshot (decodePng's), as [r, g, b]
function pixelAt(image, x, y)
{
    const at = (y*image.width + x)*image.channels;
    return [image.pixels[at], image.pixels[at + 1], image.pixels[at + 2]];
}
const near = (a, b, tolerance = 6) => a.every((v, i) => Math.abs(v - b[i]) <= tolerance);

async function checkImage(s)
{
    // tall enough that every cell of the grid, the empty one too, is in view
    const opened = await s.open('image', 'ControlTest.html?control=ImageGridDemo', { width: 640, height: 800 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const cell = 12;    // ImageGridDemo::EmptyCell
    // the page's own fetch of the PNG beside it, copied into the heap and handed
    // to the export, the buffer freed after the call (the bytes are not kept)
    const result = await page.evaluate(async ({ name, cell }) =>
    {
        const response = await fetch(name);
        if(!response.ok)
            return `fetch: HTTP ${response.status}`;
        const bytes = new Uint8Array(await response.arrayBuffer());
        const pointer = Module._malloc(bytes.length);
        Module.HEAPU8.set(bytes, pointer);
        const text = Module.ccall('gweni_web_set_image', 'string', ['number', 'number', 'number'], [cell, pointer, bytes.length]);
        Module._free(pointer);
        return text;
    }, { name: fetchedImageName, cell });
    await s.frames(page);

    const match = /^status=loaded size=(\d+)x(\d+) rect=(-?\d+),(-?\d+),(\d+),(\d+)$/.exec(result);
    if(!match)
    {
        fail('image', `gweni_web_set_image said "${result}"`);
        await context.close();
        return;
    }
    const [width, height, x, y, w, h] = match.slice(1).map(Number);
    const image = decodePng(await s.shot(page, { x: 0, y: 0, width: 640, height: 800 }, 'image'));
    // Fit: the 64x48 image at its aspect ratio, centred in the panel
    const fit = Math.min(w/width, h/height);
    const left = pixelAt(image, Math.round(x + w/2 - width*fit/4), Math.round(y + h/2));
    const right = pixelAt(image, Math.round(x + w/2 + width*fit/4), Math.round(y + h/2));

    if(width !== 64 || height !== 48)
        fail('image', `the image loaded at ${width}x${height}, not 64x48`);
    else if(!near(left, fetchedLeft) || !near(right, fetchedRight))
        fail('image', `the cell at ${x},${y} ${w}x${h} shows ${left} and ${right}, not the fetched image's ${fetchedLeft} and ${fetchedRight}`);
    else
        pass('image', `a fetched ${width}x${height} PNG shows in cell ${cell} (${left} | ${right})`);
    await context.close();
}

const glyphFallback = page => page.evaluate(() => Module.ccall('gweni_web_glyph_fallback', 'string', [], []));
const fallbackField = (state, key) => Number((new RegExp(`${key}=(\\d+)`).exec(state) || [])[1]);

// A control's rect (a parseListing entry) of a decoded PNG, its rows' RGB
// bytes, to compare two images by
function regionOf(image, control)
{
    const rect = cssRect(control);
    const rows = [];
    for(let y = rect.y; y < rect.y + rect.height; ++y)
        for(let x = rect.x; x < rect.x + rect.width; ++x)
            rows.push(...pixelAt(image, x, y));
    return Buffer.from(rows);
}

// UnicodeTextDemo's CJK line and its mono table (the 6th and 7th Labels)
function cjkLabels(listing)
{
    const labels = parseListing(listing).filter(c => c.type === 'Label' && c.depth === 2);
    return labels.length >= 7 ? [labels[5], labels[6]] : null;
}

async function checkCjk(s, controlPage)
{
    const check = 'cjk';
    const size = { width: 865, height: 545 };
    let requests = 0, release;
    const released = new Promise(resolvePromise => { release = resolvePromise; });
    const opened = await s.open(check, 'ControlTest.html?control=UnicodeTextDemo', { width: size.width, height: size.height + outputPanel },
        1, false, [], context => context.route('**/resources-lazy/**', async route =>
        {
            ++requests;
            await released;
            await route.continue();
        }));
    if(!opened)
        return;
    const { page, context } = opened;
    try
    {
        // the captures to hold the window to: with the face, and with it an empty
        // file, so every CJK glyph is missing (the capture is degraded: exit 2)
        const empty = mkdtempSync(join(tmpdir(), 'gweni-web-cjk-'));
        writeFileSync(join(empty, 'DroidSansFallbackFull.ttf'), '');
        const capture = async (mounts, expected) =>
        {
            const out = mkdtempSync(join(tmpdir(), 'gweni-web-cjk-'));
            const status = await runPage({ page: controlPage, args: ['--headless', '--control', 'UnicodeTextDemo',
                '--size', `${size.width}x${size.height}`, '--dump-bounds', '/out/bounds.txt', '--shot', '/out/shot.png'],
                out, mounts, timeout: 300, swiftShader: true, webgl2: true, quiet: true });
            if(status !== expected)
                return null;
            return { listing: readFileSync(join(out, 'bounds.txt'), 'utf8'), image: decodePng(readFileSync(join(out, 'shot.png'))) };
        };
        const missing = await capture([{ dir: empty, path: '/resources-lazy' }], 2);
        const full = await capture([], 0);
        if(!missing || !full)
            return fail(check, `a capture ${missing ? 'with' : 'without'} the face did not run as expected`);

        await page.waitForFunction(() => /fetches=1/.test(Module.ccall('gweni_web_glyph_fallback', 'string', [], [])),
            null, { timeout: 60000, polling: 16 }).catch(() => {});
        await framesOverTicks(page, 10);
        const pendingState = await glyphFallback(page);
        const pendingListing = await listingOf(page);
        const pendingImage = decodePng(await s.shot(page, { x: 0, y: 0, ...size }, 'cjk-pending'));
        const pendingRequests = requests;

        release();
        await page.waitForFunction(() => /arrived=1/.test(Module.ccall('gweni_web_glyph_fallback', 'string', [], [])),
            null, { timeout: 120000, polling: 16 }).catch(() => {});
        await s.frames(page);
        await framesOverTicks(page, 10);
        const arrivedState = await glyphFallback(page);
        const arrivedListing = await listingOf(page);
        const arrivedImage = decodePng(await s.shot(page, { x: 0, y: 0, ...size }, 'cjk-arrived'));

        const pendingLabels = cjkLabels(pendingListing), arrivedLabels = cjkLabels(arrivedListing);
        if(pendingRequests !== 1 || fallbackField(pendingState, 'fetches') !== 1 || fallbackField(pendingState, 'arrived') !== 0)
            return fail(check, `held: ${pendingRequests} request(s), ${pendingState}; expected one fetch, none arrived`);
        if(firstDifference(pendingListing, missing.listing))
            return fail(check, `held, the listing is not the missing-face capture's: ${firstDifference(pendingListing, missing.listing)}`);
        if(!pendingLabels || !pendingLabels.every(label => regionOf(pendingImage, label).equals(regionOf(missing.image, label))))
            return fail(check, 'held, the CJK labels do not draw as the missing-face capture draws them');
        if(requests !== 1 || fallbackField(arrivedState, 'fetches') !== 1 || fallbackField(arrivedState, 'arrived') !== 1
            || fallbackField(arrivedState, 'failed') !== 0)
            return fail(check, `arrived: ${requests} request(s), ${arrivedState}; expected one fetch, arrived once`);
        if(fallbackField(arrivedState, 'serial') !== fallbackField(pendingState, 'serial') + 1)
            return fail(check, `the text layout serial went from ${fallbackField(pendingState, 'serial')} to ${fallbackField(arrivedState, 'serial')}, not up by one`);
        if(firstDifference(arrivedListing, full.listing))
            return fail(check, `arrived, the listing is not the capture's with the face: ${firstDifference(arrivedListing, full.listing)}`);
        if(!arrivedLabels || !arrivedLabels.every(label => regionOf(arrivedImage, label).equals(regionOf(full.image, label))))
            return fail(check, 'arrived, the CJK labels do not draw as the capture with the face draws them');
        if(regionOf(pendingImage, pendingLabels[0]).equals(regionOf(arrivedImage, pendingLabels[0])))
            return fail(check, 'the CJK line drew the same before and after the face arrived');
        pass(check, `one request; missing glyphs while held (the missing-face capture's listing and pixels), then the face's after one relayout (${pendingState} -> ${arrivedState})`);
    }
    finally
    {
        release();
        await context.close();
    }
}

async function checkCjkFail(s, controlPage)
{
    const check = 'cjkfail';
    const size = { width: 865, height: 545 };
    const opened = await s.open(check, 'ControlTest.html?control=UnicodeTextDemo', { width: size.width, height: size.height + outputPanel },
        1, false, [], context => context.route('**/resources-lazy/**', route => route.abort('failed')));
    if(!opened)
        return;
    const { page, context } = opened;
    await page.waitForFunction(() => /failed=1/.test(Module.ccall('gweni_web_glyph_fallback', 'string', [], [])),
        null, { timeout: 60000, polling: 16 }).catch(() => {});
    await s.frames(page);
    const listing = await listingOf(page);
    // CJK typed into the demo's TextBox: a new run that misses the face again
    // asks for nothing (the key events as typing's "é" is sent)
    const box = parseListing(listing).find(c => c.type === 'TextBox' && c.visible);
    const cdp = await context.newCDPSession(page);
    if(box)
    {
        const at = centre(cssRect(box));
        await page.mouse.click(at.x, at.y);
        await s.frames(page);
        await page.keyboard.press('End');
        for(const key of ['\u65E5', '\u672C'])
            for(const type of ['keyDown', 'keyUp'])
                await cdp.send('Input.dispatchKeyEvent', { type, key, ...(type === 'keyDown' ? { text: key, unmodifiedText: key } : {}) });
        await s.frames(page);
        await framesOverTicks(page, 10);
    }
    const typed = box ? await focusedText(page) : '';
    const state = await glyphFallback(page);
    const lines = (await page.evaluate(() => gweniRun.output))
        .filter(line => line.stream === 'stderr' && line.text.includes('could not be fetched'));
    // the browser reports the aborted request as a console error: that one is this check's
    s.errors = s.errors.filter(error => !(error.startsWith(`${check}: console error:`) && error.includes('Failed to load resource')));
    const empty = mkdtempSync(join(tmpdir(), 'gweni-web-cjk-'));
    writeFileSync(join(empty, 'DroidSansFallbackFull.ttf'), '');
    const out = mkdtempSync(join(tmpdir(), 'gweni-web-cjk-'));
    const status = await runPage({ page: controlPage, args: ['--headless', '--control', 'UnicodeTextDemo',
        '--size', `${size.width}x${size.height}`, '--dump-bounds', '/out/bounds.txt'],
        out, mounts: [{ dir: empty, path: '/resources-lazy' }], timeout: 300, swiftShader: true, webgl2: true, quiet: true });
    const missing = status === 2 ? readFileSync(join(out, 'bounds.txt'), 'utf8') : null;
    if(s.lazyRequests[check] !== 1 || fallbackField(state, 'fetches') !== 1 || fallbackField(state, 'failed') !== 1)
        fail(check, `${s.lazyRequests[check]} request(s), ${state}; expected one fetch, failed once`);
    else if(!typed.endsWith('\u65E5\u672C'))
        fail(check, `the TextBox holds ${JSON.stringify(typed)}, not the typed CJK at its end`);
    else if(lines.length !== 1)
        fail(check, `${lines.length} stderr line(s) said the face could not be fetched, not 1`);
    else if(!missing || firstDifference(listing, missing))
        fail(check, `the listing is not the missing-face capture's: ${missing ? firstDifference(listing, missing) : 'the capture failed'}`);
    else
        pass(check, `one request, one line ("${lines[0].text}"), missing glyphs, nothing asked for again`);
    await context.close();
}

async function checkCjkShell(s)
{
    const check = 'cjkshell';
    const opened = await s.open(check, 'OpenGLCore.html?eager-pages', { width: 1024, height: 768 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    await framesOverTicks(page, 10);
    const before = s.lazyRequests[check];
    // the page built hidden at start-up shown as back and forward show one
    // (the shell's URL-changed handler; its list entry is scrolled out of view)
    const shown = await page.evaluate(() =>
    {
        history.pushState(null, '', '?demo=UnicodeTextDemo');
        window.dispatchEvent(new PopStateEvent('popstate'));
        return Module.ccall('gweni_web_navigation', 'string', [], []);
    });
    await s.frames(page);
    const navigation = await page.evaluate(() => Module.ccall('gweni_web_navigation', 'string', [], []));
    if(!navigation.startsWith('demo=UnicodeTextDemo '))
    {
        await context.close();
        return fail(check, `the shell did not show UnicodeTextDemo: "${navigation}" (right after: "${shown}")`);
    }
    const arrived = await page.waitForFunction(() =>
        performance.getEntriesByType('resource').some(e => e.name.includes('/resources-lazy/') && e.responseEnd > 0),
        null, { timeout: 120000, polling: 50 }).then(() => true, () => false);
    await s.frames(page);
    await framesOverTicks(page, 10);
    const requests = s.lazyRequests[check];
    if(before !== 0)
        fail(check, `the shell asked for resources-lazy/ ${before} time(s) before the Unicode page was shown`);
    else if(!arrived || requests !== 1)
        fail(check, `the shown Unicode page made ${requests} request(s) under resources-lazy/${arrived ? '' : ', none answered'}`);
    else
        pass(check, 'nothing asked for until the Unicode page, built hidden, was shown; then the face, once');
    await context.close();
}

// The window's TerminalDemo (gweni_web_terminal): its script stopped, what
// its terminal sends recorded
const terminalQuery = (page, query) => page.evaluate(q => Module.ccall('gweni_web_terminal', 'string', ['string'], [q]), query);
const terminalInput = async page => Buffer.from(await terminalQuery(page, 'input'), 'hex').toString('latin1');
// a byte string shown with its control bytes escaped, for a failure
const shownBytes = bytes => JSON.stringify(bytes).replace(/\\u00([0-9a-f]{2})/g, '\\x$1');
const utf8Bytes = text => Buffer.from(text, 'utf8').toString('latin1');
// The CSS point at the middle of a cell of the terminal's screen
async function terminalCell(page, row, column)
{
    const at = await terminalQuery(page, `cell ${row} ${column}`);
    const match = /^(-?\d+),(-?\d+)$/.exec(at);
    return match ? { x: Number(match[1]), y: Number(match[2]) } : null;
}
// the link the terminal check feeds, answered by the context's route when
// the demo opens it (platform::openUrl, window.open)
const terminalLink = 'https://gweni.test/terminal-doc';

// A key pressed with the terminal focused: the bytes it sent, and whether its
// keydown's default was prevented by the time it bubbled to the window.
async function terminalKey(page, s, press)
{
    await terminalQuery(page, 'clear');
    await page.evaluate(() => { window.gweniKeys = []; });
    await page.keyboard.press(press);
    await s.frames(page);
    const keys = await page.evaluate(() => window.gweniKeys);
    return { bytes: await terminalInput(page), prevented: keys.length > 0 && keys[0].prevented, seen: keys.length > 0 };
}

async function checkTerminal(s)
{
    const opened = await s.open('terminal', 'ControlTest.html?control=TerminalDemo', { width: 800, height: 600 + outputPanel },
        1, false, ['clipboard-read', 'clipboard-write'],
        context => context.route(`${terminalLink}**`, route => route.fulfill({ status: 200, contentType: 'text/html', body: '<title>doc</title>' })));
    if(!opened)
        return;
    const { page, context } = opened;
    const problems = [];
    const grid = await terminalQuery(page, 'watch');
    if(!/^grid=\d+x\d+$/.test(grid))
    {
        fail('terminal', `gweni_web_terminal("watch") said "${grid}"`);
        await context.close();
        return;
    }
    // a line to select and a link, as a program writes them
    await terminalQuery(page, `feed hello world\r\nsee \x1b]8;;${terminalLink}\x1b\\the docs\x1b]8;;\x1b\\ here\r\n`);
    await s.frames(page);
    await page.evaluate(() =>
    {
        window.gweniKeys = [];
        window.addEventListener('keydown', e => window.gweniKeys.push({ key: e.key, prevented: e.defaultPrevented }));
    });

    // focused by a click on an empty row
    const empty = await terminalCell(page, 8, 10);
    await page.mouse.click(empty.x, empty.y);
    await s.frames(page);
    const state = await terminalQuery(page, 'state');
    const field = await page.evaluate(() => !!Module.gweniInput && document.activeElement === Module.gweniInput.field);
    if(!state.includes('focus=1'))
        problems.push(`a click on the terminal left it unfocused (${state})`);
    if(!field)
        problems.push('the focused terminal did not focus the page\'s text field (platform::setTextInputRect), where an input method types');

    // typed text, "é" from a key of no US layout, and Return
    await terminalQuery(page, 'clear');
    await page.keyboard.type('ls -la');
    await typeEAcute(context, page);
    await page.keyboard.press('Enter');
    await s.frames(page);
    const typed = await terminalInput(page);
    if(typed !== utf8Bytes('ls -laé') + '\r')
        problems.push(`typing "ls -laé" and Return sent ${shownBytes(typed)}`);

    // F1..F8 and Ctrl+R, L, F, S, P: their bytes, each default prevented
    const keyBytes = { F1: '\x1bOP', F2: '\x1bOQ', F3: '\x1bOR', F4: '\x1bOS', F5: '\x1b[15~', F6: '\x1b[17~', F7: '\x1b[18~', F8: '\x1b[19~',
        'Control+r': '\x12', 'Control+l': '\x0c', 'Control+f': '\x06', 'Control+s': '\x13', 'Control+p': '\x10' };
    for(const [press, bytes] of Object.entries(keyBytes))
    {
        const got = await terminalKey(page, s, press);
        if(got.bytes !== bytes)
            problems.push(`${press} sent ${shownBytes(got.bytes)}, not ${shownBytes(bytes)}`);
        if(!got.prevented)
            problems.push(`${press}'s keydown ${got.seen ? 'was not prevented' : 'never reached the window'}`);
    }
    // F9..F12, ControlTest's tool keys, pressed twice each (a tool opened and
    // closed): prevented, and nothing sent
    for(const press of toolKeys)
    {
        for(let i = 0; i < 2; ++i)
        {
            const got = await terminalKey(page, s, press);
            if(got.bytes !== '' || !got.prevented)
                problems.push(`${press} (a tool key) sent ${shownBytes(got.bytes)}${got.prevented ? '' : ', its keydown not prevented'}`);
        }
    }
    const refocus = await terminalQuery(page, 'state');
    if(!refocus.includes('focus=1'))
    {
        await page.mouse.click(empty.x, empty.y);
        await s.frames(page);
    }

    // a double-click on "hello" selects it (the primary); Ctrl+C sends ^C and
    // copies nothing, Ctrl+Shift+C copies it
    await page.waitForTimeout(600);
    const hello = await terminalCell(page, 0, 2);
    await page.mouse.dblclick(hello.x, hello.y);
    await s.frames(page);
    const selected = await terminalQuery(page, 'state');
    if(!selected.includes('selection=1') || !selected.includes(`primary=${Buffer.from('hello').toString('hex')}`))
        problems.push(`a double-click on "hello" left ${selected}`);
    await page.evaluate(() => navigator.clipboard.writeText('before the copy'));
    const ctrlC = await terminalKey(page, s, 'Control+c');
    const afterCtrlC = await page.evaluate(() => navigator.clipboard.readText());
    if(ctrlC.bytes !== '\x03')
        problems.push(`Ctrl+C with a selection sent ${shownBytes(ctrlC.bytes)}, not ^C`);
    if(afterCtrlC !== 'before the copy')
        problems.push(`Ctrl+C put ${JSON.stringify(afterCtrlC)} on the clipboard`);
    const copy = await terminalKey(page, s, 'Control+Shift+C');
    const copied = await page.evaluate(() => navigator.clipboard.readText());
    if(copy.bytes !== '' || copied !== 'hello')
        problems.push(`Ctrl+Shift+C sent ${shownBytes(copy.bytes)} and left ${JSON.stringify(copied)} on the clipboard, not "hello"`);

    // Ctrl+Shift+V pastes the clipboard, bracketed once the program asks (2004)
    const clip = 'pasted ü ✓';
    await page.evaluate(t => navigator.clipboard.writeText(t), clip);
    const paste = await terminalKey(page, s, 'Control+Shift+V');
    if(paste.bytes !== utf8Bytes(clip))
        problems.push(`Ctrl+Shift+V sent ${shownBytes(paste.bytes)}, not ${shownBytes(utf8Bytes(clip))}`);
    await terminalQuery(page, 'feed \x1b[?2004h');
    await s.frames(page);
    const bracketed = await terminalKey(page, s, 'Control+Shift+V');
    if(bracketed.bytes !== '\x1b[200~' + utf8Bytes(clip) + '\x1b[201~')
        problems.push(`Ctrl+Shift+V under mode 2004 sent ${shownBytes(bracketed.bytes)}`);
    // a middle click pastes the selection (bracketed still)
    await terminalQuery(page, 'clear');
    await page.mouse.click(empty.x, empty.y, { button: 'middle' });
    await s.frames(page);
    const middle = await terminalInput(page);
    if(middle !== '\x1b[200~hello\x1b[201~')
        problems.push(`a middle click sent ${shownBytes(middle)}, not the selection "hello" bracketed`);
    await terminalQuery(page, 'feed \x1b[?2004l');

    // an input method: nothing sent while it composes, its commit as UTF-8
    const cdp = await context.newCDPSession(page);
    await terminalQuery(page, 'clear');
    const shotRect = { x: 0, y: 0, width: 800, height: 600 };
    const beforeIme = await page.screenshot({ clip: shotRect });
    await cdp.send('Input.imeSetComposition', { text: 'にほ', selectionStart: 2, selectionEnd: 2 });
    await s.frames(page);
    const composing = await terminalQuery(page, 'state');
    const composingShot = await s.shot(page, shotRect, 'terminal_composing');
    const composingSent = await terminalInput(page);
    if(!composing.includes('composing=1') || composingSent !== '' || composingShot.equals(beforeIme))
        problems.push(`composing "にほ" left ${composing}, sent ${shownBytes(composingSent)}, pixels ${composingShot.equals(beforeIme) ? 'unchanged' : 'changed'}`);
    await cdp.send('Input.insertText', { text: 'にほん' });
    await s.frames(page);
    const committed = await terminalInput(page);
    const afterCommit = await terminalQuery(page, 'state');
    if(committed !== utf8Bytes('にほん') || !afterCommit.includes('composing=0'))
        problems.push(`the commit of "にほん" sent ${shownBytes(committed)} and left ${afterCommit}`);

    // a click on the OSC 8 link
    await page.waitForTimeout(600);
    const link = await terminalCell(page, 1, 6);
    await page.mouse.move(link.x, link.y);
    await s.frames(page);
    const linkShot = await s.shot(page, shotRect, 'terminal_link_hover');
    const cursor = await page.evaluate(() => Module.canvas.style.cursor);
    await page.mouse.down();
    await page.mouse.up();
    await s.frames(page);
    const links = await terminalQuery(page, 'links');
    if(links !== `${terminalLink}\n`)
        problems.push(`a click on the link told ${JSON.stringify(links)}, not ${terminalLink} once`);
    if(cursor !== 'pointer')
        problems.push(`the canvas's cursor over the link was "${cursor}", not "pointer"`);

    const stderr = await page.evaluate(() => window.gweniRun.output.filter(line => line.stream !== 'stdout').map(line => line.text));
    if(stderr.length)
        problems.push(`the page wrote to stderr: ${JSON.stringify(stderr)}`);
    if(problems.length)
        fail('terminal', problems.join('; '));
    else
        pass('terminal', `typed text and Return, F1..F8 and Ctrl+R, L, F, S, P sent and prevented, F9..F12 left to the tools, `
            + `Ctrl+C ^C, Ctrl+Shift+C copied ${JSON.stringify(copied)}, Ctrl+Shift+V and a middle click pasted (bracketed under 2004), `
            + `"にほ" composed inline and "にほん" committed, the link clicked`);
    void linkShot;
    await context.close();
}

// The keys the xterm check presses into both terminals: printable keys,
// the editing and cursor keys with their modifiers, F1..F8 (F9..F12 are
// ControlTest's tools) and control and Alt chords; not Ctrl+W, T and N, which
// the browser keeps, nor Shift with PageUp, PageDown, Home and End or Insert,
// which both terminals keep for their scrollback and paste.
const xtermKeys = [
    'a', 'Z', '7', 'Space', 'Shift+Digit1', 'Slash', 'Enter', 'Shift+Enter', 'Backspace', 'Tab', 'Shift+Tab', 'Escape',
    'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Home', 'End', 'PageUp', 'PageDown', 'Insert', 'Delete',
    'Shift+ArrowUp', 'Control+ArrowLeft', 'Alt+ArrowRight', 'Control+Shift+ArrowDown', 'Control+Home', 'Alt+End',
    'Control+Delete', 'Shift+Delete', 'Control+PageUp',
    'F1', 'F2', 'F3', 'F4', 'F5', 'F6', 'F7', 'F8', 'Shift+F1', 'Control+F5', 'Alt+F8', 'Control+Shift+F3',
    'Control+a', 'Control+c', 'Control+d', 'Control+e', 'Control+k', 'Control+l', 'Control+r', 'Control+u', 'Control+z',
    'Control+Space', 'Control+BracketLeft', 'Control+Backslash', 'Control+BracketRight',
    'Alt+a', 'Alt+b', 'Alt+Shift+F', 'Alt+Period', 'Alt+Backspace', 'Alt+Enter', 'Control+Backspace',
];

// ... and again in the application cursor and keypad modes (DECCKM, DECKPAM)
// The keypad's digits and point are not pressed: Playwright's layout has
// NumLock off, where the browser names Numpad0 "Insert" and xterm.js sends
// Insert's bytes, while the raw key path carries no NumLock state, so the
// Terminal sees kp-0 and no character (a NumLock-on keypad types its digits
// in both).
const xtermApplicationKeys = ['ArrowUp', 'ArrowLeft', 'Home', 'End', 'Shift+ArrowDown', 'Control+ArrowRight', 'Enter', 'F1',
    'NumpadAdd', 'NumpadSubtract', 'NumpadMultiply', 'NumpadDivide', 'NumpadEnter'];

// The same keys pressed in the same page into @xterm/xterm (the image's pinned
// XTERM_VERSION, beside Playwright on NODE_PATH) and into the window's
// Terminal: every key's bytes the same, xterm.js's onData against the
// Terminal's onInput (gweni_web_terminal): in the normal modes, then with
// the application cursor and keypad modes written to both, as a program sets
// them.
async function checkTerminalXterm(s)
{
    const opened = await s.open('xterm', 'ControlTest.html?control=TerminalDemo', { width: 800, height: 600 + outputPanel });
    if(!opened)
        return;
    const { page, context } = opened;
    const grid = await terminalQuery(page, 'watch');
    let xtermSource;
    try
    {
        xtermSource = readFileSync(createRequire(import.meta.url).resolve('@xterm/xterm'), 'utf8');
    }
    catch(e)
    {
        fail('xterm', `no @xterm/xterm beside Playwright (${e.message}): the image's XTERM_VERSION`);
        await context.close();
        return;
    }
    await page.addScriptTag({ content: xtermSource });
    const made = await page.evaluate(() =>
    {
        if(typeof Terminal !== 'function')
            return false;
        const host = document.createElement('div');
        host.style.cssText = 'position: fixed; left: 0; top: 600px; width: 400px; height: 90px; overflow: hidden';
        document.body.appendChild(host);
        window.gweniXterm = { term: new Terminal({ cols: 40, rows: 4 }), data: '' };
        window.gweniXterm.term.open(host);
        window.gweniXterm.term.onData(d => { window.gweniXterm.data += d; });
        return true;
    });
    if(!made)
    {
        fail('xterm', 'xterm.js loaded into the page defines no Terminal');
        await context.close();
        return;
    }

    // each round's mode written to both, then its keys pressed into xterm.js
    // (its own textarea focused) and into the Terminal (focused by a click)
    const rounds = [{ mode: '', keys: xtermKeys }, { mode: '\x1b[?1h\x1b=', keys: xtermApplicationKeys }];
    const xterm = {};
    const differ = [];
    let same = 0;
    for(const [index, round] of rounds.entries())
    {
        await page.evaluate(mode => new Promise(done => window.gweniXterm.term.write(mode, done)), round.mode);
        await terminalQuery(page, `feed ${round.mode}`);
        await page.evaluate(() => window.gweniXterm.term.focus());
        for(const press of round.keys)
        {
            await page.evaluate(() => { window.gweniXterm.data = ''; });
            await page.keyboard.press(press);
            await page.waitForTimeout(20);
            xterm[`${index} ${press}`] = await page.evaluate(() => window.gweniXterm.data);
        }
        const cell = await terminalCell(page, 4, 4);
        await page.mouse.click(cell.x, cell.y);
        await s.frames(page);
        for(const press of round.keys)
        {
            const got = await terminalKey(page, s, press);
            const want = xterm[`${index} ${press}`];
            if(got.bytes === want)
                ++same;
            else
                differ.push(`${press}${round.mode ? ' (DECCKM, DECKPAM)' : ''}: xterm.js ${shownBytes(want)}, the Terminal ${shownBytes(got.bytes)}`);
        }
        // the click's time passed, so the next round's is no double-click
        await page.waitForTimeout(600);
    }
    const unsent = Object.keys(xterm).filter(key => xterm[key] === '').map(key => key.slice(key.indexOf(' ') + 1));
    if(unsent.length)
        differ.push(`xterm.js sent nothing for ${unsent.join(', ')} (the page did not reach it)`);
    if(differ.length)
        fail('xterm', `${grid}: ${differ.join('; ')}`);
    else
        pass('xterm', `${same} keys and chords, the same bytes from xterm.js and the Terminal, in the normal and the application cursor and keypad modes`);
    await context.close();
}

async function main()
{
    const argv = process.argv.slice(2);
    let out = null, dir = null, only = null;
    for(let i = 0; i < argv.length; ++i)
    {
        if(argv[i] === '--out' && i + 1 < argv.length)
            out = argv[++i];
        else if(argv[i] === '--only' && i + 1 < argv.length)
            only = argv[++i].split(',');
        else if(!argv[i].startsWith('--') && dir === null)
            dir = argv[i];
        else
        {
            console.error(usage);
            return 1;
        }
    }
    if(dir === null)
    {
        console.error(usage);
        return 1;
    }
    dir = resolve(dir);
    if(out)
        mkdirSync(out, { recursive: true });

    const { chromium } = loadPlaywright();
    const server = await serve(dir, { [fetchedImageName]: fetchedImage() });
    const browser = await chromium.launch(launchOptions(true));
    const s = new Session(browser, `http://127.0.0.1:${server.address().port}`, out);
    const controlPage = join(dir, 'ControlTest.html');
    // each check by the name it reports (hidpi runs resize too, opengl nocjk)
    const checks = [
        ['idle', () => checkIdle(s)],
        ['button', () => checkButton(s)],
        ['typing', () => checkTyping(s)],
        ['clipboard', () => checkClipboard(s)],
        ['codeview', () => checkCodeViewCopy(s)],
        ['codeeditor', () => checkCodeEditor(s)],
        ['rawinput', () => checkRawInput(s)],
        ['terminal', () => checkTerminal(s)],
        ['xterm', () => checkTerminalXterm(s)],
        ['wheel', () => checkWheel(s)],
        ['board', () => checkBoard(s)],
        ['cursor', () => checkCursor(s)],
        ['hidpi', () => checkHiDpi(s, controlPage)],
        ['scale', () => checkScale(s, controlPage)],
        ['usage', () => checkUsage(s)],
        ['opengl', () => checkOpenGLCore(s)],
        ['stats', () => checkStatsButton(s)],
        ['depth', () => checkDepthButton(s)],
        ['inspector', () => checkInspector(s)],
        ['image', () => checkImage(s)],
        ['cjk', () => checkCjk(s, controlPage)],
        ['cjkfail', () => checkCjkFail(s, controlPage)],
        ['cjkshell', () => checkCjkShell(s)],
    ];
    try
    {
        for(const [name, run] of checks)
        {
            if(!only || only.includes(name))
                await run();
        }
    }
    finally
    {
        await browser.close();
        server.close();
    }
    for(const error of s.errors)
        fail('page', error);
    if(failures)
        return 1;
    console.log('interactive.mjs: OK, every check passed');
    return 0;
}

process.exit(await main());
