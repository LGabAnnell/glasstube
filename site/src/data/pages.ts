// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// The docs pages that exist, in order, each with its Markdown entry.
import { getEntry, type CollectionEntry } from 'astro:content';
import { groups, type DocLink } from './docs';

export type Entry = CollectionEntry<'guide'> | CollectionEntry<'repo'> | CollectionEntry<'repo-root'>;
export interface Page extends DocLink { group: string; entry: Entry }

export async function pages(): Promise<Page[]> {
    const out: Page[] = [];
    for (const g of groups)
        for (const p of g.pages) {
            const [collection, id] = p.from.split(':') as ['guide' | 'repo' | 'repo-root', string];
            const entry = (await getEntry(collection, id.toLowerCase())) as Entry | undefined;
            if (entry) out.push({ ...p, group: g.name, entry });
        }
    return out;
}
