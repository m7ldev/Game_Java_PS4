package java.util;
public abstract class TimerTask implements Runnable {
    boolean cancelled;
    long next, period;
    boolean fixedRate;
    protected TimerTask() {}
    public abstract void run();
    public boolean cancel() { boolean r = !cancelled; cancelled = true; return r; }
    public long scheduledExecutionTime() { return next; }
}
