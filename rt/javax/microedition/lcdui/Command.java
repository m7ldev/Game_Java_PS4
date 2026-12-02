package javax.microedition.lcdui;
public class Command {
    public static final int SCREEN = 1, BACK = 2, CANCEL = 3, OK = 4, HELP = 5, STOP = 6, EXIT = 7, ITEM = 8;
    private String label, longLabel;
    private int type, priority;
    public Command(String l, int t, int p) { label = l; type = t; priority = p; }
    public Command(String l, String ll, int t, int p) { this(l, t, p); longLabel = ll; }
    public String getLabel() { return label; }
    public String getLongLabel() { return longLabel; }
    public int getCommandType() { return type; }
    public int getPriority() { return priority; }
}
