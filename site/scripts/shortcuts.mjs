// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// The Keyboard shortcuts reference page.
// - The window's shortcuts are read from the actions src/app/MainWindow.cpp registers (action, playerAction,
//   addBarAction, and menu entries with a QKeySequence).
// - The Shorts view and the picture-in-picture window handle keys in their own keyPressEvent; their meanings are
//   written here, and the build fails if the keys in those switch statements and the keys written here differ.
import fs from 'node:fs';

const src = (p) => fs.readFileSync(new URL(`../../src/${p}`, import.meta.url), 'utf8');
const out = new URL('../src/content/docs/reference/shortcuts.md', import.meta.url);

const names = {
    Space: 'Space', Left: '←', Right: '→', Up: '↑', Down: '↓', Semicolon: ';', Plus: '+', Equal: '=', Minus: '-',
    Greater: '>', Less: '<', Period: '.', Comma: ',', Escape: 'Esc', Return: 'Enter', Enter: 'Enter (keypad)', Slash: '/',
    Tab: 'Tab', Backtab: 'Tab', PageDown: 'Page Down', PageUp: 'Page Up', Home: 'Home', End: 'End',
};
const keyName = (k) => names[k] ?? k;
const combo = (expr) => {
    const mods = [];
    if (/Qt::CTRL/.test(expr)) mods.push('Ctrl');
    if (/Qt::ALT/.test(expr)) mods.push('Alt');
    if (/Qt::SHIFT/.test(expr)) mods.push('Shift');
    const key = expr.match(/Qt::Key_(\w+)/)?.[1];
    if (key === 'Backtab' || (key === 'Tab' && mods.includes('Shift'))) return [...mods.filter((m) => m !== 'Shift'), 'Shift', 'Tab'];
    if ((key === 'Greater' || key === 'Less') && mods.includes('Shift')) return null; // the same key, as some layouts send it
    return [...mods, keyName(key)];
};
const esc = (t) => t.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
// one key or a combination, as a list of its parts: ['Ctrl', 'T']
const kbd = (parts) => [].concat(parts).map((p) => `<kbd>${esc(p)}</kbd>`).join('+');
const keysCell = (list) => [...new Map(list.filter(Boolean).map((k) => [k.join('\u0000'), k])).values()].map(kbd).join(' or ');

// ── the window's actions
const main = src('app/MainWindow.cpp');
const playback = new Set(['Write a note', 'Theater mode', 'Full screen', 'Exit full screen', 'Picture in picture', 'Next video', 'Previous video']);
const rows = { play: [], window: [] };
const seen = new Set();
const re = /\b(playerAction|action)\(\s*tr\("([^"]+)"\)(\.arg\([^)]*\))?,\s*\{([^}]*)\}(?:,[^;]*?,\s*(true)\);)?/g;
for (const m of main.matchAll(re)) {
    const [, kind, text, arg, keys, repeat] = m;
    const list = [...keys.matchAll(/K\(([^()]*(?:\([^()]*\))?[^()]*)\)/g)].map((k) => combo(k[1]));
    let label = text, cell = keysCell(list);
    if (arg && text === 'Jump to %1%') { label = 'Jump to 0%, 10%, … 90% of the video'; cell = `${kbd('0')} … ${kbd('9')}`; }
    else if (arg && text === 'Tab %1') { label = 'Go to tab 1 to 8; 9 is the last tab'; cell = `${kbd(['Ctrl', '1'])} … ${kbd(['Ctrl', '9'])}`; }
    if (seen.has(label)) continue;
    seen.add(label);
    (kind === 'playerAction' || playback.has(text) ? rows.play : rows.window).push({ label, cell, repeat: !!repeat });
}
for (const m of main.matchAll(/addBarAction\("[^"]+",\s*tr\("([^"]+)"\),\s*QKeySequence\(([^;]*?)\),/g))
    rows.window.push({ label: m[1], cell: keysCell([combo(m[2])]) });
const menuNames = { Larger: 'Larger video cards', Smaller: 'Smaller video cards', Normal: 'Video cards at their normal size' }; // entries of the Cards menu
for (const m of main.matchAll(/addAction\([^;]*?tr\("([^"]+)"\),\s*QKeySequence\(([^)]*)\)/g))
    rows.window.push({ label: menuNames[m[1]] ?? m[1], cell: keysCell([combo(m[2])]) });
if (rows.play.length < 20 || rows.window.length < 10) {
    console.error(`shortcuts.mjs: found only ${rows.play.length} playback and ${rows.window.length} window shortcuts; has MainWindow.cpp changed shape?`);
    process.exit(1);
}

// ── keys handled by a view's own keyPressEvent
const own = [
    { file: 'shorts/ShortsView.cpp', fn: 'ShortsView::keyPressEvent', name: 'Shorts', rows: [
        [['Down', 'J', 'PageDown'], 'Next Short'],
        [['Up', 'K', 'PageUp'], 'Previous Short'],
        [['Home'], 'Back to the first Short'],
        [['Space'], 'Play or pause'],
        [['Left', 'Right'], 'Back or forward 3 seconds'],
        [['M'], 'Mute or unmute every Short'],
        [['L'], 'Like'],
        [['C'], 'Show or hide the comments'],
        [['Escape'], 'Close the comments'],
    ] },
    { file: 'player/PipWindow.cpp', fn: 'PipWindow::keyPressEvent', name: 'The picture-in-picture window', rows: [
        [['Space', 'K'], 'Play or pause'],
        [['Left', 'J'], 'Back 10 seconds'],
        [['Right', 'L'], 'Forward 10 seconds'],
        [['Up'], 'Volume up'],
        [['Down'], 'Volume down'],
        [['M'], 'Mute'],
        [['P'], 'Back into the window'],
        [['Escape'], 'Close the floating window'],
    ] },
];
for (const o of own) {
    const code = src(o.file);
    const start = code.indexOf(`void ${o.fn}`);
    const body = code.slice(start, code.indexOf('\n}\n', start));
    const inCode = new Set([...body.matchAll(/case Qt::Key_(\w+):/g)].map((m) => m[1]));
    const written = new Set(o.rows.flatMap((r) => r[0]));
    const diff = [...inCode].filter((k) => !written.has(k)).concat([...written].filter((k) => !inCode.has(k)));
    if (start < 0 || diff.length) {
        console.error(`shortcuts.mjs: the keys of ${o.fn} and of this page differ: ${diff.join(', ') || 'function not found'}`);
        process.exit(1);
    }
}

const table = (list) => `| Keys | What they do |\n|---|---|\n${list.map((r) => `| ${r.cell} | ${r.label}${r.repeat ? ' (hold to repeat)' : ''} |`).join('\n')}\n`;
let md = `---
title: Keyboard shortcuts
description: Every key GlassTube answers to, read from the code when the site is built.
---

Single keys (without <kbd>Ctrl</kbd>, <kbd>Alt</kbd> or <kbd>Meta</kbd>) give way to what has focus: in a text field
every key but <kbd>Esc</kbd> goes to the field; on a button <kbd>Space</kbd> presses it; in a list, slider, tab bar
or drop-down, <kbd>Enter</kbd>, the arrows, <kbd>Home</kbd> and <kbd>End</kbd> stay there. Function keys always
reach GlassTube.

The player's keys act on the current tab's video, including one floating in picture in picture or playing as
sound only.

## Playback

${table(rows.play)}
## Window and tabs

${table(rows.window)}`;
for (const o of own) md += `\n## ${o.name}\n\nThese work while ${o.name === 'Shorts' ? 'the Shorts view' : 'the floating window'} has focus.\n\n${table(o.rows.map(([k, label]) => ({ cell: k.map((x) => kbd(keyName(x))).join(' or '), label })))}`;
md += `\n## Elsewhere\n\n| Keys | What they do |\n|---|---|\n| ${kbd(['Ctrl', 'F'])} | On a channel's page: to the channel's search box |\n`;

fs.writeFileSync(out, md);
console.log(`shortcuts.mjs: ${rows.play.length} playback, ${rows.window.length} window, ${own.map((o) => o.rows.length).join(' + ')} view shortcuts`);
