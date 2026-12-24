/** BOOT : what Minecraft 1.16.5 does first (vm.a(): blocks, items, their codecs), with its timer thread; says "ok" or prints the exception */
public class BOOT {
    public static void main(String[] a) throws Exception {
        Thread t = new Thread("Timer hack thread") { public void run() { while (true) try { Thread.sleep(2147483647L); } catch (InterruptedException e) { return; } } }; t.setDaemon(true); t.start();
        long s = System.currentTimeMillis();
        try { Class.forName("vm").getMethod("a").invoke(null); System.out.println("BOOT ok " + (System.currentTimeMillis() - s) / 1000 + " s"); }
        catch (Throwable e) { System.out.println("BOOT failed after " + (System.currentTimeMillis() - s) / 1000 + " s"); e.printStackTrace(System.out); }
        System.out.flush(); Runtime.getRuntime().halt(0);
    }
}
