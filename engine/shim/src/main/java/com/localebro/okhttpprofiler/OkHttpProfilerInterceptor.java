// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.localebro.okhttpprofiler;

public class OkHttpProfilerInterceptor implements okhttp3.Interceptor {
    public okhttp3.Response intercept(Chain c) throws java.io.IOException { return c.proceed(c.request()); }
}
