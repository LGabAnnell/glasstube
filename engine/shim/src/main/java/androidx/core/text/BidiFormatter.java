// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package androidx.core.text;

/** Qt lays out mixed-direction text itself. */
public final class BidiFormatter {
    private static final BidiFormatter I = new BidiFormatter();
    public static BidiFormatter getInstance() { return I; }
    public String unicodeWrap(String s) { return s; }
    public CharSequence unicodeWrap(CharSequence s) { return s; }
}
