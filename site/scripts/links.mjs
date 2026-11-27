// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// Rehype plugins for the repository's Markdown, as the site shows it.
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { visit } from 'unist-util-visit';

const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');

// Links between the repository's Markdown files (engine.md, docs/building.md, CONTRIBUTING.md) become links to the
// site's pages. A link to any other file of the repository (LICENSE, src/...) goes to the repository's web view
// when SITE_REPO is set (for example https://codeberg.org/you/glasstube), and is plain text until then.
export default function repoLinks({ map, base, repo = process.env.SITE_REPO, branch = process.env.SITE_BRANCH || 'main' }) {
    return (tree, file) => visit(tree, 'element', (node) => {
        if (node.tagName !== 'a' || typeof node.properties?.href !== 'string') return;
        const href = node.properties.href;
        if (/^[a-z]+:|^#|^\//i.test(href)) return;
        const [where, hash = ''] = href.split('#');
        const slug = map[where.split('/').pop()];
        if (slug) {
            node.properties.href = `${base}docs/${slug}/${hash ? '#' + hash : ''}`;
            return;
        }
        const from = file?.path ? path.dirname(file.path) : repoRoot;
        const inRepo = path.relative(repoRoot, path.resolve(from, where));
        if (inRepo.startsWith('..')) return;
        if (repo) node.properties.href = `${repo.replace(/\/$/, '')}/src/branch/${branch}/${inRepo}`.replace('/src/branch/', /github\.com/.test(repo) ? '/blob/' : '/src/branch/');
        else { node.tagName = 'span'; delete node.properties.href; }
    });
}

// The page's own "# Title" is dropped: the docs layout draws the title from the page list.
export function dropTitle() {
    return (tree) => {
        const i = tree.children.findIndex((n) => n.type === 'element');
        if (i >= 0 && tree.children[i].tagName === 'h1') tree.children.splice(i, 1);
    };
}
