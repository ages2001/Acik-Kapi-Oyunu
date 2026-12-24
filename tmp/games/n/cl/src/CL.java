import java.net.*; import java.util.*; import java.util.jar.*; import java.io.*;
/** CL SECONDS JAR... : loads every class of the jars again and again with new class loaders; a NullPointerException that nobody can explain is counted */
public class CL {
    public static void main(String[] a) throws Exception {
        long end = System.currentTimeMillis() + Long.parseLong(a[0]) * 1000; List<URL> u = new ArrayList<>(); List<String> names = new ArrayList<>();
        for (int i = 1; i < a.length; i++) { u.add(new File(a[i]).toURI().toURL()); try (JarFile j = new JarFile(a[i])) { for (Enumeration<JarEntry> e = j.entries(); e.hasMoreElements(); ) { String n = e.nextElement().getName(); if (n.endsWith(".class")) names.add(n.substring(0, n.length() - 6).replace('/', '.')); } } }
        System.out.println(names.size() + " classes"); int round = 0, npe = 0, other = 0; long n = 0;
        while (System.currentTimeMillis() < end) {
            URLClassLoader l = new URLClassLoader(u.toArray(new URL[0]), null); long t = System.currentTimeMillis();
            for (String s : names) {
                try { l.loadClass(s); n++; } catch (NullPointerException e) { npe++; System.out.println("NPE at class " + s); e.printStackTrace(System.out); System.out.flush(); } catch (Throwable e) { other++; if (other < 4) System.out.println(s + ": " + e); }
                if (System.currentTimeMillis() >= end) break;
            }
            l.close(); round++; System.out.println("round " + round + ": " + n + " loaded, " + npe + " NullPointerExceptions, " + other + " others, " + (System.currentTimeMillis() - t) / 1000 + " s"); System.out.flush();
        }
    }
}
