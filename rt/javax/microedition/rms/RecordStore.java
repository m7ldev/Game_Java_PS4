package javax.microedition.rms;
import java.util.Hashtable;
import java.util.Vector;
public class RecordStore {
    public static final int AUTHMODE_PRIVATE = 0, AUTHMODE_ANY = 1;
    private static final Hashtable stores = new Hashtable();
    private String name;
    private Vector ids = new Vector(), data = new Vector();
    private int nextId = 1, version, openCount;
    private long modified;
    private Vector listeners = new Vector();

    private static native byte[] read0(String name);
    private static native boolean write0(String name, byte[] d);
    private static native boolean delete0(String name);
    private static native String[] list0();

    private RecordStore(String n) { name = n; }

    public static synchronized RecordStore openRecordStore(String name, boolean create) throws RecordStoreException {
        if (name == null || name.length() == 0 || name.length() > 32) throw new IllegalArgumentException();
        RecordStore rs = (RecordStore) stores.get(name);
        if (rs == null) {
            byte[] b = read0(name);
            if (b == null && !create) throw new RecordStoreNotFoundException(name);
            rs = new RecordStore(name);
            if (b != null) rs.load(b); else rs.save();
            stores.put(name, rs);
        }
        rs.openCount++;
        return rs;
    }
    public static RecordStore openRecordStore(String name, boolean create, int auth, boolean writable) throws RecordStoreException { return openRecordStore(name, create); }
    public static RecordStore openRecordStore(String name, String vendor, String suite) throws RecordStoreException { return openRecordStore(name, false); }
    public static synchronized void deleteRecordStore(String name) throws RecordStoreException {
        RecordStore rs = (RecordStore) stores.get(name);
        if (rs != null && rs.openCount > 0) throw new RecordStoreException("store is open");
        stores.remove(name);
        if (!delete0(name)) throw new RecordStoreNotFoundException(name);
    }
    public static String[] listRecordStores() { String[] l = list0(); return l != null && l.length > 0 ? l : null; }

    private void load(byte[] b) {
        try {
            java.io.DataInputStream in = new java.io.DataInputStream(new java.io.ByteArrayInputStream(b));
            nextId = in.readInt();
            version = in.readInt();
            modified = in.readLong();
            int n = in.readInt();
            for (int i = 0; i < n; i++) {
                int id = in.readInt(), len = in.readInt();
                byte[] d = new byte[len];
                in.readFully(d);
                ids.addElement(new Integer(id));
                data.addElement(d);
            }
        } catch (Exception e) {}
    }
    private void save() {
        try {
            java.io.ByteArrayOutputStream bo = new java.io.ByteArrayOutputStream();
            java.io.DataOutputStream out = new java.io.DataOutputStream(bo);
            out.writeInt(nextId);
            out.writeInt(version);
            out.writeLong(modified);
            out.writeInt(ids.size());
            for (int i = 0; i < ids.size(); i++) {
                byte[] d = (byte[]) data.elementAt(i);
                out.writeInt(((Integer) ids.elementAt(i)).intValue());
                out.writeInt(d.length);
                out.write(d, 0, d.length);
            }
            write0(name, bo.toByteArray());
        } catch (Exception e) {}
    }
    private void check() throws RecordStoreNotOpenException { if (openCount <= 0) throw new RecordStoreNotOpenException(); }
    private int index(int id) throws InvalidRecordIDException {
        for (int i = 0; i < ids.size(); i++) if (((Integer) ids.elementAt(i)).intValue() == id) return i;
        throw new InvalidRecordIDException(String.valueOf(id));
    }
    private void changed() { version++; modified = System.currentTimeMillis(); save(); }

    public void closeRecordStore() throws RecordStoreNotOpenException, RecordStoreException {
        check();
        if (--openCount == 0) listeners.removeAllElements();
    }
    public String getName() throws RecordStoreNotOpenException { check(); return name; }
    public int getVersion() throws RecordStoreNotOpenException { check(); return version; }
    public int getNumRecords() throws RecordStoreNotOpenException { check(); return ids.size(); }
    public int getSize() throws RecordStoreNotOpenException {
        check();
        int s = 16;
        for (int i = 0; i < data.size(); i++) s += 8 + ((byte[]) data.elementAt(i)).length;
        return s;
    }
    public int getSizeAvailable() throws RecordStoreNotOpenException { check(); return 1024 * 1024; }
    public long getLastModified() throws RecordStoreNotOpenException { check(); return modified; }
    public void addRecordListener(RecordListener l) { if (!listeners.contains(l)) listeners.addElement(l); }
    public void removeRecordListener(RecordListener l) { listeners.removeElement(l); }
    public int getNextRecordID() throws RecordStoreNotOpenException { check(); return nextId; }
    public synchronized int addRecord(byte[] d, int off, int len) throws RecordStoreNotOpenException, RecordStoreException {
        check();
        byte[] c = new byte[len];
        if (len > 0) System.arraycopy(d, off, c, 0, len);
        int id = nextId++;
        ids.addElement(new Integer(id));
        data.addElement(c);
        changed();
        for (int i = 0; i < listeners.size(); i++) ((RecordListener) listeners.elementAt(i)).recordAdded(this, id);
        return id;
    }
    public synchronized void deleteRecord(int id) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        int i = index(id);
        ids.removeElementAt(i);
        data.removeElementAt(i);
        changed();
        for (int k = 0; k < listeners.size(); k++) ((RecordListener) listeners.elementAt(k)).recordDeleted(this, id);
    }
    public int getRecordSize(int id) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        return ((byte[]) data.elementAt(index(id))).length;
    }
    public int getRecord(int id, byte[] buf, int off) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        byte[] d = (byte[]) data.elementAt(index(id));
        System.arraycopy(d, 0, buf, off, d.length);
        return d.length;
    }
    public byte[] getRecord(int id) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        byte[] d = (byte[]) data.elementAt(index(id));
        if (d.length == 0) return null;
        byte[] c = new byte[d.length];
        System.arraycopy(d, 0, c, 0, d.length);
        return c;
    }
    public synchronized void setRecord(int id, byte[] d, int off, int len) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        int i = index(id);
        byte[] c = new byte[len];
        if (len > 0) System.arraycopy(d, off, c, 0, len);
        data.setElementAt(c, i);
        changed();
        for (int k = 0; k < listeners.size(); k++) ((RecordListener) listeners.elementAt(k)).recordChanged(this, id);
    }
    public void setMode(int auth, boolean writable) {}
    public RecordEnumeration enumerateRecords(RecordFilter f, RecordComparator c, boolean keep) throws RecordStoreNotOpenException {
        check();
        return new Enum(this, f, c);
    }
    int[] idList(RecordFilter f, RecordComparator c) {
        Vector v = new Vector();
        for (int i = 0; i < ids.size(); i++) if (f == null || f.matches((byte[]) data.elementAt(i))) v.addElement(ids.elementAt(i));
        int[] r = new int[v.size()];
        for (int i = 0; i < r.length; i++) r[i] = ((Integer) v.elementAt(i)).intValue();
        if (c != null) {
            for (int i = 1; i < r.length; i++)
                for (int j = i; j > 0; j--) {
                    try {
                        if (c.compare(getRecord(r[j - 1]), getRecord(r[j])) == RecordComparator.FOLLOWS) { int t = r[j]; r[j] = r[j - 1]; r[j - 1] = t; }
                        else break;
                    } catch (Exception e) { break; }
                }
        }
        return r;
    }
    static class Enum implements RecordEnumeration {
        RecordStore rs; RecordFilter f; RecordComparator c; int[] list; int pos;
        Enum(RecordStore s, RecordFilter f, RecordComparator c) { rs = s; this.f = f; this.c = c; rebuild(); }
        public int numRecords() { return list.length; }
        public byte[] nextRecord() throws InvalidRecordIDException, RecordStoreNotOpenException, RecordStoreException { return rs.getRecord(nextRecordId()); }
        public int nextRecordId() throws InvalidRecordIDException { if (pos >= list.length) throw new InvalidRecordIDException(); return list[pos++]; }
        public byte[] previousRecord() throws InvalidRecordIDException, RecordStoreNotOpenException, RecordStoreException { return rs.getRecord(previousRecordId()); }
        public int previousRecordId() throws InvalidRecordIDException { if (pos <= 0) throw new InvalidRecordIDException(); return list[--pos]; }
        public boolean hasNextElement() { return pos < list.length; }
        public boolean hasPreviousElement() { return pos > 0; }
        public void reset() { pos = 0; }
        public void rebuild() { list = rs.idList(f, c); pos = 0; }
        public void keepUpdated(boolean k) {}
        public boolean isKeptUpdated() { return false; }
        public void destroy() {}
    }
}
