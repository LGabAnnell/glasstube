// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// The Settings reference page, made from src/settings/Settings.h so it cannot drift from the code:
// every Setting and SettingFamily, its key in glasstube.ini, its type, its default and its comment.
// Fails when a setting has no comment, so a new setting cannot arrive undocumented.
import fs from 'node:fs';

const header = fs.readFileSync(new URL('../../src/settings/Settings.h', import.meta.url), 'utf8');
const out = new URL('../src/content/docs/reference/settings.md', import.meta.url);

const types = { bool: 'true / false', int: 'whole number', qlonglong: 'whole number', double: 'number', QString: 'text', QStringList: 'list', QSize: 'size', QPointF: 'point' };
const placeholders = { 'sidebar/': '<width class>', 'sponsorblock/': '<category>', 'sponsorblock/votes/': '<part id>' };
const value = (v) => {
    v = v.trim();
    let m;
    if ((m = v.match(/^QStringLiteral\("(.*)"\)$/))) return `\`${m[1]}\``;
    if (v === 'QString()') return '*empty*';
    if (v === 'QStringList()') return '*empty list*';
    if ((m = v.match(/^QSize\((\d+), (\d+)\)$/))) return `\`@Size(${m[1]} ${m[2]})\``;
    if ((m = v.match(/^QPointF\(([\d.]+), ([\d.]+)\)$/))) return `\`@PointF(${m[1]} ${m[2]})\``;
    return `\`${v}\``;
};
const cell = (s) => s.replace(/\|/g, '\\|').replace(/\s+/g, ' ').trim();

const groups = [];
let group = null, doc = [], note = '', depth = 0, missing = [];
for (const raw of header.split('\n')) {
    const line = raw.trim();
    let m;
    if ((m = line.match(/^namespace (\w+)$/)) && m[1] !== 'Settings') { group = { name: m[1], blocks: [{ note: '', rows: [] }] }; groups.push(group); doc = []; continue; }
    if (!group) continue;
    if (line.startsWith('///')) { doc.push(line.slice(3).trim()); continue; }
    if (line.startsWith('//')) { group.blocks.push({ note: line.slice(2).trim(), rows: [] }); doc = []; continue; }
    m = line.match(/^inline const (Setting|SettingFamily)<([\w:]+)> (\w+) \{"([^"]+)", (.*)\};(?:\s*\/\/\s*(.*))?$/);
    if (m) {
        const [, kind, type, name, key, fallback, comment] = m;
        const text = [...doc, comment || ''].filter(Boolean).join(' ');
        if (!text) missing.push(`${group.name}::${name}`);
        group.blocks.at(-1).rows.push({
            key: kind === 'SettingFamily' ? key + (placeholders[key] ?? '<name>') : key,
            code: `Settings::${group.name}::${name}`, type: types[type] ?? type, fallback: value(fallback), text,
        });
        doc = [];
        continue;
    }
    if (line && !line.startsWith('{') && !line.startsWith('}')) doc = [];
}
if (missing.length) {
    console.error(`settings.mjs: these settings have no comment in Settings.h: ${missing.join(', ')}`);
    process.exit(1);
}

const count = groups.reduce((n, g) => n + g.blocks.reduce((k, b) => k + b.rows.length, 0), 0);
let md = `---
title: Settings
description: Every key GlassTube reads from glasstube.ini, with its type, default and meaning. Made from src/settings/Settings.h when the site is built.
---

GlassTube keeps its settings in \`~/.config/glasstube/glasstube.ini\`, written by Qt's \`QSettings\` in INI format.
A key such as \`player/autoplay\` is the line \`autoplay=\` in the \`[player]\` section. A key that is not in the file
has its default, so the file only holds what was changed; deleting a line puts that setting back.

Edit the file with GlassTube closed. Values are written the way Qt writes them: \`true\`/\`false\`, plain numbers,
text (quoted when it has commas), lists separated by commas, and sizes and points as \`@Size(w h)\` and
\`@PointF(x y)\`. In the code, every setting is read and written by its name, shown under each key, never by the key itself.

There are ${count} entries below. Three are families, one key per member: they are marked with \`<…>\`.
`;
for (const g of groups) {
    md += `\n## ${g.name}\n`;
    for (const b of g.blocks) {
        if (!b.rows.length) continue;
        if (b.note) md += `\n${b.note}\n`;
        md += `\n| Key | Type | Default | Meaning |\n|---|---|---|---|\n`;
        for (const r of b.rows) md += `| \`${r.key}\`<small>${r.code}</small> | ${r.type} | ${r.fallback} | ${cell(r.text.charAt(0).toUpperCase() + r.text.slice(1))} |\n`;
    }
}
fs.mkdirSync(new URL('.', out), { recursive: true });
fs.writeFileSync(out, md);
console.log(`settings.mjs: ${count} settings in ${groups.length} groups`);
