package ft;
import java.lang.reflect.*;
public class FT {
    static volatile int junk; static volatile boolean end;
    public static void main(String[] a) throws Exception {
        final int gc = a.length > 1 ? Integer.parseInt(a[1]) : 0; int n = Integer.parseInt(a[0]), bad = 0;
        Field u = Class.forName("sun.misc.Unsafe").getDeclaredField("theUnsafe"); u.setAccessible(true);
        sun.misc.Unsafe U = (sun.misc.Unsafe) u.get(null);
        Class k = Class.forName("dni"); Field c = k.getDeclaredField("c"); Method m = k.getDeclaredMethod("a");
        if (gc > 0) { Thread t = new Thread() { public void run() { while (!end) { byte[] b = new byte[50000]; junk += b.length; if (gc > 1) System.gc(); try { sleep(5); } catch (InterruptedException e) { } } } }; t.setDaemon(true); t.start(); }
        for (int i = 0; i < n; i++) {
            Object o = U.allocateInstance(k); byte[] s = new byte[65536]; for (int j = 0; j < 65536; j++) s[j] = (byte) (j * 7 + i);
            U.putObject(o, U.objectFieldOffset(c), s);
            long t0 = System.currentTimeMillis();
            try { java.util.Collection r = (java.util.Collection) m.invoke(o); System.out.println(i + ": " + r.size() + " in " + (System.currentTimeMillis() - t0) + " ms"); }
            catch (InvocationTargetException e) { bad++; System.out.println(i + ": " + e.getCause()); e.getCause().printStackTrace(System.out); }
        }
        end = true; System.out.println(bad + " bad of " + n);
    }
}
