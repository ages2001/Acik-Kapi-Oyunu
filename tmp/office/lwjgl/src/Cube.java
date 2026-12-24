import org.lwjgl.BufferUtils;
import org.lwjgl.Sys;
import org.lwjgl.input.Keyboard;
import org.lwjgl.input.Mouse;
import org.lwjgl.opengl.Display;
import org.lwjgl.opengl.DisplayMode;
import org.lwjgl.opengl.GL11;
import java.nio.ByteBuffer;
import java.nio.FloatBuffer;

/* Cube [WIDTH HEIGHT [SECONDS]] : LWJGL 2 (what Minecraft 1.8 draws with) - a textured, lit cube over a chessboard.
 * Arrow keys and the mouse with a button down turn it, Esc ends.  Prints what OpenGL it got, input events and frames a second. */
public class Cube {
    static int tex(int kind) {
        int n = 64, id = GL11.glGenTextures(); ByteBuffer b = BufferUtils.createByteBuffer(n * n * 4);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            boolean on = ((x >> 3) + (y >> 3) & 1) != 0; int edge = x < 2 || y < 2 || x > n - 3 || y > n - 3 ? 1 : 0;
            if (kind == 0) b.put((byte) (edge == 1 ? 90 : on ? 150 : 120)).put((byte) (edge == 1 ? 60 : on ? 100 : 80)).put((byte) (edge == 1 ? 30 : on ? 60 : 45)).put((byte) 255);
            else b.put((byte) (on ? 230 : 60)).put((byte) (on ? 230 : 130)).put((byte) (on ? 230 : 70)).put((byte) 255);
        }
        b.flip();
        GL11.glBindTexture(GL11.GL_TEXTURE_2D, id);
        GL11.glTexParameteri(GL11.GL_TEXTURE_2D, GL11.GL_TEXTURE_MIN_FILTER, GL11.GL_NEAREST);
        GL11.glTexParameteri(GL11.GL_TEXTURE_2D, GL11.GL_TEXTURE_MAG_FILTER, GL11.GL_NEAREST);
        GL11.glTexImage2D(GL11.GL_TEXTURE_2D, 0, GL11.GL_RGBA, n, n, 0, GL11.GL_RGBA, GL11.GL_UNSIGNED_BYTE, b);
        return id;
    }
    static FloatBuffer f4(float a, float b, float c, float d) { FloatBuffer f = BufferUtils.createFloatBuffer(4); f.put(a).put(b).put(c).put(d).flip(); return f; }
    static void face(float nx, float ny, float nz, float[] v) {
        GL11.glNormal3f(nx, ny, nz);
        for (int i = 0; i < 4; i++) { GL11.glTexCoord2f(i == 1 || i == 2 ? 1 : 0, i > 1 ? 1 : 0); GL11.glVertex3f(v[i * 3], v[i * 3 + 1], v[i * 3 + 2]); }
    }
    public static void main(String[] a) throws Exception {
        int w = a.length > 1 ? Integer.parseInt(a[0]) : 400, h = a.length > 1 ? Integer.parseInt(a[1]) : 300; long end = a.length > 2 ? System.currentTimeMillis() + 1000L * Integer.parseInt(a[2]) : Long.MAX_VALUE;
        System.out.println("LWJGL " + Sys.getVersion() + ", Java " + System.getProperty("java.version") + ", " + System.getProperty("os.name") + " " + System.getProperty("os.version"));
        System.out.println("desktop " + Display.getDesktopDisplayMode());
        Display.setDisplayMode(new DisplayMode(w, h)); Display.setTitle("LWJGL cube"); Display.create();
        System.out.println(GL11.glGetString(GL11.GL_VENDOR) + " / " + GL11.glGetString(GL11.GL_RENDERER) + " / " + GL11.glGetString(GL11.GL_VERSION));
        int brick = tex(0), board = tex(1); float ax = 25, ay = 30; int frames = 0; long t0 = System.currentTimeMillis();
        GL11.glMatrixMode(GL11.GL_PROJECTION); GL11.glLoadIdentity(); GL11.glFrustum(-0.1 * w / h, 0.1 * w / h, -0.1, 0.1, 0.2, 50);
        GL11.glMatrixMode(GL11.GL_MODELVIEW); GL11.glEnable(GL11.GL_DEPTH_TEST); GL11.glEnable(GL11.GL_TEXTURE_2D); GL11.glEnable(GL11.GL_CULL_FACE);
        GL11.glEnable(GL11.GL_LIGHT0); GL11.glLight(GL11.GL_LIGHT0, GL11.GL_POSITION, f4(2, 4, 3, 0)); GL11.glLight(GL11.GL_LIGHT0, GL11.GL_DIFFUSE, f4(1, 1, 1, 1)); GL11.glLightModel(GL11.GL_LIGHT_MODEL_AMBIENT, f4(0.35f, 0.35f, 0.35f, 1));
        GL11.glClearColor(0.5f, 0.7f, 1, 1);
        while (!Display.isCloseRequested() && System.currentTimeMillis() < end) {
            while (Keyboard.next()) if (Keyboard.getEventKeyState()) { System.out.println("key " + Keyboard.getKeyName(Keyboard.getEventKey())); if (Keyboard.getEventKey() == Keyboard.KEY_ESCAPE) end = 0; }
            while (Mouse.next()) { if (Mouse.getEventButton() >= 0) System.out.println("mouse button " + Mouse.getEventButton() + (Mouse.getEventButtonState() ? " down" : " up") + " at " + Mouse.getEventX() + "," + Mouse.getEventY()); if (Mouse.isButtonDown(0)) { ay += Mouse.getEventDX(); ax -= Mouse.getEventDY(); } }
            if (Keyboard.isKeyDown(Keyboard.KEY_LEFT)) ay -= 3; if (Keyboard.isKeyDown(Keyboard.KEY_RIGHT)) ay += 3; if (Keyboard.isKeyDown(Keyboard.KEY_UP)) ax -= 3; if (Keyboard.isKeyDown(Keyboard.KEY_DOWN)) ax += 3;
            ay += 1;
            GL11.glClear(GL11.GL_COLOR_BUFFER_BIT | GL11.GL_DEPTH_BUFFER_BIT); GL11.glLoadIdentity(); GL11.glTranslatef(0, -0.2f, -6); GL11.glRotatef(20, 1, 0, 0);
            GL11.glDisable(GL11.GL_LIGHTING); GL11.glBindTexture(GL11.GL_TEXTURE_2D, board); GL11.glColor3f(1, 1, 1);
            GL11.glBegin(GL11.GL_QUADS); GL11.glTexCoord2f(0, 0); GL11.glVertex3f(-6, -1.6f, 4); GL11.glTexCoord2f(2, 0); GL11.glVertex3f(6, -1.6f, 4); GL11.glTexCoord2f(2, 2); GL11.glVertex3f(6, -1.6f, -8); GL11.glTexCoord2f(0, 2); GL11.glVertex3f(-6, -1.6f, -8); GL11.glEnd();
            GL11.glEnable(GL11.GL_LIGHTING); GL11.glRotatef(ax, 1, 0, 0); GL11.glRotatef(ay, 0, 1, 0); GL11.glBindTexture(GL11.GL_TEXTURE_2D, brick);
            GL11.glBegin(GL11.GL_QUADS);
            face(0, 0, 1, new float[] { -1, -1, 1, 1, -1, 1, 1, 1, 1, -1, 1, 1 }); face(0, 0, -1, new float[] { 1, -1, -1, -1, -1, -1, -1, 1, -1, 1, 1, -1 });
            face(1, 0, 0, new float[] { 1, -1, 1, 1, -1, -1, 1, 1, -1, 1, 1, 1 }); face(-1, 0, 0, new float[] { -1, -1, -1, -1, -1, 1, -1, 1, 1, -1, 1, -1 });
            face(0, 1, 0, new float[] { -1, 1, 1, 1, 1, 1, 1, 1, -1, -1, 1, -1 }); face(0, -1, 0, new float[] { -1, -1, -1, 1, -1, -1, 1, -1, 1, -1, -1, 1 });
            GL11.glEnd();
            Display.update(); frames++;
            long t = System.currentTimeMillis();
            if (t - t0 >= 5000) { System.out.println(frames * 1000.0 / (t - t0) + " frames/s, GL error " + GL11.glGetError()); frames = 0; t0 = t; }
        }
        Display.destroy(); System.out.println("end");
    }
}
