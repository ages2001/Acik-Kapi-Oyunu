import java.io.*;
import java.net.*;
import java.nio.*;
import java.nio.channels.*;
import java.nio.charset.*;
import java.util.*;
import java.util.logging.*;
import java.util.prefs.*;
import java.util.regex.*;
import javax.crypto.*;
import javax.crypto.spec.*;
import javax.imageio.*;
import javax.imageio.stream.*;
import javax.sound.midi.MidiSystem;
import javax.sound.sampled.*;
import javax.xml.parsers.*;
import javax.xml.transform.*;
import javax.xml.transform.dom.*;
import javax.xml.transform.stream.*;
import java.awt.image.BufferedImage;

/**
 * JCON2 - what came with Java 1.4: new I/O with channels, selectors, mapped files and locks, character sets,
 * regular expressions, logging, preferences (the registry), pictures, sound, XML, encryption.
 * by the Retro Driver Consortium (initial development: ages2001) - RetroExtender test program, GPL-2.0
 *
 * java JCON2 [OUT.TXT [PART]]     (language level 1.4: no generics; Java 1.4 to 21)
 */
public class JCON2 {
    static int ok, bad; static String part = ""; static PrintWriter log; static File dir;
    static void say(String s) { System.out.println(s); System.out.flush(); if (log != null) { log.println(s); log.flush(); } }
    static String pad(String s, int n) { while (s.length() < n) s = s + " "; return s; }
    static abstract class T {
        String n;
        T(String n) { this.n = n; }
        abstract Object run() throws Throwable;
        void go() {
            if (n.indexOf(part) < 0) return;
            Object r; boolean g = true; long t0 = System.currentTimeMillis();
            try { r = run(); } catch (Throwable e) { g = false; r = e; if (log != null) e.printStackTrace(log); }
            if (g) ok++; else bad++;
            say(pad(n, 24) + (g ? "ok   " : "FAIL ") + r + "  [" + (System.currentTimeMillis() - t0) + " ms]");
        }
    }
    static void need(boolean c, String what) { if (!c) throw new RuntimeException("wrong: " + what); }
    static File file(String n) { return new File(dir, n); }
    static byte[] some(int n) { byte[] b = new byte[n]; new Random(7).nextBytes(b); return b; }

    public static void main(String[] a) throws Exception {
        if (a.length > 1 && a[0].equals("-lock")) {          // the second process of the lock test: can it have the lock?
            FileChannel c = new RandomAccessFile(a[1], "rw").getChannel(); FileLock l = c.tryLock(0, 100, false), m = c.tryLock(200, 100, false);
            System.out.println((l == null ? "refused" : "given") + " " + (m == null ? "refused" : "given")); System.exit(0);
        }
        if (a.length > 0) log = new PrintWriter(new OutputStreamWriter(new FileOutputStream(a[0]), "UTF-8"));
        if (a.length > 1) part = a[1];
        dir = new File(System.getProperty("java.io.tmpdir"), "JCON2"); dir.mkdirs();
        new T("java") { Object run() { return System.getProperty("java.version") + ", " + System.getProperty("java.vm.name") + " " + System.getProperty("java.vm.version") + " on " + System.getProperty("os.name") + " " + System.getProperty("os.version"); } }.go();
        new T("channel: write, read") { Object run() throws Exception {
            FileChannel c = new RandomAccessFile(file("chan.dat"), "rw").getChannel(); byte[] b = some(300000); ByteBuffer d = ByteBuffer.allocateDirect(b.length); d.put(b); d.flip(); while (d.hasRemaining()) c.write(d);
            need(c.size() == b.length && c.position() == b.length, "size"); c.write(ByteBuffer.wrap("middle".getBytes()), 1000); ByteBuffer e = ByteBuffer.allocate(6); c.read(e, 1000); need(new String(e.array()).equals("middle"), "positioned");
            ByteBuffer[] v = { ByteBuffer.allocate(10), ByteBuffer.allocateDirect(20), ByteBuffer.allocate(30) }; c.position(500); need(c.read(v) == 60, "scatter"); v[1].flip(); for (int i = 0; i < 20; i++) need(v[1].get() == b[510 + i], "scattered byte"); c.truncate(12345); need(c.size() == 12345, "truncate"); c.force(true); c.close(); return "300000 bytes, scattered reads, truncated"; } }.go();
        new T("channel: transfer") { Object run() throws Exception {
            FileChannel s = new RandomAccessFile(file("t1.dat"), "rw").getChannel(), d = new RandomAccessFile(file("t2.dat"), "rw").getChannel(); byte[] b = some(700001); s.write(ByteBuffer.wrap(b)); long n = 0; while (n < b.length) n += s.transferTo(n, b.length - n, d);
            ByteBuffer r = ByteBuffer.allocate(b.length); d.position(0); while (r.hasRemaining()) d.read(r); need(Arrays.equals(b, r.array()), "content"); s.position(0); n = d.transferFrom(s, 5, 1000); need(n == 1000, "transferFrom: " + n); s.close(); d.close(); return n + " more from a position"; } }.go();
        new T("mapped file") { Object run() throws Exception {
            RandomAccessFile f = new RandomAccessFile(file("map.dat"), "rw"); f.setLength(1 << 20); FileChannel c = f.getChannel(); MappedByteBuffer m = c.map(FileChannel.MapMode.READ_WRITE, 0, 1 << 20), p = c.map(FileChannel.MapMode.PRIVATE, 65536 + 4096, 8192), q = c.map(FileChannel.MapMode.READ_ONLY, 12345, 1000);
            for (int i = 0; i < 1 << 18; i++) m.putInt(i * 4, i * 7); m.force(); m.load(); need(p.getInt(0) == (65536 + 4096) / 4 * 7, "private view"); p.putInt(0, -1); need(m.getInt(65536 + 4096) != -1, "private write seen"); f.seek(4000); need(f.readInt() == 7000, "through the file"); need(q.get(12348 - 12345) == (byte) (12348 / 4 * 7 >> 24), "read-only view");
            try { q.put(0, (byte) 1); need(false, "read-only buffer written"); } catch (ReadOnlyBufferException e) { } c.close(); f.close(); return "1 MB, three views, order " + m.order(); } }.go();
        new T("file lock") { Object run() throws Exception {
            File x = file("lock.dat"); FileChannel c = new RandomAccessFile(x, "rw").getChannel(); c.write(ByteBuffer.wrap(some(400))); FileLock l = c.lock(50, 100, false); need(l.isValid() && !l.isShared(), "lock"); try { c.tryLock(60, 10, false); need(false, "overlapping lock given"); } catch (OverlappingFileLockException e) { }
            Process p = Runtime.getRuntime().exec(new String[] { new File(new File(System.getProperty("java.home"), "bin"), "java").getPath(), "-cp", System.getProperty("java.class.path"), "JCON2", "-lock", x.getPath() }); String s = new BufferedReader(new InputStreamReader(p.getInputStream())).readLine(); p.waitFor(); l.release(); FileLock h = c.tryLock(0, Long.MAX_VALUE, true); boolean sh = h.isShared(); h.release(); c.close(); need("refused given".equals(s), "the other process: " + s); return "another process: " + s + "; shared: " + sh; } }.go();
        new T("character sets") { Object run() throws Exception {
            String s = "a\u00e4\u011f\u0130\u20ac\u05d0\u3042\ud83d\ude00"; String[] n = { "UTF-8", "UTF-16", "UTF-16LE", "windows-1254", "ISO-8859-9", "IBM437", "Shift_JIS", "Big5", "GB18030", "EUC-KR", "KOI8-R" }; StringBuffer o = new StringBuffer(); int k = 0;
            for (int i = 0; i < n.length; i++) { if (!Charset.isSupported(n[i])) { o.append(" no " + n[i]); continue; } Charset c = Charset.forName(n[i]); ByteBuffer b = c.encode(s); String t = c.decode(b).toString(); k++; if (n[i].startsWith("UTF") || n[i].equals("GB18030")) need(t.equals(s), n[i]); } need(new String("\u011f\u0130".getBytes("windows-1254"), "windows-1254").equals("\u011f\u0130"), "Turkish");
            try { Charset.forName("US-ASCII").newEncoder().encode(CharBuffer.wrap("\u00e4")); need(false, "ASCII took an umlaut"); } catch (CharacterCodingException e) { } return k + " of " + n.length + " tried, " + Charset.availableCharsets().size() + " there" + o; } }.go();
        new T("pipe") { Object run() throws Exception { final Pipe p = Pipe.open(); Thread t = new Thread() { public void run() { try { p.sink().write(ByteBuffer.wrap("through the pipe".getBytes())); p.sink().close(); } catch (IOException e) { } } }; t.start(); ByteBuffer b = ByteBuffer.allocate(100); while (p.source().read(b) >= 0) ; p.source().close(); return new String(b.array(), 0, b.position()); } }.go();
        new T("selector") { Object run() throws Exception {
            final Selector s = Selector.open(); ServerSocketChannel l = ServerSocketChannel.open(); l.configureBlocking(false); l.socket().bind(new InetSocketAddress("127.0.0.1", 0)); l.register(s, SelectionKey.OP_ACCEPT); SocketChannel c = SocketChannel.open(); c.configureBlocking(false); c.connect(new InetSocketAddress("127.0.0.1", l.socket().getLocalPort())); c.register(s, SelectionKey.OP_CONNECT); int acc = 0, con = 0, rd = 0; long end = System.currentTimeMillis() + 20000;
            while (rd < 2 && System.currentTimeMillis() < end) { s.select(1000); for (Iterator i = s.selectedKeys().iterator(); i.hasNext(); ) { SelectionKey k = (SelectionKey) i.next(); i.remove(); if (!k.isValid()) continue;
                if (k.isAcceptable()) { SocketChannel x = l.accept(); x.configureBlocking(false); x.register(s, SelectionKey.OP_READ); acc++; } else if (k.isConnectable()) { c.finishConnect(); con++; k.interestOps(SelectionKey.OP_READ); c.write(ByteBuffer.wrap("hello".getBytes())); }
                else if (k.isReadable()) { SocketChannel x = (SocketChannel) k.channel(); ByteBuffer b = ByteBuffer.allocate(50); int n = x.read(b); if (n > 0) { rd++; b.flip(); if (x != c) x.write(b); } } } }
            long t = System.currentTimeMillis(); new Thread() { public void run() { try { sleep(300); } catch (InterruptedException e) { } s.wakeup(); } }.start(); s.select(10000); t = System.currentTimeMillis() - t; for (Iterator i = s.keys().iterator(); i.hasNext(); ) ((SelectionKey) i.next()).channel().close(); s.close(); need(acc == 1 && con == 1 && rd == 2, acc + " " + con + " " + rd); need(t < 5000, "wakeup after " + t); return "accepted, connected, read twice; woken after " + t + " ms"; } }.go();
        new T("selector: 150 channels") { Object run() throws Exception {
            Selector s = Selector.open(); int n = 75; DatagramChannel[] d = new DatagramChannel[2 * n]; for (int i = 0; i < d.length; i++) { d[i] = DatagramChannel.open(); d[i].configureBlocking(false); d[i].socket().bind(new InetSocketAddress("127.0.0.1", 0)); d[i].register(s, SelectionKey.OP_READ, new Integer(i)); }
            for (int i = 0; i < n; i++) d[i].send(ByteBuffer.wrap(new byte[] { (byte) i }), new InetSocketAddress("127.0.0.1", d[n + i].socket().getLocalPort())); boolean[] g = new boolean[n]; int c = 0; long end = System.currentTimeMillis() + 20000;
            while (c < n && System.currentTimeMillis() < end) { s.select(1000); for (Iterator i = s.selectedKeys().iterator(); i.hasNext(); ) { SelectionKey k = (SelectionKey) i.next(); i.remove(); ByteBuffer b = ByteBuffer.allocate(10); if (((DatagramChannel) k.channel()).receive(b) != null) { int x = b.get(0); need(((Integer) k.attachment()).intValue() == n + x && !g[x], "datagram at the wrong channel"); g[x] = true; c++; } } }
            for (int i = 0; i < d.length; i++) d[i].close(); s.close(); need(c == n, c + " of " + n + " arrived"); return c + " datagrams, each at its channel"; } }.go();
        new T("regular expressions") { Object run() { Matcher m = Pattern.compile("(\\w+)@(\\w+)\\.(com|org)").matcher("a@b.com, someone@example.org; x@y.net"); int n = 0; String l = ""; while (m.find()) { n++; l = m.group(2); } need(n == 2 && l.equals("example"), n + " " + l); need("a1b22c333".replaceAll("\\d+", "#").equals("a#b#c#") && "\u00c4\u00d6".matches("(?iu)\u00e4\u00f6"), "replace"); return "a,b;c".split("[,;]").length + " parts"; } }.go();
        new T("logging") { Object run() throws Exception { Logger l = Logger.getLogger("rex.jcon2"); l.setUseParentHandlers(false); File f = file("log.txt"); FileHandler h = new FileHandler(f.getPath()); h.setFormatter(new java.util.logging.SimpleFormatter()); l.addHandler(h); l.warning("a warning"); l.info("some news"); h.close(); BufferedReader r = new BufferedReader(new FileReader(f)); int n = 0; while (r.readLine() != null) n++; r.close(); need(n == 4, n + " lines"); return n + " lines in the file"; } }.go();
        new T("preferences") { Object run() throws Exception {
            Preferences p = Preferences.userRoot().node("rex/JCON2 test"); p.put("Text with Capitals", "value \u00e4\u011f"); p.putInt("number", 42); p.putByteArray("bytes", new byte[] { 1, 2, 3 }); p.flush(); Preferences q = Preferences.userRoot().node("rex/JCON2 test"); String t = q.get("Text with Capitals", "none"); need(t.equals("value \u00e4\u011f") && q.getInt("number", 0) == 42 && q.getByteArray("bytes", null).length == 3, t); need(q.keys().length == 3 && Preferences.userRoot().nodeExists("rex/JCON2 test"), "keys"); q.removeNode(); Preferences.userRoot().node("rex").removeNode(); Preferences.userRoot().flush(); need(!Preferences.userRoot().nodeExists("rex"), "node still there"); return "written, read, removed"; } }.go();
        new T("pictures: formats") { Object run() throws Exception {
            BufferedImage m = new BufferedImage(64, 48, BufferedImage.TYPE_INT_RGB); for (int y = 0; y < 48; y++) for (int x = 0; x < 64; x++) m.setRGB(x, y, x * 4 << 16 | y * 5 << 8 | 90); String[] n = { "png", "jpg", "gif", "bmp" }; StringBuffer o = new StringBuffer();
            for (int i = 0; i < n.length; i++) { File f = file("pic." + n[i]); if (!ImageIO.write(m, n[i], f)) { o.append(" no " + n[i]); continue; } BufferedImage r = ImageIO.read(f); int d = 0; for (int y = 0; y < 48; y++) for (int x = 0; x < 64; x++) { int p = r.getRGB(x, y), q = m.getRGB(x, y); for (int s = 0; s < 24; s += 8) d = Math.max(d, Math.abs((p >> s & 255) - (q >> s & 255))); } need(r.getWidth() == 64 && (d == 0 || i == 1 && d < 40 || i == 2), n[i] + " off by " + d); o.append(" " + n[i] + " " + f.length()); } return "bytes:" + o; } }.go();
        new T("sound: devices") { Object run() throws Exception { Mixer.Info[] m = AudioSystem.getMixerInfo(); StringBuffer o = new StringBuffer(); for (int i = 0; i < m.length; i++) o.append((i == 0 ? "" : "; ") + m[i].getName()); return m.length + " mixers (" + o + "), " + MidiSystem.getMidiDeviceInfo().length + " MIDI devices"; } }.go();
        new T("sound: a file") { Object run() throws Exception { AudioFormat f = new AudioFormat(22050, 16, 2, true, false); byte[] b = new byte[22050 * 4]; for (int i = 0; i < 22050; i++) { int v = (int) (Math.sin(i * 2 * Math.PI * 440 / 22050) * 12000); b[4 * i] = b[4 * i + 2] = (byte) v; b[4 * i + 1] = b[4 * i + 3] = (byte) (v >> 8); } File x = file("tone.wav"); AudioSystem.write(new AudioInputStream(new ByteArrayInputStream(b), f, 22050), AudioFileFormat.Type.WAVE, x); AudioInputStream r = AudioSystem.getAudioInputStream(x); need(r.getFrameLength() == 22050 && r.getFormat().getChannels() == 2, "header"); r.close(); return x.length() + " bytes"; } }.go();
        new T("sound: played") { Object run() throws Exception {
            AudioFormat f = new AudioFormat(22050, 16, 2, true, false); DataLine.Info i = new DataLine.Info(SourceDataLine.class, f); if (!AudioSystem.isLineSupported(i)) return "no line for it (no sound card?)"; SourceDataLine l = (SourceDataLine) AudioSystem.getLine(i); l.open(f); l.start(); byte[] b = new byte[22050 * 4]; for (int k = 0; k < 22050; k++) { int v = (int) (Math.sin(k * 2 * Math.PI * (k < 11025 ? 440 : 660) / 22050) * 12000); b[4 * k] = b[4 * k + 2] = (byte) v; b[4 * k + 1] = b[4 * k + 3] = (byte) (v >> 8); }
            long t = System.currentTimeMillis(); l.write(b, 0, b.length); l.drain(); t = System.currentTimeMillis() - t; long n = l.getLongFramePosition(); l.close(); need(t > 700 && t < 4000 && n >= 22000, "1 s took " + t + " ms, position " + n); return "1 s of sound in " + t + " ms, " + n + " frames"; } }.go();
        new T("XML") { Object run() throws Exception {
            String x = "<?xml version='1.0' encoding='UTF-8'?><list><item id='1'>\u011fone</item><item id='2'>two</item></list>"; org.w3c.dom.Document d = DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(new ByteArrayInputStream(x.getBytes("UTF-8"))); need(d.getElementsByTagName("item").getLength() == 2, "DOM"); final int[] n = new int[1]; SAXParserFactory.newInstance().newSAXParser().parse(new ByteArrayInputStream(x.getBytes("UTF-8")), new org.xml.sax.helpers.DefaultHandler() { public void startElement(String u, String l, String q, org.xml.sax.Attributes at) { n[0]++; } }); need(n[0] == 3, "SAX");
            String s = "<xsl:stylesheet version='1.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'><xsl:output method='text'/><xsl:template match='/'><xsl:for-each select='list/item'>[<xsl:value-of select='.'/>]</xsl:for-each></xsl:template></xsl:stylesheet>"; StringWriter w = new StringWriter(); TransformerFactory.newInstance().newTransformer(new StreamSource(new StringReader(s))).transform(new DOMSource(d), new StreamResult(w)); need(w.toString().equals("[\u011fone][two]"), w.toString()); return "DOM, SAX, XSLT"; } }.go();
        new T("encryption") { Object run() throws Exception { SecretKeySpec k = new SecretKeySpec(some(16), "AES"); Cipher c = Cipher.getInstance("AES/CBC/PKCS5Padding"); c.init(Cipher.ENCRYPT_MODE, k); byte[] v = c.getIV(), e = c.doFinal("a secret".getBytes()); c.init(Cipher.DECRYPT_MODE, k, new IvParameterSpec(v)); need(new String(c.doFinal(e)).equals("a secret"), "AES"); Mac m = Mac.getInstance("HmacSHA1"); m.init(k); return "AES " + e.length + " bytes, HMAC " + m.doFinal(e).length + ", TLS " + javax.net.ssl.SSLSocketFactory.getDefault().getClass().getName(); } }.go();
        new T("network cards") { Object run() throws Exception { StringBuffer o = new StringBuffer(); int n = 0; for (Enumeration e = NetworkInterface.getNetworkInterfaces(); e != null && e.hasMoreElements(); ) { NetworkInterface i = (NetworkInterface) e.nextElement(); n++; for (Enumeration f = i.getInetAddresses(); f.hasMoreElements(); ) o.append(" " + ((InetAddress) f.nextElement()).getHostAddress()); } need(o.indexOf("127.0.0.1") >= 0, "no loopback:" + o); return n + " with" + o; } }.go();
        new T("temporary files") { Object run() throws Exception { File f = File.createTempFile("rex name with spaces ", ".tmp"); f.deleteOnExit(); need(f.exists(), "not there"); return f.getName().length() + " characters in " + f.getParent(); } }.go();
        File[] l = dir.listFiles(); for (int i = 0; l != null && i < l.length; i++) l[i].delete(); dir.delete();
        say(ok + " ok, " + bad + " failed"); if (log != null) log.close();
        System.exit(bad == 0 ? 0 : 1);
    }
}
