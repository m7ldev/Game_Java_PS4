package com.nokia.mid.sound;
import m7l.AudioPlayer;
public class Sound {
    public static final int FORMAT_TONE = 1, FORMAT_WAV = 5;
    public static final int SOUND_PLAYING = 0, SOUND_STOPPED = 1, SOUND_UNINITIALIZED = 3;
    private int handle = -1, state = SOUND_UNINITIALIZED, gain = 255;
    private SoundListener listener;
    public Sound(byte[] data, int type) { init(data, type); }
    public Sound(int freq, long duration) { init(freq, duration); }
    public void init(byte[] data, int type) {
        release();
        handle = AudioPlayer.load0(data, type == FORMAT_WAV ? "audio/x-wav" : "audio/x-nokia-ota");
        state = SOUND_STOPPED;
    }
    public void init(int freq, long duration) { release(); state = SOUND_STOPPED; }
    public void play(int loop) {
        if (handle >= 0) AudioPlayer.play0(handle, loop == 0 ? -1 : loop);
        state = SOUND_PLAYING;
        if (listener != null) listener.soundStateChanged(this, SOUND_PLAYING);
    }
    public void resume() { play(1); }
    public void stop() {
        if (handle >= 0) AudioPlayer.stop0(handle);
        state = SOUND_STOPPED;
        if (listener != null) listener.soundStateChanged(this, SOUND_STOPPED);
    }
    public void release() {
        if (handle >= 0) { AudioPlayer.stop0(handle); AudioPlayer.free0(handle); }
        handle = -1;
        state = SOUND_UNINITIALIZED;
    }
    public int getState() {
        if (state == SOUND_PLAYING && handle >= 0 && !AudioPlayer.playing0(handle)) state = SOUND_STOPPED;
        return state;
    }
    public void setGain(int g) { gain = g; if (handle >= 0) AudioPlayer.volume0(handle, g * 100 / 255); }
    public int getGain() { return gain; }
    public static int getConcurrentSoundCount(int type) { return 1; }
    public static int[] getSupportedFormats() { return new int[] { FORMAT_TONE, FORMAT_WAV }; }
    public void setSoundListener(SoundListener l) { listener = l; }
}
