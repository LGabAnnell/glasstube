package com.localebro.okhttpprofiler;

public class OkHttpProfilerInterceptor implements okhttp3.Interceptor {
    public okhttp3.Response intercept(Chain c) throws java.io.IOException { return c.proceed(c.request()); }
}
