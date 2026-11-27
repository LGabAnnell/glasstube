// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT
//
// Makes android-stubs.jar: the Android API classes the engine refers to (android-api.txt), with their
// parents, as declarations only. Every method throws RuntimeException("Stub!"), as the SDK's own
// android.jar does, and static initialisers do nothing. Classes the shim provides are left out; it wins.
//
//   java -cp asm.jar StubGen.java android.jar android-api.txt shim.jar out.jar
import org.objectweb.asm.*;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

public class StubGen {
    public static void main(String[] a) throws Exception {
        ZipFile sdk = new ZipFile(a[0]);
        Set<String> shim = new HashSet<>();
        try (ZipFile z = new ZipFile(a[2])) {
            z.stream().map(ZipEntry::getName).filter(n -> n.endsWith(".class")).forEach(n -> shim.add(n.substring(0, n.length() - 6)));
        }
        Deque<String> todo = new ArrayDeque<>();
        for (String line : Files.readAllLines(Path.of(a[1]))) {
            line = line.strip();
            if (!line.isEmpty() && !line.startsWith("#"))
                todo.add(line.replace('.', '/'));
        }
        Map<String, byte[]> out = new TreeMap<>();
        while (!todo.isEmpty()) {
            String name = todo.poll();
            if (out.containsKey(name) || shim.contains(name))
                continue;
            ZipEntry e = sdk.getEntry(name + ".class");
            if (e == null) {
                // a nested class written with a dot: android.view.View.OnClickListener
                int dot = name.lastIndexOf('/');
                if (dot > 0 && sdk.getEntry(name.substring(0, dot) + "$" + name.substring(dot + 1) + ".class") != null)
                    todo.add(name.substring(0, dot) + "$" + name.substring(dot + 1));
                else
                    System.err.println("not in the SDK: " + name);
                continue;
            }
            ClassReader r = new ClassReader(sdk.getInputStream(e).readAllBytes());
            ClassWriter w = new ClassWriter(0);
            r.accept(new Stubber(w, todo), ClassReader.SKIP_CODE | ClassReader.SKIP_DEBUG | ClassReader.SKIP_FRAMES);
            out.put(name, w.toByteArray());
        }
        try (ZipOutputStream z = new ZipOutputStream(new FileOutputStream(a[3]))) {
            for (var c : out.entrySet()) {
                ZipEntry ze = new ZipEntry(c.getKey() + ".class");
                ze.setTime(0); // the same bytes every build
                z.putNextEntry(ze);
                z.write(c.getValue());
            }
        }
        System.out.println(out.size() + " classes");
    }

    /** Keeps a class's shape; replaces what its methods do. */
    static class Stubber extends ClassVisitor {
        final Deque<String> todo;

        Stubber(ClassVisitor cv, Deque<String> todo) {
            super(Opcodes.ASM9, cv);
            this.todo = todo;
        }

        @Override
        public void visit(int version, int access, String name, String sig, String sup, String[] ifaces) {
            if (sup != null && sup.startsWith("android/"))
                todo.add(sup);
            if (ifaces != null)
                for (String i : ifaces)
                    if (i.startsWith("android/"))
                        todo.add(i);
            super.visit(version, access, name, sig, sup, ifaces);
        }

        @Override
        public AnnotationVisitor visitAnnotation(String d, boolean v) {
            return null;
        }

        @Override
        public FieldVisitor visitField(int access, String name, String desc, String sig, Object value) {
            FieldVisitor f = super.visitField(access, name, desc, sig, value);
            return new FieldVisitor(Opcodes.ASM9, f) {
                @Override
                public AnnotationVisitor visitAnnotation(String d, boolean v) {
                    return null;
                }
            };
        }

        @Override
        public MethodVisitor visitMethod(int access, String name, String desc, String sig, String[] ex) {
            boolean body = (access & Opcodes.ACC_ABSTRACT) == 0;
            access &= ~Opcodes.ACC_NATIVE;
            MethodVisitor m = super.visitMethod(access, name, desc, sig, ex);
            if (body) {
                m.visitCode();
                if (name.equals("<clinit>")) {
                    m.visitInsn(Opcodes.RETURN);
                    m.visitMaxs(0, 0);
                } else {
                    m.visitTypeInsn(Opcodes.NEW, "java/lang/RuntimeException");
                    m.visitInsn(Opcodes.DUP);
                    m.visitLdcInsn("Stub!");
                    m.visitMethodInsn(Opcodes.INVOKESPECIAL, "java/lang/RuntimeException", "<init>", "(Ljava/lang/String;)V", false);
                    m.visitInsn(Opcodes.ATHROW);
                    m.visitMaxs(3, Type.getArgumentsAndReturnSizes(desc) >> 2);
                }
                m.visitEnd();
                return null;
            }
            return m;
        }
    }
}
