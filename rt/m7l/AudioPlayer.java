package m7l;
import java.util.Vector;
import javax.microedition.media.*;
import javax.microedition.media.control.*;
public class AudioPlayer implements Player, VolumeControl, ToneControl {
    private int handle = -1;
    private int state = UNREALIZED;
    private int loops = 1;
    private int level = 100;
    private boolean muted;
    private String type;
    private Vector listeners = new Vector();
    public static native int load0(byte[] data, String type);
    public static native void play0(int h, int loops);
    public static native void stop0(int h);
    public static native void free0(int h);
    public static native boolean playing0(int h);
    public static native void volume0(int h, int level);
    public static native void tone0(int note, int dur, int vol);
    public AudioPlayer(byte[] data, String t) {
        type = t;
        if (data != null) handle = load0(data, t);
    }
    private void fire(String ev) {
        for (int i = 0; i < listeners.size(); i++) {
            try { ((PlayerListener) listeners.elementAt(i)).playerUpdate(this, ev, null); } catch (Throwable e) {}
        }
    }
    public void realize() { if (state == UNREALIZED) state = REALIZED; }
    public void prefetch() { realize(); if (state == REALIZED) state = PREFETCHED; }
    public void start() {
        prefetch();
        if (handle >= 0) play0(handle, loops);
        state = STARTED;
        fire(PlayerListener.STARTED);
    }
    public void stop() {
        if (state == STARTED) {
            if (handle >= 0) stop0(handle);
            state = PREFETCHED;
            fire(PlayerListener.STOPPED);
        }
    }
    public void deallocate() { stop(); if (state > REALIZED) state = REALIZED; }
    public void close() {
        if (state == CLOSED) return;
        stop();
        if (handle >= 0) free0(handle);
        handle = -1;
        state = CLOSED;
        fire(PlayerListener.CLOSED);
    }
    public void setTimeBase(TimeBase m) {}
    public TimeBase getTimeBase() { return Manager.getSystemTimeBase(); }
    public long setMediaTime(long t) { return 0; }
    public long getMediaTime() { return 0; }
    public int getState() {
        if (state == STARTED && handle >= 0 && !playing0(handle)) { state = PREFETCHED; fire(PlayerListener.END_OF_MEDIA); }
        return state;
    }
    public long getDuration() { return TIME_UNKNOWN; }
    public String getContentType() { return type; }
    public void setLoopCount(int c) { loops = c; }
    public void addPlayerListener(PlayerListener l) { if (l != null) listeners.addElement(l); }
    public void removePlayerListener(PlayerListener l) { listeners.removeElement(l); }
    public Control getControl(String t) {
        if (t.endsWith("VolumeControl") || t.endsWith("ToneControl")) return this;
        return null;
    }
    public Control[] getControls() { return new Control[] { this }; }
    public void setMute(boolean m) { muted = m; if (handle >= 0) volume0(handle, m ? 0 : level); }
    public boolean isMuted() { return muted; }
    public int setLevel(int l) { level = l < 0 ? 0 : l > 100 ? 100 : l; if (handle >= 0 && !muted) volume0(handle, level); return level; }
    public int getLevel() { return level; }
    public void setSequence(byte[] seq) {}
}
