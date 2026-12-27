// JINFO - "Java 8 Info": what the Java runtime sees on this machine.
// Shipped with the RetroExtender JAVA8 package as its desktop/Program
// Manager entry.  by the Retro Driver Consortium (initial development: ages2001)
import java.awt.*;
import java.io.*;
import java.lang.management.*;
import javax.swing.*;

public class JINFO {
    static String info() {
        Runtime r = Runtime.getRuntime();
        StringBuilder b = new StringBuilder();
        String[] keys = { "java.version", "java.vendor", "java.vm.name", "java.vm.version",
                          "os.name", "os.version", "os.arch", "java.home" };
        for (String k : keys) b.append(String.format("%-16s %s%n", k, System.getProperty(k)));
        b.append(String.format("%-16s %d%n", "processors", r.availableProcessors()));
        b.append(String.format("%-16s %d MB%n", "max heap", r.maxMemory() >> 20));
        b.append(String.format("%-16s %s%n", "uptime ms", ManagementFactory.getRuntimeMXBean().getUptime()));
        // a little real work: streams + lambdas (Java 8 language features)
        long primes = java.util.stream.LongStream.rangeClosed(2, 20000)
            .filter(n -> java.util.stream.LongStream.rangeClosed(2, (long) Math.sqrt(n)).noneMatch(d -> n % d == 0))
            .count();
        b.append(String.format("%-16s %d (stream + lambda)%n", "primes<=20000", primes));
        return b.toString();
    }

    public static void main(String[] a) throws Exception {
        final String text = info();
        if (a.length > 0) {                       // JINFO <file>: write and exit (tests)
            try (Writer w = new OutputStreamWriter(new FileOutputStream(a[0]), "US-ASCII")) { w.write(text); }
            if (a.length > 1) return;
        }
        SwingUtilities.invokeLater(() -> {
            JFrame f = new JFrame("Java 8 Info - RetroExtender");
            JTextArea t = new JTextArea(text);
            t.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 13));
            t.setEditable(false);
            t.setBackground(new Color(0x1e, 0x6f, 0xd8));
            t.setForeground(Color.WHITE);
            t.setBorder(BorderFactory.createEmptyBorder(10, 12, 10, 12));
            f.add(t);
            f.pack();
            f.setLocation(40, 40);
            f.setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
            f.setVisible(true);
        });
    }
}
