// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// The display headings, drawn from Pricedown as artwork (its free licence does not cover web embedding, so the
// font file is never published): src/data/display.json -> src/generated/display.json, one outline per heading.
// Run where the font is: PRICEDOWN=/path/to/Pricedown\ Bl.otf npm run headings. The result is committed, so
// building the site does not need the font.
import fs from 'node:fs';
import os from 'node:os';
import opentype from 'opentype.js';

const file = process.env.PRICEDOWN || `${os.homedir()}/Documents/pricedown/Pricedown Bl.otf`;
const font = opentype.parse(fs.readFileSync(file).buffer);
const size = 100; // units of the outline; the page scales it
const out = {};
for (const { id, text } of JSON.parse(fs.readFileSync('src/data/display.json', 'utf8'))) {
    const path = font.getPath(text, 0, size * 0.8, size);
    const b = path.getBoundingBox();
    const pad = 2;
    out[id] = { text, d: path.toPathData(2), x: b.x1 - pad, y: b.y1 - pad, w: b.x2 - b.x1 + 2 * pad, h: b.y2 - b.y1 + 2 * pad, size };
}
fs.writeFileSync('src/generated/display.json', JSON.stringify(out));
console.log(`${Object.keys(out).length} headings drawn from ${file}`);
