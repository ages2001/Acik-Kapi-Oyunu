import java.security.*; import java.util.*;
public class SR {
    public static void main(String[] a) throws Exception {
        final long t0 = System.currentTimeMillis(); final Thread me = Thread.currentThread();
        Thread t = new Thread() { public void run() { String last = ""; for (;;) { try { Thread.sleep(1000); } catch (Exception e) {} StringBuffer b = new StringBuffer(); StackTraceElement[] s = me.getStackTrace(); for (int i = 0; i < s.length && i < 7; i++) b.append("   " + s[i].toString() + "\n"); if (!b.toString().equals(last)) { last = b.toString(); System.out.println((System.currentTimeMillis() - t0) + " ms\n" + last); } } } };
        t.setDaemon(true); t.start();
        SecureRandom r = new SecureRandom(); System.out.println(r.getAlgorithm() + " " + r.getProvider() + " made after " + (System.currentTimeMillis() - t0)); byte[] b = new byte[16]; r.nextBytes(b); System.out.println("first bytes after " + (System.currentTimeMillis() - t0) + " ms"); r = new SecureRandom(); r.nextBytes(b); System.out.println("second one after " + (System.currentTimeMillis() - t0) + " ms");
        java.nio.channels.Pipe p = java.nio.channels.Pipe.open(); System.out.println("pipe after " + (System.currentTimeMillis() - t0) + " ms");
    }
}
