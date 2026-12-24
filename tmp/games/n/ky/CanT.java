import java.io.*;
/* CanT - how long file names take (test tool of the games worker) */
public class CanT {
    public static void main(String[] a) throws Exception {
        PrintStream o = new PrintStream(new FileOutputStream("D:\\CANT.TXT"), true); String p = "C:\\REXDATA\\MYDOCS\\NetBeansProjects\\JavaApplication1\\nbproject\\project.xml"; if (a.length > 0) p = a[0];
        for (int r = 0; r < 3; r++) {
            long t = System.nanoTime(); String c = ""; for (int i = 0; i < 20; i++) c = new File(p.toUpperCase().replace(".XML", i + ".XML").replace(i + ".XML", ".XML")).getCanonicalPath(); long u = System.nanoTime(); o.println("canonical " + (u - t) / 20000 + " us each: " + c);
            t = System.nanoTime(); boolean e = false; for (int i = 0; i < 50; i++) e = new File(p).exists(); u = System.nanoTime(); o.println("exists " + (u - t) / 50000 + " us each: " + e);
            t = System.nanoTime(); int n = 0; for (int i = 0; i < 10; i++) n = new File(p).getParentFile().list().length; u = System.nanoTime(); o.println("list " + (u - t) / 10000 + " us each: " + n);
            t = System.nanoTime(); n = 0; for (int i = 0; i < 10; i++) { FileInputStream f = new FileInputStream(p); n = f.read(); f.close(); } u = System.nanoTime(); o.println("open+read " + (u - t) / 10000 + " us each: " + n);
        }
        long t = System.nanoTime(); int n = new File("D:\\NB\\ide\\modules").list().length; o.println("list of a large folder " + (System.nanoTime() - t) / 1000 + " us: " + n); o.println("end"); o.close();
    }
}
