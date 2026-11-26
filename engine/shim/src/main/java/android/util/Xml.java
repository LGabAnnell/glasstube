// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.util;

import org.xmlpull.v1.XmlPullParser;
import org.xmlpull.v1.XmlSerializer;

public class Xml {
    public static XmlSerializer newSerializer() { return new org.kxml2.io.KXmlSerializer(); }
    public static XmlPullParser newPullParser() {
        try {
            org.kxml2.io.KXmlParser p = new org.kxml2.io.KXmlParser();
            p.setFeature(XmlPullParser.FEATURE_PROCESS_NAMESPACES, true);
            return p;
        } catch (Exception e) { throw new AssertionError(e); }
    }
}
