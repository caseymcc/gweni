// Real mouse/key inspector workflow, shared by web_input and web_site_smoke.
// Exports only read state/geometry; every action goes through visible UI or
// browser keys. Includes full gestures, reveal, empty targets, Escape/close
// while held or awaiting activation, subsequent normal input and independent
// target-visit inactivity.
export const inspectorState = page => page.evaluate(() =>
    JSON.parse(Module.ccall('gweni_web_inspector', 'string', ['number'], [-1])));

export async function inspectorWorkflow(page, { openVisible, settle, shot, followsOpen })
{
    const check = (condition, message) => { if(!condition) throw new Error(message); };
    const point = r => ({ x: r.x + r.width/2, y: r.y + r.height/2 });
    const canvas = await page.locator('#canvas').boundingBox();
    // The probes report logical canvas units. Both callers use scale=1 and
    // DPR=1; a hosted page also has its header above the canvas.
    const click = async r => { const p = point(r); await page.mouse.click(canvas.x+p.x, canvas.y+p.y); };
    const move = async r => { const p = point(r); await page.mouse.move(canvas.x+p.x, canvas.y+p.y); };
    let state = await inspectorState(page);
    check(!state.open, 'inspector should start closed');
    await shot('before');
    await openVisible();
    await settle();
    state = await inspectorState(page);
    check(state.open && !state.capture, 'visible Inspector action did not open an idle inspector');
    check(await followsOpen(true), 'visible Inspector action did not follow open notification');
    // Move the window with its title bar, making the demo's centre visible.
    await page.mouse.move(canvas.x+state.window.x+70, canvas.y+state.window.y+10);
    await page.mouse.down();
    const destination = point(state.toggle).x < canvas.width/2 ? canvas.width-state.window.width-10 : 10;
    await page.mouse.move(canvas.x+destination+70, canvas.y+25, { steps: 5 });
    await page.mouse.up();
    await settle();
    state = await inspectorState(page);
    check(state.toggle && (point(state.toggle).x < state.window.x || point(state.toggle).x > state.window.x+state.window.width),
        `demo target is covered after title drag: ${JSON.stringify(state)}`);
    const pick = async () => {
        await click((await inspectorState(page)).pick);
        await settle();
        check((await inspectorState(page)).picking, 'Pick control did not arm after activation release');
    };
    const initialSelectionBeforePending = state.selected;
    // Hold a modifier across the visible action so no update can arm the
    // picker before Escape; all input is real browser mouse/key input.
    await page.keyboard.down('Shift');
    await click(state.pick);
    await settle();
    state = await inspectorState(page);
    check(state.pending && !state.picking && !state.capture, 'held activation did not wait before arming');
    await page.keyboard.press('Escape');
    await page.keyboard.up('Shift');
    await settle();
    state = await inspectorState(page);
    await shot('pending-escape');
    check(!state.pending && !state.picking && !state.capture && state.selected === initialSelectionBeforePending,
        `pending Escape did not cancel activation: pending=${state.pending}, picking=${state.picking}, capture=${state.capture}, selected=${state.selected}`);
    await pick();
    const initialSelection = state.selected;
    await click((await inspectorState(page)).pick); // the tool is an empty target
    await settle();
    state = await inspectorState(page);
    check(state.picking && state.selected === initialSelection, `empty click changed selection or stopped picking: initial=${initialSelection} state=${JSON.stringify(state)}`);
    await move(state.toggle);
    await settle();
    state = await inspectorState(page);
    const target = state.highlight;
    check(target > 0 && state.selected === initialSelection, 'hover did not highlight without selecting');
    await shot('hover');
    // A stable pointer must stop scanning, independently of unchanged pixels.
    const visits = (await inspectorState(page)).visits;
    const ticks = await page.evaluate(() => gweniRun.ticks);
    await page.waitForFunction(t => gweniRun.ticks >= t+8, ticks);
    check((await inspectorState(page)).visits === visits, 'stationary picking kept visiting geometry');
    await page.mouse.down();
    state = await inspectorState(page);
    check(state.selected === target && !state.picking && state.capture,
        `selection press: selected=${state.selected}, expected=${target}, picking=${state.picking}, capture=${state.capture}; expected selected target, picking=false, capture=true`);
    await page.mouse.up();
    await settle();
    state = await inspectorState(page);
    check(!state.capture && !state.toggled, 'selection gesture reached the application toggle');
    check(state.detailsMatch && state.rowSelected && state.row && state.row.y >= state.tree.y
        && state.row.y+state.row.height <= state.tree.y+state.tree.height,
        `picked row was not selected/revealed: ${JSON.stringify(state)}`);
    await shot('picked');
    await pick();
    await move(state.pick);
    await page.mouse.down();
    await page.keyboard.down('Escape');
    state = await inspectorState(page);
    check(!state.picking && state.capture, 'Escape did not cancel while retaining held gesture interception');
    await move(state.toggle);
    await page.mouse.up();
    await page.keyboard.up('Escape');
    await settle();
    state = await inspectorState(page);
    check(!state.capture && state.selected === target && !state.toggled, 'Escape leaked a release or changed selection');
    await click(state.toggle);
    await settle();
    state = await inspectorState(page);
    check(state.toggled, 'next ordinary application click did not work');
    await pick();
    await move(state.pick);
    await page.mouse.down();
    await page.keyboard.press('F12');
    state = await inspectorState(page);
    check(!state.open && state.capture, 'F12 close did not leave a held-release sink');
    await move(state.toggle);
    await page.mouse.up();
    await settle();
    state = await inspectorState(page);
    check(!state.capture && state.toggled, 'close leaked a release to the application');
    check(await followsOpen(false), 'visible action did not follow F12 closure');
    await openVisible();
    await settle();
    check((await inspectorState(page)).open, 'visible action failed after cancellation/closure');
    state = await inspectorState(page);
    await click({ x: state.window.x+state.window.width-30, y: state.window.y+3, width: 24, height: 20 });
    await settle();
    check(!(await inspectorState(page)).open && await followsOpen(false), 'window close button did not close/notify');
}
