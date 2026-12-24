import org.eclipse.swt.*;
import org.eclipse.swt.graphics.*;
import org.eclipse.swt.layout.*;
import org.eclipse.swt.widgets.*;
import org.eclipse.swt.custom.*;
/** Does the system font of a running program stay what it is while another one starts and ends? */
public class SwtF {
    static long h(Font f) throws Exception { java.lang.reflect.Field k = Font.class.getField("handle"); return k.getInt(f) & 0xFFFFFFFFL; }
    static void say(String w, Display d, Font mine) throws Exception {
        GC g = new GC(d); g.setFont(d.getSystemFont()); FontMetrics m = g.getFontMetrics(); Point a = g.textExtent("Description"), s = g.stringExtent("Description"); g.setFont(mine); Point b = g.textExtent("Description"); g.dispose();
        System.out.println(w + ": system font " + Long.toHexString(h(d.getSystemFont())) + " " + d.getSystemFont().getFontData()[0] + " height " + m.getHeight() + " text " + a + " string " + s + ", own font " + Long.toHexString(h(mine)) + " " + b); System.out.flush();
    }
    public static void main(String[] a) throws Exception {
        final Display d = new Display(); final Shell s = new Shell(d, SWT.SHELL_TRIM); s.setText("Fonts"); s.setLayout(new GridLayout(1, false));
        final CLabel c = new CLabel(s, SWT.NONE); c.setText("CLabel: Description and more"); final Label l = new Label(s, SWT.NONE); l.setText("Label: Description and more");
        final Canvas v = new Canvas(s, SWT.BORDER); v.setLayoutData(new GridData(300, 60)); v.addPaintListener(new org.eclipse.swt.events.PaintListener() { public void paintControl(org.eclipse.swt.events.PaintEvent e) { e.gc.drawText("drawText: Description", 5, 5); e.gc.drawString("drawString: Description", 5, 22); TextLayout t = new TextLayout(d); t.setText("TextLayout: Description"); t.draw(e.gc, 5, 40); t.dispose(); } });
        Listener k = new Listener() { public void handleEvent(Event e) { System.out.println("event " + e.type + " (39 = settings changed)"); System.out.flush(); } }; d.addListener(SWT.Settings, k);
        final Font mine = new Font(d, d.getSystemFont().getFontData()[0]);
        s.setBounds(0, 60, 360, 200); s.open(); say("start", d, mine); long t0 = System.currentTimeMillis(); int step = 0;
        while (!s.isDisposed() && System.currentTimeMillis() - t0 < 90000) {
            if (!d.readAndDispatch()) Thread.sleep(50);
            long t = System.currentTimeMillis() - t0;
            if (step == 0 && t > 5000) { step = 1; Process p = Runtime.getRuntime().exec(new String[] { System.getProperty("java.home") + "\\bin\\java.exe", "-version" }); int r = p.waitFor(); say("another ended " + r, d, mine); }
            if (step == 1 && t > 25000) { step = 2; s.redraw(0, 0, 400, 200, true); d.update(); say("drawn again", d, mine); }
            if (step == 2 && t > 40000) { step = 3; say("later", d, mine); System.out.println("done"); System.out.flush(); }
        }
        d.dispose();
    }
}
