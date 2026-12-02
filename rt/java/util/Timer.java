package java.util;
public class Timer {
    private final Vector tasks = new Vector();
    private boolean cancelled;
    private Thread thread;
    public Timer() {
        thread = new Thread() {
            public void run() { loop(); }
        };
        thread.start();
    }
    private void loop() {
        while (!cancelled) {
            long now = System.currentTimeMillis(), wait = 50;
            TimerTask due = null;
            synchronized (tasks) {
                for (int i = 0; i < tasks.size(); i++) {
                    TimerTask t = (TimerTask) tasks.elementAt(i);
                    if (t.cancelled) { tasks.removeElementAt(i--); continue; }
                    if (t.next <= now) { due = t; break; }
                    if (t.next - now < wait) wait = t.next - now;
                }
                if (due != null) {
                    if (due.period > 0) due.next = (due.fixedRate ? due.next : now) + due.period;
                    else tasks.removeElement(due);
                }
            }
            if (due != null) {
                try { due.run(); } catch (Throwable e) { e.printStackTrace(); }
                Thread.yield();
            } else {
                try { Thread.sleep(wait > 0 ? wait : 1); } catch (InterruptedException e) {}
            }
        }
    }
    private void add(TimerTask t, long delay, long period, boolean fixed) {
        if (cancelled) throw new IllegalStateException();
        t.next = System.currentTimeMillis() + (delay > 0 ? delay : 0);
        t.period = period;
        t.fixedRate = fixed;
        synchronized (tasks) { tasks.addElement(t); }
    }
    public void schedule(TimerTask t, long delay) { add(t, delay, 0, false); }
    public void schedule(TimerTask t, long delay, long period) { add(t, delay, period, false); }
    public void schedule(TimerTask t, Date d) { add(t, d.getTime() - System.currentTimeMillis(), 0, false); }
    public void schedule(TimerTask t, Date d, long period) { add(t, d.getTime() - System.currentTimeMillis(), period, false); }
    public void scheduleAtFixedRate(TimerTask t, long delay, long period) { add(t, delay, period, true); }
    public void scheduleAtFixedRate(TimerTask t, Date d, long period) { add(t, d.getTime() - System.currentTimeMillis(), period, true); }
    public void cancel() { cancelled = true; }
}
