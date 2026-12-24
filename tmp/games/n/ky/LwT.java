import org.lwjgl.opengl.*; import org.lwjgl.input.*; import java.io.*;
/* LwT MS - LWJGL 2: Display.update every MS milliseconds, prints the key events (test tool of the games worker) */
public class LwT {
    public static void main(String[] a) throws Exception {
        PrintStream o = new PrintStream(new FileOutputStream("D:\\LWT.TXT"), true); int ms = Integer.parseInt(a[0]), n = 0; boolean mc = a.length > 1;
        Display.setDisplayMode(new DisplayMode(320, 200)); Display.create(); Keyboard.enableRepeatEvents(false); long t0 = System.currentTimeMillis();
        if (mc) Mouse.setGrabbed(true);
        while (System.currentTimeMillis() - t0 < 60000 && !Display.isCloseRequested()) {
            GL11.glClearColor((n++ & 1), 0, 0, 1); GL11.glClear(GL11.GL_COLOR_BUFFER_BIT); Display.update();
            while (Keyboard.next()) { o.println((System.currentTimeMillis() - t0) + " key " + Keyboard.getEventKey() + " " + Keyboard.getEventKeyState() + " char " + (int) Keyboard.getEventCharacter() + " rep " + Keyboard.isRepeatEvent() + " active " + Display.isActive()); if (Keyboard.getEventKey() == 1) { o.println("end"); return; } }
            Thread.sleep(ms);
        }
        o.println("time over, " + n + " updates, active " + Display.isActive());
    }
}
