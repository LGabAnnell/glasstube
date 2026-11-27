// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
import { defineCollection, z } from 'astro:content';
import { glob } from 'astro/loaders';

const page = z.object({ title: z.string().optional(), description: z.string().optional() }).passthrough();

export const collections = {
    // pages written for the site
    guide: defineCollection({ loader: glob({ pattern: '**/*.md', base: './src/content/docs' }), schema: page }),
    // the developer docs, read from the repository so they stay next to the code
    repo: defineCollection({ loader: glob({ pattern: '*.md', base: '../docs' }), schema: page }),
    'repo-root': defineCollection({ loader: glob({ pattern: 'CONTRIBUTING.md', base: '..' }), schema: page }),
};
