import java.awt.*;
import java.awt.datatransfer.*;
import java.awt.event.*;
import java.awt.image.*;

/**
 * JWIN1 - a window with the system's own controls (AWT, class file level 1.1, Java 1.1.8 to 21).
 * by the Retro Driver Consortium (initial development: ages2001) - RetroExtender test program, GPL-2.0
 *
 * java JWIN1 : the window; its File menu has the file dialogs, the clipboard, printing, a dialog and the fonts
 */
public class JWIN1 extends Frame implements ActionListener, ItemListener, AdjustmentListener {
    TextArea text = new TextArea("text area\nsecond line \u00e4\u00f6\u00fc \u00df \u20ac\nthird line", 5, 24);
    Label state = new Label("state"); PopupMenu pop = new PopupMenu("popup");
    static class Pic extends Canvas {
        Image im; public Dimension getPreferredSize() { return new Dimension(250, 130); }
        public void paint(Graphics g) {
            g.setColor(Color.yellow); g.fillRect(0, 0, getSize().width, getSize().height); g.setColor(Color.blue); g.drawLine(0, 0, getSize().width - 1, getSize().height - 1); g.drawRect(5, 5, 60, 40);
            g.setColor(Color.red); g.fillOval(15, 12, 40, 26); g.setColor(new Color(0, 128, 0)); g.drawArc(80, 5, 50, 40, 30, 200); g.fillPolygon(new int[] { 140, 170, 155 }, new int[] { 45, 45, 8 }, 3); g.setColor(Color.black);
            String[] f = { "Serif", "SansSerif", "Monospaced", "Dialog" }; for (int i = 0; i < 4; i++) { g.setFont(new Font(f[i], i == 1 ? Font.BOLD : i == 0 ? Font.ITALIC : Font.PLAIN, 14)); g.drawString(f[i] + " \u00c4\u011f", 8, 62 + 17 * i); }
            if (im == null) { int w = 64, h = 64; int[] p = new int[w * h]; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p[y * w + x] = 0xff000000 | x * 4 << 16 | y * 4 << 8 | 128; im = createImage(new MemoryImageSource(w, h, p, 0, w)); }
            g.drawImage(im, 175, 5, this); g.drawImage(im, 120, 75, 60, 50, this); g.setXORMode(Color.white); g.fillRect(190, 60, 50, 50); g.setPaintMode();
        }
    }
    MenuItem item(Menu m, String s) { MenuItem i = new MenuItem(s); i.addActionListener(this); m.add(i); return i; }
    JWIN1() {
        super("AWT controls on " + System.getProperty("os.name") + " " + System.getProperty("os.version") + ", Java " + System.getProperty("java.version"));
        MenuBar mb = new MenuBar(); Menu m = new Menu("File"); MenuItem o = item(m, "Open..."); o.setShortcut(new MenuShortcut('O')); item(m, "Save as..."); item(m, "Copy text"); item(m, "Paste"); item(m, "Print..."); item(m, "Dialog..."); item(m, "Fonts"); CheckboxMenuItem c = new CheckboxMenuItem("Checked", true); c.addItemListener(this); m.add(c); m.addSeparator(); item(m, "Exit"); mb.add(m);
        Menu e = new Menu("Edit"); item(e, "One"); MenuItem d = item(e, "Disabled"); d.setEnabled(false); Menu s = new Menu("More"); item(s, "Sub one"); item(s, "Sub two"); e.add(s); mb.add(e); Menu h = new Menu("Help"); item(h, "About"); mb.setHelpMenu(h); setMenuBar(mb);
        setLayout(new BorderLayout(4, 4)); setBackground(SystemColor.control); Panel p = new Panel(new GridLayout(0, 1, 3, 3)); Button b = new Button("Button"); b.addActionListener(this); p.add(b); Button b2 = new Button("Disabled"); b2.setEnabled(false); p.add(b2);
        TextField t = new TextField("text field"); t.addActionListener(this); p.add(t); TextField pw = new TextField("secret"); pw.setEchoChar('*'); p.add(pw); Checkbox k = new Checkbox("check box", true); k.addItemListener(this); p.add(k); CheckboxGroup g = new CheckboxGroup(); Checkbox r1 = new Checkbox("radio one", g, true), r2 = new Checkbox("radio two", g, false); r1.addItemListener(this); r2.addItemListener(this); p.add(r1); p.add(r2);
        Choice ch = new Choice(); ch.addItem("choice"); ch.addItem("second"); ch.addItem("third \u00e9"); ch.addItemListener(this); p.add(ch); Scrollbar sb = new Scrollbar(Scrollbar.HORIZONTAL, 30, 10, 0, 110); sb.addAdjustmentListener(this); p.add(sb); add(p, "West");
        List l = new List(6, false); for (int i = 0; i < 14; i++) l.addItem("list item " + i); l.select(2); l.addItemListener(this); add(l, "East"); Panel q = new Panel(new BorderLayout(3, 3)); q.add(text, "Center"); q.add(new Pic(), "South"); add(q, "Center"); add(state, "South");
        MenuItem a1 = new MenuItem("Popup one"), a2 = new MenuItem("Popup two"); a1.addActionListener(this); a2.addActionListener(this); pop.add(a1); pop.add(a2); state.add(pop); state.addMouseListener(new MouseAdapter() { public void mousePressed(MouseEvent x) { chk(x); } public void mouseReleased(MouseEvent x) { chk(x); } void chk(MouseEvent x) { if (x.isPopupTrigger()) pop.show(state, x.getX(), x.getY() - 40); } });
        addWindowListener(new WindowAdapter() { public void windowClosing(WindowEvent x) { System.exit(0); } });
    }
    public void itemStateChanged(ItemEvent e) { state.setText("item: " + e.getItem() + (e.getStateChange() == ItemEvent.SELECTED ? " on" : " off")); }
    public void adjustmentValueChanged(AdjustmentEvent e) { state.setText("scroll bar: " + e.getValue()); }
    public void actionPerformed(ActionEvent e) {
        String c = e.getActionCommand(); state.setText("action: " + c);
        if (c.equals("Exit")) System.exit(0);
        try {
            if (c.equals("Open...") || c.equals("Save as...")) { FileDialog d = new FileDialog(this, c.equals("Open...") ? "Choose a file" : "Save it", c.equals("Open...") ? FileDialog.LOAD : FileDialog.SAVE); d.setVisible(true); state.setText("file: " + d.getDirectory() + " " + d.getFile()); }
            if (c.equals("Copy text")) { StringSelection s = new StringSelection(text.getText()); getToolkit().getSystemClipboard().setContents(s, s); }
            if (c.equals("Paste")) { Transferable t = getToolkit().getSystemClipboard().getContents(this); state.setText("pasted: " + (t == null ? "nothing" : ((String) t.getTransferData(DataFlavor.stringFlavor)).replace('\n', '|').replace('\r', ' '))); }
            if (c.equals("Print...")) { PrintJob j = getToolkit().getPrintJob(this, "RetroExtender test", null); if (j == null) state.setText("printing: cancelled"); else { Graphics g = j.getGraphics(); if (g != null) { g.setFont(new Font("Serif", Font.PLAIN, 24)); g.drawString("Printed by Java", 60, 80); g.dispose(); } j.end(); state.setText("printing: page " + j.getPageDimension() + " " + j.getPageResolution() + " dpi"); } }
            if (c.equals("Fonts")) { String[] f = getToolkit().getFontList(); text.setText(f.length + " fonts\n"); for (int i = 0; i < f.length; i++) text.append(f[i] + "\n"); }
            if (c.equals("Dialog...") || c.equals("About")) { final Dialog d = new Dialog(this, "A dialog", true); d.setLayout(new FlowLayout()); d.add(new Label("A modal dialog of AWT")); Button b = new Button("OK"); b.addActionListener(new ActionListener() { public void actionPerformed(ActionEvent x) { d.setVisible(false); d.dispose(); } }); d.add(b); d.pack(); d.setLocation(getLocation().x + 100, getLocation().y + 100); d.setVisible(true); state.setText("dialog closed"); }
        } catch (Exception x) { state.setText(x.toString()); x.printStackTrace(); }
    }
    public static void main(String[] a) { JWIN1 w = new JWIN1(); w.pack(); w.setLocation(5, 5); w.setVisible(true); System.out.println("shown " + w.getSize()); }
}
