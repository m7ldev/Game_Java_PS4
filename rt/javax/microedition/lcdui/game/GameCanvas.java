package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public abstract class GameCanvas extends Canvas {
    public static final int UP_PRESSED = 1 << UP, DOWN_PRESSED = 1 << DOWN, LEFT_PRESSED = 1 << LEFT,
        RIGHT_PRESSED = 1 << RIGHT, FIRE_PRESSED = 1 << FIRE, GAME_A_PRESSED = 1 << GAME_A,
        GAME_B_PRESSED = 1 << GAME_B, GAME_C_PRESSED = 1 << GAME_C, GAME_D_PRESSED = 1 << GAME_D;
    private Image buffer;
    private boolean suppress;
    protected GameCanvas(boolean suppressKeyEvents) {
        suppress = suppressKeyEvents;
        buffer = Image.createImage(getWidth(), getHeight());
    }
    protected Graphics getGraphics() { return buffer.getGraphics(); }
    public int getKeyStates() { return Display.m7lKeyStates(); }
    public void paint(Graphics g) { g.drawImage(buffer, 0, 0, Graphics.TOP | Graphics.LEFT); }
    public void flushGraphics(int x, int y, int w, int h) { flushGraphics(); }
    public void flushGraphics() { M7LBridge.flush(this, buffer); }
}
