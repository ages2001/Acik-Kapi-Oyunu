import java.io.*;
import java.lang.reflect.Method;
import java.math.BigInteger;
import java.net.*;
import java.security.*;
import java.text.*;
import java.util.*;
import java.util.zip.*;

/**
 * JCON1 - what every Java can do in a console program (class file level 1.1, Java 1.1.8 to 21).
 * by the Retro Driver Consortium (initial development: ages2001) - RetroExtender test program, GPL-2.0
 *
 * java JCON1 [OUT.TXT [PART]]  : one line for each check, the same lines into OUT.TXT (UTF-8); only the checks with PART in their name
 */
public class JCON1 implements Serializable {
    static int ok, bad; static String part = "";
    static PrintWriter log;
    static File dir;
    static void say(String s) { System.out.println(s); System.out.flush(); if (log != null) { log.println(s); log.flush(); } }
    static String pad(String s, int n) { while (s.length() < n) s = s + " "; return s; }
    static abstract class T {
        String n;
        T(String n) { this.n = n; }
        abstract Object run() throws Throwable;
        void go() {
            if (n.indexOf(part) < 0) return;
            Object r; boolean g = true; long t0 = System.currentTimeMillis();
            try { r = run(); } catch (Throwable e) { g = false; r = e; if (log != null) e.printStackTrace(log); }
            if (g) ok++; else bad++;
            say(pad(n, 24) + (g ? "ok   " : "FAIL ") + r + "  [" + (System.currentTimeMillis() - t0) + " ms]");
        }
    }
    static void need(boolean c, String what) { if (!c) throw new RuntimeException("wrong: " + what); }
    static String P(String k) { return k + "=" + System.getProperty(k); }

    /* a loop the compilers have to get right: all integer and floating point operations */
    static long mix(int n) {
        long h = 1125899906842597L; int x = 12345; double d = 1.5; float f = 0.25f; int[] a = new int[256];
        for (int i = 1; i <= n; i++) {
            x = x * 1103515245 + 12345; int s = (x >>> 16) & 31;
            h = 31 * h + (x << s) + (x >> s) + (x >>> s) + (x ^ i) % (i & 1023 | 1) + ((long) x << s) / i;
            a[i & 255] += x; h ^= a[(i * 7) & 255]; h += ((long) x * i) % 1000003L;
            d = d * 1.0000001 + (i % 7) / 3.0 - Math.floor(d / 1000) ; f = f / 1.5f + i % 5;
            if ((i & 4095) == 0) { h += Double.doubleToLongBits(d) ^ Float.floatToIntBits(f); h += (long) (d * 1000) + (int) f; }
        }
        return h;
    }
    static int depth;
    static void deep(int n) { depth = n; deep(n + 1); }
    static class Bump extends Thread {
        static int total; static Object lock = new Object();
        public void run() { for (int i = 0; i < 20000; i++) synchronized (lock) { total++; } }
    }
    static class Ping extends Thread {
        static Object lock = new Object(); static int turn; int me;
        Ping(int m) { me = m; }
        public void run() {
            try { for (int i = 0; i < 500; i++) synchronized (lock) { while (turn != me) lock.wait(); turn = 1 - me; lock.notifyAll(); } } catch (InterruptedException e) { }
        }
    }
    static String readAll(InputStream in) throws IOException { StringBuffer b = new StringBuffer(); int c; while ((c = in.read()) >= 0) b.append((char) c); return b.toString().trim(); }
    int f1 = 7; String f2 = "text \u011f"; long[] f3 = { 1, 2, 3 };

    public static void main(final String[] arg) throws Exception {
        if (arg.length > 0 && arg[0].equals("-exit")) System.exit(7);
        if (arg.length > 0) log = new PrintWriter(new OutputStreamWriter(new FileOutputStream(arg[0]), "UTF8"));
        if (arg.length > 1) part = arg[1];
        new T("java") { Object run() { return P("java.version") + " " + P("java.vendor") + " " + P("java.vm.name") + " " + P("java.vm.info") + " " + P("java.class.version"); } }.go();
        new T("system") { Object run() { return P("os.name") + " " + P("os.version") + " " + P("os.arch") + " " + P("sun.os.patch.level"); } }.go();
        new T("user") { Object run() { return P("user.name") + " " + P("user.home") + " " + P("user.dir") + " " + P("java.io.tmpdir"); } }.go();
        new T("encoding") { Object run() { return P("file.encoding") + " " + P("sun.jnu.encoding") + " " + P("sun.stdout.encoding") + " " + P("user.language") + " locale " + Locale.getDefault(); } }.go();
        new T("time zone") { Object run() { return TimeZone.getDefault().getID() + " offset " + TimeZone.getDefault().getRawOffset() / 60000 + " min, " + new Date(); } }.go();
        new T("accents") { Object run() { return "\u00e4\u00f6\u00fc\u00df \u00e9\u00e8\u00ea \u00c7\u00e7\u00d1"; } }.go();
        new T("number loops") { Object run() { long t0 = System.currentTimeMillis(), h = 0; for (int i = 0; i < 20; i++) h ^= mix(100000 + i); need(h == -9022880832329670816L, "result " + h); return "right, " + (System.currentTimeMillis() - t0) + " ms"; } }.go();
        new T("math") { Object run() { double s = 0; for (int i = 1; i < 20000; i++) s += Math.sin(i) * Math.cos(i / 3.0) + Math.sqrt(i) / Math.exp(i / 5000.0) + Math.atan2(i, 7) + Math.log(i) + Math.pow(i, 0.3); need(Math.abs(s - 808507.8247315258) < 1e-6, "" + s); return "" + s; } }.go();
        new T("exceptions") { Object run() {
            int n = 0; int[] a = new int[3]; String s = null; Object o = "x";
            for (int i = 0; i < 3000; i++) {
                try { a[i % 3 + 3] = 1; } catch (ArrayIndexOutOfBoundsException e) { n++; }
                try { a[0] = i / (i - i); } catch (ArithmeticException e) { n++; }
                try { a[0] = s.length(); } catch (NullPointerException e) { n++; }
                try { Integer k = (Integer) o; } catch (ClassCastException e) { n++; }
            }
            need(n == 12000, "" + n); return n + " caught"; } }.go();
        new T("stack overflow") { Object run() { int n = 0; for (int i = 0; i < 3; i++) try { deep(0); } catch (StackOverflowError e) { n++; } need(n == 3 && depth > 500, n + " " + depth); return "caught 3 times, last at depth " + (depth > 1000 ? "over 1000" : "" + depth); } }.go();
        new T("out of memory") { Object run() { try { Vector v = new Vector(); for (int i = 0; i < 64; i++) v.addElement(new long[0x7ffffff0 / 4]); } catch (OutOfMemoryError e) { return "caught"; } throw new RuntimeException("no error"); } }.go();
        new T("threads") { Object run() throws Exception { Thread[] t = new Thread[8]; Bump.total = 0; for (int i = 0; i < 8; i++) (t[i] = new Bump()).start(); for (int i = 0; i < 8; i++) t[i].join(); need(Bump.total == 160000, "" + Bump.total); return "8 threads, sum " + Bump.total; } }.go();
        new T("wait, notify") { Object run() throws Exception { Thread a = new Ping(0), b = new Ping(1); a.start(); b.start(); a.join(); b.join(); return "1000 turns"; } }.go();
        new T("sleep, wait") { Object run() throws Exception {
            long t = System.currentTimeMillis(); Thread.sleep(300); long d1 = System.currentTimeMillis() - t; Object o = new Object(); t = System.currentTimeMillis(); synchronized (o) { o.wait(200); } long d2 = System.currentTimeMillis() - t;
            need(d1 >= 280 && d1 < 1500 && d2 >= 180 && d2 < 1500, d1 + " " + d2); return "slept " + d1 + " and " + d2 + " ms"; } }.go();
        new T("interrupt") { Object run() throws Exception { final boolean[] r = new boolean[1]; Thread t = new Thread() { public void run() { try { Thread.sleep(20000); } catch (InterruptedException e) { r[0] = true; } } }; t.start(); Thread.sleep(100); t.interrupt(); t.join(5000); need(r[0], "not interrupted"); return "woken"; } }.go();
        new T("garbage collection") { Object run() {
            Vector live = new Vector(); long n = 0; for (int i = 0; i < 40000; i++) { byte[] b = new byte[5000 + i % 3000]; b[i % 5000] = (byte) i; n += b.length; if (i % 40 == 0) live.addElement(b); }
            for (int i = 0; i < live.size(); i++) need(((byte[]) live.elementAt(i))[(i * 40) % 5000] == (byte) (i * 40), "object " + i);
            System.gc(); Runtime r = Runtime.getRuntime(); return (n >> 20) + " MB made, " + (r.totalMemory() >> 20) + " MB heap, " + ((r.totalMemory() - r.freeMemory()) >> 20) + " MB used"; } }.go();
        dir = new File(tmp(), "jcon1"); dir.mkdirs();
        new T("file, long name") { Object run() throws Exception {
            File f = new File(dir, "a file with a long name \u00e4\u00f6\u00fc.txt"); FileOutputStream o = new FileOutputStream(f); o.write("one\r\ntwo\r\n".getBytes()); o.close();
            BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(f))); String a = r.readLine(), b = r.readLine(); r.close(); String[] l = dir.list(); boolean in = false; for (int i = 0; i < l.length; i++) if (l[i].equals(f.getName())) in = true;
            need("one".equals(a) && "two".equals(b) && f.length() == 10 && in && f.exists() && f.canRead() && f.isFile(), a + b + f.length() + in);
            need(Math.abs(f.lastModified() - System.currentTimeMillis()) < 100000, "time " + new Date(f.lastModified()));
            File g = new File(dir, "another name with \u011f and \u015f.dat"); g.delete(); boolean ren = f.renameTo(g); need(ren && !f.exists() && g.exists(), "rename " + ren); String gn = null; l = dir.list(); for (int i = 0; i < l.length; i++) if (l[i].startsWith("another")) gn = l[i];
            need(g.delete() && !g.exists(), "delete"); return "written, listed, renamed (" + g.getName().equals(gn) + "), deleted; " + g.getCanonicalPath(); } }.go();
        new T("folders") { Object run() throws Exception { File d = new File(dir, "first level folder" + File.separator + "second.level.folder" + File.separator + "third"); need(d.mkdirs() || d.isDirectory(), "mkdirs"); File p = new File(d.getParent()); need(p.list().length == 1 && p.isDirectory(), "list"); need(d.delete() && p.delete() && new File(p.getParent()).delete(), "delete"); return d.getCanonicalPath(); } }.go();
        new T("random access") { Object run() throws Exception {
            File f = new File(dir, "random.bin"); RandomAccessFile r = new RandomAccessFile(f, "rw"); byte[] b = new byte[10000]; for (int i = 0; i < 200; i++) { b[0] = (byte) i; r.write(b); } need(r.length() == 2000000L, "" + r.length());
            for (int i = 199; i >= 0; i -= 3) { r.seek(i * 10000L); need(r.readByte() == (byte) i, "at " + i); } r.seek(1999992L); r.writeLong(0x1122334455667788L); r.seek(1999992L); need(r.readLong() == 0x1122334455667788L, "long"); r.seek(3000000000L); long p = r.getFilePointer(); r.close(); f.delete(); need(p == 3000000000L, "pointer " + p); return "right, pointer to " + p; } }.go();
        new T("file streams") { Object run() throws Exception {
            File f = new File(dir, "big.bin"); CRC32 c = new CRC32(), d = new CRC32(); byte[] b = new byte[65536]; Random q = new Random(5); OutputStream o = new BufferedOutputStream(new FileOutputStream(f)); for (int i = 0; i < 64; i++) { q.nextBytes(b); c.update(b); o.write(b); } o.close();
            InputStream in = new FileInputStream(f); int n; while ((n = in.read(b)) > 0) d.update(b, 0, n); in.close(); f.delete(); need(c.getValue() == d.getValue(), "crc"); return "4 MB written and read"; } }.go();
        new T("zip") { Object run() throws Exception {
            ByteArrayOutputStream bo = new ByteArrayOutputStream(); ZipOutputStream z = new ZipOutputStream(bo); byte[] b = new byte[100000]; for (int i = 0; i < b.length; i++) b[i] = (byte) (i % 97); z.putNextEntry(new ZipEntry("folder/entry.txt")); z.write(b); z.closeEntry(); z.close();
            File f = new File(dir, "test.zip"); FileOutputStream o = new FileOutputStream(f); o.write(bo.toByteArray()); o.close(); ZipFile zf = new ZipFile(f); ZipEntry e = zf.getEntry("folder/entry.txt"); InputStream in = zf.getInputStream(e); int n = 0, c; while ((c = in.read()) >= 0) { need(c == n % 97, "byte " + n); n++; } in.close(); zf.close(); f.delete(); return n + " -> " + bo.size() + " bytes, read back"; } }.go();
        new T("serialization") { Object run() throws Exception { ByteArrayOutputStream b = new ByteArrayOutputStream(); ObjectOutputStream o = new ObjectOutputStream(b); JCON1 x = new JCON1(); x.f1 = 99; o.writeObject(x); o.close(); JCON1 y = (JCON1) new ObjectInputStream(new ByteArrayInputStream(b.toByteArray())).readObject(); need(y.f1 == 99 && y.f2.equals(x.f2) && y.f3[2] == 3, "fields"); return b.size() + " bytes"; } }.go();
        new T("reflection") { Object run() throws Exception { Method m = String.class.getMethod("substring", new Class[] { Integer.TYPE, Integer.TYPE }); String s = null; for (int i = 0; i < 100; i++) s = (String) m.invoke("hello world", new Object[] { new Integer(6), new Integer(11) }); need("world".equals(s), s); return Class.forName("java.util.Vector").getMethods().length + " methods, " + s; } }.go();
        new T("big numbers") { Object run() { BigInteger f = BigInteger.valueOf(1); for (int i = 2; i <= 200; i++) f = f.multiply(BigInteger.valueOf(i)); String s = f.toString(); need(s.startsWith("7886578673647905035523632139") && s.length() == 375, s.substring(0, 20)); return "200! has " + s.length() + " digits"; } }.go();
        new T("digest, random") { Object run() throws Exception { MessageDigest m = MessageDigest.getInstance("SHA"); byte[] d = m.digest("abc".getBytes()); String s = new BigInteger(1, d).toString(16); need(s.equals("a9993e364706816aba3e25717850c26c9cd0d89d"), s); byte[] r = new byte[8]; new SecureRandom().nextBytes(r); return "SHA-1 right, secure random " + (new BigInteger(1, r).signum() != 0); } }.go();
        new T("locale data") { Object run() {
            StringBuffer b = new StringBuffer(); Date d = new Date(0x100000000L * 200); Locale[] l = { Locale.US, Locale.GERMANY, Locale.FRANCE, Locale.JAPAN, new Locale("tr", "TR"), new Locale("ru", "RU") };
            for (int i = 0; i < l.length; i++) { DateFormat f = DateFormat.getDateInstance(DateFormat.LONG, l[i]); f.setTimeZone(TimeZone.getTimeZone("GMT")); b.append(l[i]).append(' ').append(f.format(d)).append(" | ").append(NumberFormat.getInstance(l[i]).format(1234567.891)).append("; "); } return b; } }.go();
        new T("text order") { Object run() { String[] w = { "zebra", "\u00e4pfel", "Apfel", "\u00c4rger", "zoo", "bar" }; Collator c = Collator.getInstance(Locale.GERMANY); for (int i = 0; i < w.length; i++) for (int j = i + 1; j < w.length; j++) if (c.compare(w[i], w[j]) > 0) { String t = w[i]; w[i] = w[j]; w[j] = t; } String s = ""; for (int i = 0; i < w.length; i++) s += w[i] + " "; need(s.startsWith("Apfel") && s.endsWith("zoo "), s); return s; } }.go();
        new T("this computer") { Object run() throws Exception { InetAddress a = InetAddress.getLocalHost(); return a + ", " + InetAddress.getByName("127.0.0.1").getHostName(); } }.go();
        new T("socket") { Object run() throws Exception {
            final ServerSocket s = new ServerSocket(0); final long[] sum = new long[1]; Thread t = new Thread() { public void run() { try { Socket c = new Socket("127.0.0.1", s.getLocalPort()); OutputStream o = c.getOutputStream(); byte[] b = new byte[8192]; Random r = new Random(3); for (int i = 0; i < 128; i++) { r.nextBytes(b); for (int k = 0; k < b.length; k++) sum[0] += b[k]; o.write(b); } o.close(); c.close(); } catch (IOException e) { say("client: " + e); } } }; t.start();
            Socket c = s.accept(); InputStream in = c.getInputStream(); byte[] b = new byte[10000]; int n, all = 0; long q = 0; while ((n = in.read(b)) > 0) { all += n; for (int k = 0; k < n; k++) q += b[k]; } t.join(); c.close(); s.close(); need(all == 1048576 && q == sum[0], all + " bytes"); return "1 MB through the loopback, sums equal"; } }.go();
        new T("socket time-out") { Object run() throws Exception { ServerSocket s = new ServerSocket(0); s.setSoTimeout(300); long t = System.currentTimeMillis(); try { s.accept(); } catch (InterruptedIOException e) { s.close(); return "after " + (System.currentTimeMillis() - t) + " ms: " + e.getMessage(); } throw new RuntimeException("no time-out"); } }.go();
        new T("connection refused") { Object run() throws Exception { ServerSocket s = new ServerSocket(0); int p = s.getLocalPort(); s.close(); try { new Socket("127.0.0.1", p); } catch (ConnectException e) { return e.getMessage(); } throw new RuntimeException("connected"); } }.go();
        new T("datagrams") { Object run() throws Exception { DatagramSocket a = new DatagramSocket(), b = new DatagramSocket(); byte[] m = "datagram".getBytes(); a.send(new DatagramPacket(m, m.length, InetAddress.getByName("127.0.0.1"), b.getLocalPort())); DatagramPacket p = new DatagramPacket(new byte[100], 100); b.setSoTimeout(3000); b.receive(p); String s = new String(p.getData(), 0, p.getLength()); a.close(); b.close(); need(s.equals("datagram"), s); return s + " from " + p.getAddress().getHostAddress(); } }.go();
        new T("child process") { Object run() throws Exception { Process p = Runtime.getRuntime().exec("cmd /c echo child of java"); String s = readAll(p.getInputStream()); int c = p.waitFor(); need(c == 0 && s.equals("child of java"), s + " " + c); return s + ", exit code " + c; } }.go();
        new T("child: exit code") { Object run() throws Exception { Process p = Runtime.getRuntime().exec(new String[] { System.getProperty("java.home") + File.separator + "bin" + File.separator + "java", "-classpath", System.getProperty("java.class.path"), "JCON1", "-exit" }); int c = p.waitFor(); need(c == 7, "exit code " + c); return "this program again, exit code " + c; } }.go();
        new T("child: input") { Object run() throws Exception { Process p = Runtime.getRuntime().exec("sort"); OutputStream o = p.getOutputStream(); o.write("pear\r\napple\r\nmango\r\n".getBytes()); o.close(); String s = readAll(p.getInputStream()).replace('\r', ' ').replace('\n', ' '); p.waitFor(); need(s.startsWith("apple") && s.endsWith("pear"), s); return s; } }.go();
        new T("child: environment") { Object run() throws Exception { Process p = Runtime.getRuntime().exec(new String[] { "cmd", "/c", "echo %REXTEST%" }, env()); String s = readAll(p.getInputStream()); p.waitFor(); need(s.equals("value 42"), s); return s; } }.go();
        new T("child: destroy") { Object run() throws Exception { Process p = Runtime.getRuntime().exec("cmd /c pause"); Thread.sleep(300); p.destroy(); int c = p.waitFor(); return "ended with " + c; } }.go();
        new T("no such program") { Object run() throws Exception { try { Runtime.getRuntime().exec("nosuchprogram.exe"); } catch (IOException e) { return e.getMessage(); } throw new RuntimeException("started"); } }.go();
        new File(dir, "x").delete(); dir.delete();
        say(ok + " ok, " + bad + " failed");
        if (log != null) log.close();
        System.exit(bad);
    }
    static String[] env() throws Exception { /* the environment of this process, from a child, and one more */
        Process p = Runtime.getRuntime().exec("cmd /c set"); BufferedReader r = new BufferedReader(new InputStreamReader(p.getInputStream())); Vector v = new Vector(); String s; while ((s = r.readLine()) != null) if (s.indexOf('=') > 0) v.addElement(s); v.addElement("REXTEST=value 42"); String[] a = new String[v.size()]; v.copyInto(a); return a; }
    static String tmp() { String t = System.getProperty("java.io.tmpdir"); return t == null ? "." : t; }
}
