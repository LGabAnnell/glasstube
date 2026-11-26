// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.content.res;

import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.InputStream;

public final class AssetManager {
    public InputStream open(String name) throws IOException {
        InputStream s = AssetManager.class.getClassLoader().getResourceAsStream(name);
        if (s == null) throw new FileNotFoundException(name);
        return s;
    }
}
