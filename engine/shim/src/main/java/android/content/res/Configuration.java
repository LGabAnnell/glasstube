// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.content.res;

import android.os.LocaleList;
import java.util.Locale;
public class Configuration {
    public Locale locale = Locale.getDefault();
    public int screenWidthDp = 1920, screenHeightDp = 1080, uiMode, orientation = 2;
    public Configuration() {}
    public Configuration(Configuration c) { locale = c.locale; }
    public LocaleList getLocales() { return new LocaleList(locale); }
    public void setLocale(Locale l) { locale = l; }
}
