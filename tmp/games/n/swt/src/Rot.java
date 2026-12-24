import org.eclipse.swt.*;
import org.eclipse.swt.graphics.*;
import org.eclipse.swt.widgets.*;
/** Eclipse's way to turn a picture by 90 degrees (ImageBasedFrame): is the colour that stands for "nothing" still itself afterwards? */
public class Rot {
    static void dump(String w, ImageData d) { StringBuilder b = new StringBuilder(w + " " + d.width + "x" + d.height + " depth " + d.depth + ":"); for (int y = 0; y < 3; y++) { for (int x = 0; x < 8; x++) b.append(' ').append(Integer.toHexString(d.getPixel(x, y))); b.append(" /"); } System.out.println(b); }
    public static void main(String[] a) {
        Display d = new Display();
        ImageData s = new ImageData(11, 26, 24, new PaletteData(0xFF0000, 0xFF00, 0xFF)); s.alphaData = new byte[11 * 26];
        for (int y = 0; y < 26; y++) for (int x = 0; x < 11; x++) { boolean in = x > 0 && y > 0 && x < 9 && y < 24; s.setPixel(x, y, in ? 0xA0A0A0 : 0xF0F0F0); s.setAlpha(x, y, in ? 255 : 0); }
        Image src = new Image(d, s); dump("source", src.getImageData());
        for (int k = 0; k < 3; k++) {
            Image r = new Image(d, new ImageData(26, 11, 32, new PaletteData(0xFF0000, 0xFF00, 0xFF))); GC g = new GC(r); RGB rgb = new RGB(0x7d, 0, 0); g.setBackground(new Color(d, rgb)); g.fillRectangle(r.getBounds());
            if (k == 0) { g.dispose(); dump("filled", r.getImageData()); continue; }
            if (k == 1) g.setAdvanced(true);
            if (k == 2) { Transform t = new Transform(d); t.translate(26, 0); t.rotate(90); g.setTransform(t); }
            g.drawImage(src, 0, 0); g.dispose(); dump(k == 1 ? "GDI+" : "turned", r.getImageData());
        }
        System.out.println("end"); System.out.flush();
    }
}
