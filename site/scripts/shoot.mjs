// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// Screenshots of the built site in a headless Chromium: node scripts/shoot.mjs OUT_DIR URL_BASE [name=path@WxH[:full] ...]
// Scrolls each page through once so everything that rises in on scroll has risen.
import puppeteer from 'puppeteer-core';
import fs from 'node:fs';

const [out, root, ...jobs] = process.argv.slice(2);
fs.mkdirSync(out, { recursive: true });
const browser = await puppeteer.launch({
    executablePath: process.env.CHROME || '/opt/helium/helium',
    headless: true,
    userDataDir: `${out}/.profile`,
    args: ['--no-sandbox', '--hide-scrollbars', '--use-angle=vulkan', '--enable-features=Vulkan', '--ignore-gpu-blocklist'],
});
// a new profile's first page can be navigated away once by the browser's own first run: warm it up
{ const p = await browser.newPage(); await p.goto(root + '/', { waitUntil: 'networkidle0' }).catch(() => {}); await new Promise((r) => setTimeout(r, 2500)); await p.close(); }
for (const job of jobs) {
    const [, name, path, w, h, full, dpr, sel] = job.match(/^([^=]+)=([^@]*)@(\d+)x(\d+)(:full)?(?:\*(\d))?(?:~(.+))?$/);
    const page = await browser.newPage();
    await page.setViewport({ width: +w, height: +h, deviceScaleFactor: +(dpr || 1) });
    if (process.env.REDUCED) await page.emulateMediaFeatures([{ name: 'prefers-reduced-motion', value: 'reduce' }]);
    await page.goto(root + path, { waitUntil: 'networkidle0' });
    await page.evaluate(async () => {
        await document.fonts.ready;
        document.documentElement.style.scrollBehavior = 'auto';
        for (let y = 0; y < document.body.scrollHeight; y += innerHeight / 2) { scrollTo(0, y); await new Promise((r) => setTimeout(r, 120)); }
        scrollTo(0, 0);
    });
    await page.evaluate(async (sel) => {
        if (sel) { document.querySelector(sel).scrollIntoView({ block: 'start' }); scrollBy(0, -70); }
        await new Promise((r) => setTimeout(r, 1600));
    }, sel || '');
    const wide = await page.evaluate(() => document.documentElement.scrollWidth > innerWidth);
    await page.screenshot({ path: `${out}/${name}.png`, fullPage: !!full });
    console.log(name, wide ? 'SIDE-SCROLL' : 'ok');
    await page.close();
}
await browser.close();
