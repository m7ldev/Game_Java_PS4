package javax.microedition.midlet;
import javax.microedition.lcdui.Display;
public abstract class MIDlet {
    static MIDlet current;
    protected MIDlet() { current = this; }
    protected abstract void startApp() throws MIDletStateChangeException;
    protected abstract void pauseApp();
    protected abstract void destroyApp(boolean unconditional) throws MIDletStateChangeException;
    public final void notifyDestroyed() { exit0(); }
    public final void notifyPaused() {}
    public final void resumeRequest() {}
    public final String getAppProperty(String key) { return key == null ? null : getProp0(key); }
    public final boolean platformRequest(String url) { return false; }
    public final int checkPermission(String p) { return 1; }
    private static native String getProp0(String key);
    private static native void exit0();

    /* entry point used by the M7L JAVA virtual machine */
    static void m7lMain(String cls) throws Throwable {
        Display.m7lInit();
        Thread ev = new Thread("events") {
            public void run() { Display.m7lEventLoop(); }
        };
        ev.start();
        MIDlet m = (MIDlet) Class.forName(cls).newInstance();
        try {
            m.startApp();
        } catch (MIDletStateChangeException e) {
            e.printStackTrace();
        }
    }
    public static void m7lDestroy() {
        if (current != null) {
            try { current.destroyApp(true); } catch (Throwable t) {}
        }
        exit0();
    }
}
