package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
class M7LBridge {
    static void flush(GameCanvas c, Image buf) {
        if (!c.isShown()) return;
        Graphics g = M7LScreen.graphics();
        g.drawImage(buf, 0, 0, Graphics.TOP | Graphics.LEFT);
        M7LScreen.present();
    }
}
