import java.awt.*; import java.awt.event.*; import java.io.*;
/* KeyT - logs AWT key events with times; "busy": a thread computes and the event thread sleeps 300 ms per event now and then */
public class KeyT extends Frame {
    static PrintStream o; static long t0 = System.currentTimeMillis(); static volatile double z; static int d, u, c;
    static void log(String s) { o.println((System.currentTimeMillis() - t0) + " " + s); o.flush(); }
    KeyT() { super("KeyT"); setBounds(40, 40, 400, 200); TextArea a = new TextArea(); add(a);
        a.addKeyListener(new KeyAdapter() {
            public void keyPressed(KeyEvent e) { d++; log("down " + e.getKeyCode() + " when " + (e.getWhen() - t0)); if (e.getKeyCode() == 27) { log("total " + d + " " + u + " " + c); System.exit(0); } }
            public void keyReleased(KeyEvent e) { u++; log("up " + e.getKeyCode()); }
            public void keyTyped(KeyEvent e) { c++; log("char " + (int) e.getKeyChar()); } });
        setVisible(true); a.requestFocus(); }
    public static void main(String[] g) throws Exception {
        o = new PrintStream(new FileOutputStream("D:\\KEYT.TXT"), true); new KeyT();
        for (int i = 0; i < g.length; i++) { final int p = Integer.parseInt(g[i]); Thread t = new Thread() { public void run() { double x = 1; while (true) { for (int k = 0; k < 1000000; k++) x = Math.sin(x) + 1.1; z = x; } } }; t.setDaemon(true); t.setPriority(p); t.start(); }
    }
}
