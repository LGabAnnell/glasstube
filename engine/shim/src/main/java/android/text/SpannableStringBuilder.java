// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.text;

/** Text only; styles have no meaning here. */
public class SpannableStringBuilder implements CharSequence {
    private final StringBuilder b = new StringBuilder();
    public SpannableStringBuilder() {}
    public SpannableStringBuilder(CharSequence s) { b.append(s); }
    public SpannableStringBuilder append(CharSequence s) { b.append(s); return this; }
    public SpannableStringBuilder append(char c) { b.append(c); return this; }
    public int length() { return b.length(); }
    public char charAt(int i) { return b.charAt(i); }
    public CharSequence subSequence(int a, int z) { return b.subSequence(a, z); }
    public String toString() { return b.toString(); }
}
