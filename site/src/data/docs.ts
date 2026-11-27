// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
// The technical documentation's pages, in order. `from` says where each page's Markdown is:
//   repo:<id>       docs/<id>.md in the repository: written next to the code, readable on the forge too
//   repo-root:<id>  <id>.md at the repository's top (CONTRIBUTING)
//   guide:<id>      site/src/content/docs/<id>.md: pages made for the site (the generated references)
// A page whose file does not exist yet shows dimmed in the sidebar and is not built.
// (The user guide the docs started as is kept in site/archive/.)
export interface DocLink { slug: string; title: string; from: string }
export interface DocGroup { name: string; blurb: string; pages: DocLink[] }

export const groups: DocGroup[] = [
    { name: 'Overview', blurb: 'What GlassTube is made of, and the rules the code keeps.', pages: [
        { slug: 'overview/architecture', title: 'Architecture', from: 'repo:architecture' },
        { slug: 'overview/network', title: 'What it talks to', from: 'repo:network' },
    ] },
    { name: 'How it works', blurb: 'Each part of the application, from a click to a frame on screen.', pages: [
        { slug: 'internals/playback', title: 'Playback', from: 'repo:playback' },
        { slug: 'internals/engine', title: 'The engine', from: 'repo:engine' },
        { slug: 'internals/rendering', title: 'Glass, theme and motion', from: 'repo:rendering' },
        { slug: 'internals/interface', title: 'Windows, tabs and pages', from: 'repo:interface' },
        { slug: 'internals/transcripts', title: 'Transcripts', from: 'repo:transcripts' },
        { slug: 'internals/comments', title: 'Comments', from: 'repo:comments' },
        { slug: 'internals/notes', title: 'Notes', from: 'repo:notes' },
        { slug: 'internals/downloads', title: 'Downloads', from: 'repo:downloads' },
        { slug: 'internals/sponsorblock', title: 'SponsorBlock and dislikes', from: 'repo:sponsorblock' },
    ] },
    { name: 'Data and formats', blurb: 'Every file GlassTube writes, and what is in it.', pages: [
        { slug: 'data/files', title: 'Files and folders', from: 'repo:settings' },
        { slug: 'data/formats', title: 'File formats', from: 'repo:formats' },
    ] },
    { name: 'Integration', blurb: 'How GlassTube fits into the desktop and the shell.', pages: [
        { slug: 'integration/command-line', title: 'Command line', from: 'repo:command-line' },
        { slug: 'integration/desktop', title: 'MPRIS, notifications, one instance', from: 'repo:desktop' },
    ] },
    { name: 'Reference', blurb: 'Exact lists, made from the code when the site is built.', pages: [
        { slug: 'reference/settings', title: 'Settings', from: 'guide:reference/settings' },
        { slug: 'reference/shortcuts', title: 'Keyboard shortcuts', from: 'guide:reference/shortcuts' },
    ] },
    { name: 'Development', blurb: 'Building, testing and changing GlassTube.', pages: [
        { slug: 'development/building', title: 'Building', from: 'repo:building' },
        { slug: 'development/testing', title: 'Testing', from: 'repo:testing' },
        { slug: 'development/contributing', title: 'Contributing', from: 'repo-root:CONTRIBUTING' },
        { slug: 'development/decisions', title: 'Design decisions', from: 'repo:decisions' },
        { slug: 'development/speed', title: 'Speed measurements', from: 'repo:speed' },
        { slug: 'development/cleanup', title: 'The 2026 clean-up', from: 'repo:cleanup' },
    ] },
];

// links between the repository's Markdown files, as site pages: every repo page by its file name
export const repoLinks: Record<string, string> = Object.fromEntries(
    groups.flatMap((g) => g.pages).filter((p) => p.from.startsWith('repo')).map((p) => [`${p.from.split(':')[1]}.md`, p.slug]),
);
