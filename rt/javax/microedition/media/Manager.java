package javax.microedition.media;
import java.io.IOException;
import java.io.InputStream;
public final class Manager {
    public static final String TONE_DEVICE_LOCATOR = "device://tone", MIDI_DEVICE_LOCATOR = "device://midi";
    private Manager() {}
    public static String[] getSupportedContentTypes(String p) { return new String[] { "audio/x-wav", "audio/midi", "audio/mpeg", "audio/x-tone-seq" }; }
    public static String[] getSupportedProtocols(String c) { return new String[] { "device", "resource" }; }
    public static Player createPlayer(String locator) throws IOException, MediaException {
        if (locator == null) throw new IllegalArgumentException();
        if (locator.startsWith("resource:")) {
            String n = locator.substring(9);
            InputStream in = Manager.class.getResourceAsStream(n.startsWith("/") ? n : "/" + n);
            if (in == null) throw new MediaException(locator);
            return createPlayer(in, null);
        }
        return new m7l.AudioPlayer(null, locator);
    }
    public static Player createPlayer(InputStream in, String type) throws IOException, MediaException {
        if (in == null) throw new IllegalArgumentException();
        byte[] b = new byte[4096];
        int n = 0;
        for (;;) {
            if (n == b.length) { byte[] nb = new byte[b.length * 2]; System.arraycopy(b, 0, nb, 0, n); b = nb; }
            int r = in.read(b, n, b.length - n);
            if (r < 0) break;
            n += r;
        }
        byte[] d = new byte[n];
        System.arraycopy(b, 0, d, 0, n);
        return new m7l.AudioPlayer(d, type);
    }
    public static void playTone(int note, int duration, int volume) throws MediaException { m7l.AudioPlayer.tone0(note, duration, volume); }
    public static TimeBase getSystemTimeBase() { return new TimeBase() { public long getTime() { return System.currentTimeMillis() * 1000; } }; }
}
