package javax.microedition.lcdui;
/* access to the real screen for GameCanvas.flushGraphics */
public class M7LScreen {
    public static Graphics graphics() { Display.screenG.reset(); return Display.screenG; }
    public static void present() { Display.flushImage(Display.screen); }
}
