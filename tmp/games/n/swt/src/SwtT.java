import org.eclipse.swt.*;
import org.eclipse.swt.graphics.*;
import org.eclipse.swt.layout.*;
import org.eclipse.swt.widgets.*;
import org.eclipse.swt.custom.*;

/** One window with the controls Eclipse uses, for tests on old systems. */
public class SwtT {
    static Image img(Display d) {
        Image i = new Image(d, 16, 16); GC g = new GC(i); g.setBackground(d.getSystemColor(SWT.COLOR_YELLOW)); g.fillOval(2, 2, 12, 12); g.setForeground(d.getSystemColor(SWT.COLOR_BLUE)); g.drawOval(2, 2, 12, 12); g.dispose(); return i;
    }
    static void show(Control c, String n) {
        String[] p = n.split("");
        System.out.println(n + c.getClass().getSimpleName() + " " + c.getBounds() + (c instanceof Button ? " \"" + ((Button) c).getText() + "\"" : "") + (c.isVisible() ? "" : " hidden"));
        if (c instanceof Composite) for (Control k : ((Composite) c).getChildren()) show(k, n + "  ");
    }
    public static void main(String[] a) throws Exception {
        final Display d = new Display(); Shell s = new Shell(d, SWT.SHELL_TRIM); s.setText("SWT test"); s.setImage(img(d));
        s.setLayout(new GridLayout(1, false));
        ToolBar t = new ToolBar(s, SWT.FLAT | SWT.RIGHT); t.setLayoutData(new GridData(SWT.FILL, SWT.TOP, true, false));
        for (int i = 0; i < 4; i++) { ToolItem k = new ToolItem(t, i == 1 ? SWT.DROP_DOWN : i == 2 ? SWT.CHECK : SWT.PUSH); k.setImage(img(d)); if (i == 3) k.setText("Text"); if (i == 0) new ToolItem(t, SWT.SEPARATOR); }
        CTabFolder tf = new CTabFolder(s, SWT.BORDER | SWT.CLOSE); tf.setLayoutData(new GridData(SWT.FILL, SWT.FILL, true, true)); tf.setSimple(false);
        CTabItem ti = new CTabItem(tf, SWT.NONE); ti.setText("Controls"); CTabItem t2 = new CTabItem(tf, SWT.NONE); t2.setText("Editor");
        ToolBar tr = new ToolBar(tf, SWT.FLAT); ToolItem q = new ToolItem(tr, SWT.PUSH); q.setImage(img(d)); tf.setTopRight(tr);
        Composite c = new Composite(tf, SWT.NONE); c.setLayout(new GridLayout(3, false)); ti.setControl(c); tf.setSelection(0);
        new Label(c, SWT.NONE).setText("&Name:"); Text x = new Text(c, SWT.BORDER | SWT.SINGLE); x.setText("Hello gjpqy"); x.setLayoutData(new GridData(150, SWT.DEFAULT)); Button b = new Button(c, SWT.PUSH); b.setText("&Browse...");
        Button k1 = new Button(c, SWT.CHECK); k1.setText("&Checked"); k1.setSelection(true); Button k2 = new Button(c, SWT.CHECK); k2.setText("Disabled"); k2.setSelection(true); k2.setEnabled(false); Text x2 = new Text(c, SWT.BORDER | SWT.SINGLE); x2.setText("disabled"); x2.setEnabled(false);
        Group g = new Group(c, SWT.NONE); g.setText("Group"); g.setLayout(new GridLayout(2, false)); GridData gd = new GridData(SWT.FILL, SWT.FILL, true, false); gd.horizontalSpan = 3; g.setLayoutData(gd);
        Button r1 = new Button(g, SWT.RADIO); r1.setText("Use an &execution environment:"); r1.setSelection(true); Combo co = new Combo(g, SWT.READ_ONLY); co.add("JavaSE-1.8"); co.select(0);
        Button r2 = new Button(g, SWT.RADIO); r2.setText("Use a &project specific one:"); Combo c2 = new Combo(g, SWT.DROP_DOWN); c2.setText("typed gjpq");
        Link l = new Link(g, SWT.NONE); l.setText("A <a>link</a> in text"); Spinner sp = new Spinner(g, SWT.BORDER); sp.setSelection(42);
        Tree tree = new Tree(c, SWT.BORDER | SWT.CHECK); TreeItem n = new TreeItem(tree, 0); n.setText("Project"); n.setImage(img(d)); new TreeItem(n, 0).setText("src"); n.setExpanded(true); tree.setLayoutData(new GridData(90, 50));
        Table ta = new Table(c, SWT.BORDER | SWT.FULL_SELECTION); ta.setHeaderVisible(true); ta.setLinesVisible(true); for (int i = 0; i < 2; i++) { TableColumn m = new TableColumn(ta, 0); m.setText("Column " + i); m.setWidth(70); } for (int i = 0; i < 3; i++) new TableItem(ta, 0).setText(new String[] { "a" + i, "b" + i }); ta.setLayoutData(new GridData(150, 40));
        Text ro = new Text(c, SWT.READ_ONLY | SWT.MULTI | SWT.WRAP); ro.setText("read-only text, several lines, as in a message box"); GridData rg = new GridData(200, 30); rg.horizontalSpan = 2; ro.setLayoutData(rg);
        ProgressBar pb = new ProgressBar(c, SWT.NONE); pb.setSelection(60);
        StyledText st = new StyledText(tf, SWT.V_SCROLL | SWT.H_SCROLL | SWT.MULTI); st.setFont(new Font(d, "Courier New", 10, 0)); st.setText("public class Hello {\n\tpublic static void main(String[] a) {\n\t\tSystem.out.println(\"Hello\");\n\t}\n}\n"); st.setStyleRange(new StyleRange(0, 6, d.getSystemColor(SWT.COLOR_DARK_MAGENTA), null, SWT.BOLD)); t2.setControl(st);
        s.setBounds(0, 0, 440, 420); s.open(); d.update(); show(s, "");
        final Text xx = x; d.timerExec(3000, new Runnable() { public void run() { System.out.println("alive"); System.out.flush(); } });
        while (!s.isDisposed()) if (!d.readAndDispatch()) d.sleep();
        System.out.println("closed"); d.dispose();
    }
}
