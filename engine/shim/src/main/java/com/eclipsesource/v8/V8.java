// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.eclipsesource.v8;

import com.caoccao.javet.exceptions.JavetException;
import com.caoccao.javet.interop.V8Host;
import com.caoccao.javet.interop.V8Runtime;
import com.caoccao.javet.interop.callback.IJavetDirectCallable;
import com.caoccao.javet.interop.callback.JavetCallbackContext;
import com.caoccao.javet.interop.callback.JavetCallbackType;
import com.caoccao.javet.values.V8Value;
import com.caoccao.javet.values.primitive.V8ValuePrimitive;

/** The J2V8 calls SmartTube makes, on a current V8. */
public class V8 extends V8Object {
    private final V8Runtime rt;
    private final V8Locker locker = new V8Locker();
    private V8(V8Runtime rt) { this.rt = rt; }

    public static V8 createV8Runtime() {
        try { return new V8(V8Host.getV8Instance().createV8Runtime()); }
        catch (JavetException e) { throw new V8RuntimeException(e.getMessage(), e); }
    }
    public V8Locker getLocker() { return locker; }
    public synchronized String executeStringScript(String js) {
        try (V8Value v = rt.getExecutor(js).execute()) {
            if (v.isUndefined()) throw new V8ResultUndefined("undefined");
            return v.isNull() ? null : v.toString();
        } catch (JavetException e) { throw new V8ScriptExecutionException(e.getMessage(), e); }
    }
    public synchronized void executeVoidScript(String js) {
        try { rt.getExecutor(js).executeVoid(); }
        catch (JavetException e) { throw new V8ScriptExecutionException(e.getMessage(), e); }
    }
    public synchronized Object executeJSFunction(String name) {
        try (V8Value v = rt.getGlobalObject().invoke(name)) {
            return v instanceof V8ValuePrimitive<?> ? ((V8ValuePrimitive<?>) v).getValue() : null;
        } catch (JavetException e) { throw new V8ScriptExecutionException(e.getMessage(), e); }
    }
    public synchronized V8 registerJavaMethod(JavaVoidCallback cb, String name) {
        try {
            JavetCallbackContext c = new JavetCallbackContext(name, JavetCallbackType.DirectCallNoThisAndNoResult,
                (IJavetDirectCallable.NoThisAndNoResult<Exception>) args -> {
                    Object[] a = new Object[args.length];
                    for (int i = 0; i < a.length; i++) a[i] = args[i].isNullOrUndefined() ? null : args[i].toString();
                    cb.invoke(this, new V8Array(a));
                });
            rt.getGlobalObject().bindFunction(c);
            return this;
        } catch (JavetException e) { throw new V8RuntimeException(e.getMessage(), e); }
    }
    public synchronized void release(boolean report) {
        try { rt.lowMemoryNotification(); rt.close(); } catch (JavetException e) { }
    }
    public void release() { release(false); }
}
