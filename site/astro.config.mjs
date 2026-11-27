// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
import { defineConfig } from 'astro/config';
import repoLinks, { dropTitle } from './scripts/links.mjs';
import { repoLinks as map } from './src/data/docs.ts';

// The host is not chosen yet: every link is relative to SITE_BASE ("/" by default, "/glasstube/" for a
// project page on GitHub or Codeberg Pages).
const base = (process.env.SITE_BASE || '/').replace(/\/?$/, '/');

export default defineConfig({
    base,
    site: process.env.SITE_URL || 'https://example.org',
    trailingSlash: 'ignore',
    build: { format: 'directory' },
    markdown: {
        shikiConfig: { theme: 'github-dark-dimmed', wrap: false },
        rehypePlugins: [dropTitle, [repoLinks, { map, base }]],
    },
});
