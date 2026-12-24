package st;
import java.util.*;
/** Objects, maps and iterators with a garbage collector under pressure: nothing may turn into null.  ST SECONDS THREADS [FLOAT] */
public class ST {
    static volatile boolean end; static volatile int rounds, bad;
    static final class N { N next; final int v; final Object[] a; N(int v, N n) { this.v = v; next = n; a = new Object[v & 7]; for (int i = 0; i < a.length; i++) a[i] = Integer.valueOf(v + i); } }
    static Iterator<Map.Entry<Integer, Map<Integer, String>>> rows; static Map.Entry<Integer, Map<Integer, String>> row; static Iterator<Map.Entry<Integer, String>> col;
    static class Cells { Iterator<Map.Entry<Integer, Map<Integer, String>>> r; Map.Entry<Integer, Map<Integer, String>> e; Iterator<Map.Entry<Integer, String>> c; Cells(Map<Integer, Map<Integer, String>> m) { r = m.entrySet().iterator(); c = new HashMap<Integer, String>().entrySet().iterator(); }
        boolean hasNext() { return r.hasNext() || c.hasNext(); } Object[] next() { if (!c.hasNext()) { e = r.next(); c = e.getValue().entrySet().iterator(); } Map.Entry<Integer, String> q = c.next(); return new Object[] { e.getKey(), q.getKey(), q.getValue() }; } }
    static void turn(Random r, byte[] sizes, double[] d) {
        N l = null; int s = r.nextInt(), n = 2000; long sum = 0, want = 0;
        for (int i = 0; i < n; i++) { l = new N(s + i, l); want += s + i; }
        for (N q = l; q != null; q = q.next) { sum += q.v; for (int i = 0; i < q.a.length; i++) if (((Integer) q.a[i]).intValue() != q.v + i) throw new IllegalStateException("array"); }
        if (sum != want) throw new IllegalStateException("list " + sum + " " + want);
        Map<Integer, Map<Integer, String>> m = new LinkedHashMap<Integer, Map<Integer, String>>();
        for (int i = 0; i < 40; i++) { Map<Integer, String> q = new HashMap<Integer, String>(); for (int j = 0; j < 20; j++) q.put(j * 31 + i, "v" + (i * j)); m.put(i, q); }
        int k = 0; for (Cells c = new Cells(m); c.hasNext(); k++) { Object[] o = c.next(); if (!o[2].toString().startsWith("v")) throw new IllegalStateException("cell"); } if (k != 800) throw new IllegalStateException("cells " + k);
        int c = 0; for (int i = 0; i < 65535; i++) if (sizes[i] != 0) c++; if (c != 65279 && c != 65280) throw new IllegalStateException("bytes " + c);
        double x = d[0]; for (int i = 1; i < 2000; i++) { x = x * 0.5 + d[i]; } if (x != d[2000]) throw new IllegalStateException("double " + x + " " + d[2000]);
        byte[] t = sizes.clone(); if (!Arrays.equals(t, sizes)) throw new IllegalStateException("clone");
    }
    public static void main(String[] a) throws Exception {
        final long t0 = System.currentTimeMillis(), until = t0 + Integer.parseInt(a[0]) * 1000L; Thread[] t = new Thread[Integer.parseInt(a[1])];
        for (int i = 0; i < t.length; i++) { final int no = i; (t[i] = new Thread() { public void run() {
            Random r = new Random(no); byte[] s = new byte[65536]; for (int j = 0; j < s.length; j++) s[j] = (byte) (j * 7 + no); double[] d = new double[2001]; double x = 0; for (int j = 0; j < 2000; j++) { d[j] = r.nextDouble(); x = j == 0 ? d[0] : x * 0.5 + d[j]; } d[2000] = x;
            int n = 0; while (System.currentTimeMillis() < until) { try { turn(r, s, d); } catch (Throwable e) { synchronized (ST.class) { bad++; System.out.println((System.currentTimeMillis() - t0) + " ms, thread " + no + ", turn " + n + ": " + e); StackTraceElement[] q = e.getStackTrace(); for (int j = 0; j < q.length && j < 4; j++) System.out.println("    " + q[j]); System.out.flush(); } if (bad > 50) return; } n++; synchronized (ST.class) { rounds++; } } } }).start(); }
        for (Thread q : t) q.join(); System.out.println(rounds + " turns, " + bad + " bad"); System.out.flush();
    }
}
