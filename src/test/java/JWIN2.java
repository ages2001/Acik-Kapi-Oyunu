import java.awt.*;
import java.awt.event.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import javax.swing.*;
import javax.swing.border.*;
import javax.swing.event.*;
import javax.swing.table.*;
import javax.swing.text.*;
import javax.swing.tree.*;

/**
 * JWIN2 - a Swing window with the usual controls and a Java 2D picture (Java 1.2 to 21).
 * by the Retro Driver Consortium (initial development: ages2001) - RetroExtender test program, GPL-2.0
 *
 * java JWIN2 [metal | windows | motif | nimbus | system] [tab number]
 */
public class JWIN2 {
    static JLabel state = new JLabel("state"); static JFrame f;
    static class Draw extends JComponent {
        BufferedImage im; Draw() { setPreferredSize(new Dimension(300, 230)); }
        protected void paintComponent(Graphics g0) {
            Graphics2D g = (Graphics2D) g0; int w = getWidth(), h = getHeight(); g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
            g.setPaint(new GradientPaint(0, 0, Color.white, w, h, new Color(80, 120, 220))); g.fillRect(0, 0, w, h); g.setColor(Color.red); g.setStroke(new BasicStroke(5)); g.draw(new Ellipse2D.Double(15, 12, 80, 60)); g.setColor(new Color(0, 160, 0, 128)); g.fill(new RoundRectangle2D.Double(60, 40, 110, 60, 20, 20));
            g.setStroke(new BasicStroke(3, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND, 1, new float[] { 8, 6 }, 0)); g.setColor(Color.magenta); g.draw(new CubicCurve2D.Double(10, 120, 90, 60, 150, 180, 240, 110)); g.setStroke(new BasicStroke(1));
            if (im == null) { im = new BufferedImage(60, 60, BufferedImage.TYPE_INT_ARGB); for (int y = 0; y < 60; y++) for (int x = 0; x < 60; x++) im.setRGB(x, y, (y * 4) << 24 | (x * 4) << 16 | 0x4080); }
            g.drawImage(im, 190, 15, this); AffineTransform t = g.getTransform(); g.rotate(0.4, 230, 130); g.drawImage(im, 200, 100, 80, 50, this); g.setTransform(t);
            g.setColor(Color.black); g.setFont(new Font("SansSerif", Font.BOLD, 16)); g.drawString("Java 2D text \u00c7\u011f\u015f", 12, 150); g.setFont(new Font("Serif", Font.ITALIC, 22)); g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON); g.drawString("smooth text \u00e4\u00f6\u00fc", 12, 178); g.setFont(new Font("Monospaced", Font.PLAIN, 12)); g.drawString("fixed width 0123456789", 12, 198);
        }
    }
    static JMenuItem item(JMenu m, String s, final Runnable r) { JMenuItem i = new JMenuItem(s); i.addActionListener(new ActionListener() { public void actionPerformed(ActionEvent e) { state.setText("menu: " + e.getActionCommand()); if (r != null) r.run(); } }); m.add(i); return i; }
    static void build() {
        f = new JFrame("Swing, " + UIManager.getLookAndFeel().getName() + ", Java " + System.getProperty("java.version")); JMenuBar mb = new JMenuBar(); JMenu m = new JMenu("File"); m.setMnemonic('F');
        item(m, "Open...", new Runnable() { public void run() { JFileChooser c = new JFileChooser(); int r = c.showOpenDialog(f); state.setText("chosen: " + r + " " + c.getSelectedFile()); } }).setAccelerator(KeyStroke.getKeyStroke(KeyEvent.VK_O, InputEvent.CTRL_MASK));
        item(m, "Colour...", new Runnable() { public void run() { state.setText("colour: " + JColorChooser.showDialog(f, "Choose a colour", Color.orange)); } });
        item(m, "Message...", new Runnable() { public void run() { JOptionPane.showMessageDialog(f, "A message box of Swing.\nSecond line.", "Message", JOptionPane.INFORMATION_MESSAGE); } });
        item(m, "Question...", new Runnable() { public void run() { state.setText("answer: " + JOptionPane.showConfirmDialog(f, "Do you see this?", "Question", JOptionPane.YES_NO_CANCEL_OPTION)); } });
        item(m, "Input...", new Runnable() { public void run() { state.setText("input: " + JOptionPane.showInputDialog(f, "Type something:")); } });
        JCheckBoxMenuItem cb = new JCheckBoxMenuItem("Checked", true); m.add(cb); JRadioButtonMenuItem rb = new JRadioButtonMenuItem("Radio", true); m.add(rb); m.addSeparator(); item(m, "Exit", new Runnable() { public void run() { System.exit(0); } }); mb.add(m);
        JMenu e = new JMenu("Edit"); e.setMnemonic('E'); item(e, "One", null); item(e, "Disabled", null).setEnabled(false); JMenu s = new JMenu("More"); item(s, "Sub one", null); item(s, "Sub two", null); e.add(s); mb.add(e); f.setJMenuBar(mb);
        JPanel l = new JPanel(new GridLayout(0, 1, 4, 4)); l.setBorder(new TitledBorder("Controls")); JButton b = new JButton("Button"); b.setMnemonic('B'); b.setToolTipText("the tool tip of the button"); b.addActionListener(new ActionListener() { public void actionPerformed(ActionEvent x) { state.setText("button pressed"); } }); l.add(b); JButton bd = new JButton("Disabled"); bd.setEnabled(false); l.add(bd);
        l.add(new JTextField("text field")); l.add(new JPasswordField("password")); l.add(new JCheckBox("check box", true)); JRadioButton r1 = new JRadioButton("radio one", true), r2 = new JRadioButton("radio two"); ButtonGroup g = new ButtonGroup(); g.add(r1); g.add(r2); JPanel rp = new JPanel(new GridLayout(1, 2)); rp.add(r1); rp.add(r2); l.add(rp);
        l.add(new JComboBox(new Object[] { "combo box", "second", "third" })); JSlider sl = new JSlider(0, 100, 30); sl.setMajorTickSpacing(25); sl.setPaintTicks(true); l.add(sl); final JProgressBar p = new JProgressBar(); p.setValue(30); p.setStringPainted(true); l.add(p); sl.addChangeListener(new ChangeListener() { public void stateChanged(ChangeEvent x) { p.setValue(((JSlider) x.getSource()).getValue()); } });
        DefaultMutableTreeNode r = new DefaultMutableTreeNode("tree"), k = new DefaultMutableTreeNode("branch"); r.add(new DefaultMutableTreeNode("leaf one")); r.add(k); k.add(new DefaultMutableTreeNode("leaf two")); k.add(new DefaultMutableTreeNode("leaf three")); JTree tr = new JTree(r); tr.expandRow(2);
        Object[][] d = new Object[30][3]; for (int i = 0; i < 30; i++) { d[i][0] = "row " + i; d[i][1] = new Integer(i * i); d[i][2] = new Boolean(i % 3 == 0); } JTable tb = new JTable(new DefaultTableModel(d, new Object[] { "Name", "Value", "Third" }) { public Class getColumnClass(int c) { return c == 2 ? Boolean.class : c == 1 ? Number.class : Object.class; } });
        JTextPane tp = new JTextPane(); try { SimpleAttributeSet bs = new SimpleAttributeSet(); StyleConstants.setBold(bs, true); StyleConstants.setForeground(bs, Color.red); StyledDocument sd = tp.getStyledDocument(); sd.insertString(0, "Styled text: ", null); sd.insertString(sd.getLength(), "bold and red", bs); sd.insertString(sd.getLength(), ", plain again.\nSecond line \u00e4\u00f6\u00fc \u011f\u015f\u0131 \u20ac\n", null); } catch (BadLocationException x) { }
        JEditorPane hp = new JEditorPane("text/html", "<html><body><h2>HTML in Swing</h2><p>A paragraph with <b>bold</b>, <i>italic</i> and <font color=blue>blue</font> text.</p><ul><li>first<li>second</ul><table border=1><tr><td>a<td>b<tr><td>c<td>d</table></body></html>"); hp.setEditable(false);
        final JTabbedPane t = new JTabbedPane(); t.addTab("Drawing", new Draw()); t.addTab("Tree", new JScrollPane(tr)); t.addTab("Table", new JScrollPane(tb)); t.addTab("Text", new JScrollPane(tp)); t.addTab("HTML", new JScrollPane(hp)); JList li = new JList(new Object[] { "list one", "list two", "list three" }); li.setSelectedIndex(1); t.addTab("List", new JSplitPane(JSplitPane.HORIZONTAL_SPLIT, new JScrollPane(li), new JScrollPane(new JTextArea("a text area", 5, 10))));
        JToolBar bar = new JToolBar(); String[] ic = { "FileView.directoryIcon", "FileView.fileIcon", "FileView.floppyDriveIcon", "FileView.hardDriveIcon", "FileView.computerIcon" }; for (int i = 0; i < ic.length; i++) { Icon c = UIManager.getIcon(ic[i]); JButton q = c == null ? new JButton("" + i) : new JButton(c); q.setToolTipText(ic[i]); bar.add(q); }
        Container c = f.getContentPane(); c.setLayout(new BorderLayout(4, 4)); c.add(bar, "North"); c.add(l, "West"); c.add(t, "Center"); state.setBorder(new BevelBorder(BevelBorder.LOWERED)); c.add(state, "South"); if (tab >= 0) t.setSelectedIndex(tab);
        f.addWindowListener(new WindowAdapter() { public void windowClosing(WindowEvent x) { System.exit(0); } }); f.setSize(620, 440); f.setLocation(8, 8); f.setVisible(true); System.out.println("shown");
    }
    static int tab = -1;
    public static void main(String[] a) throws Exception {
        String l = a.length > 0 ? a[0] : "metal"; if (a.length > 1) tab = Integer.parseInt(a[1]);
        String c = l.equals("windows") ? "com.sun.java.swing.plaf.windows.WindowsLookAndFeel" : l.equals("motif") ? "com.sun.java.swing.plaf.motif.MotifLookAndFeel" : l.equals("nimbus") ? "javax.swing.plaf.nimbus.NimbusLookAndFeel" : l.equals("system") ? UIManager.getSystemLookAndFeelClassName() : UIManager.getCrossPlatformLookAndFeelClassName();
        UIManager.setLookAndFeel(c); SwingUtilities.invokeLater(new Runnable() { public void run() { build(); } });
    }
}
