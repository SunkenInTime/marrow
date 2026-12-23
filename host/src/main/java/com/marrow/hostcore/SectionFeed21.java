package com.marrow.hostcore;

import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;

/**
 * Copies chunks into the mirror on a thread of its own, so that the render thread only has to say which.
 *
 * <p>The game marks a section dirty whenever it should be drawn again, which is far more often than its blocks
 * change: a chunk that arrives marks itself and the eight around it. So marks gather for a moment before they're
 * looked at, each section once however often it was marked, and one that's still what was sent last isn't sent.
 *
 * <p>The game's own block and light storage may be read from another thread: a change made meanwhile is seen half
 * done at worst, and marks the section again once it's made.
 */
final class SectionFeed21 {
    interface Source {
        /** Sends a section if it's there. False if there's no room to right now. */
        boolean section(int sx, int sy, int sz);
        /** The lowest section of a chunk that has blocks in it, and a bit for each from there up; null if it isn't loaded. */
        long[] column(int cx, int cz);
        int cameraX();
        int cameraZ();
    }

    private static final long GATHER_MS = 25L;
    private static final long FULL_MS = 3L;
    /** Sections a chunk may have for what was sent to be remembered. */
    private static final int TALL = 64;

    private final Source source;
    private final Thread thread;
    private volatile boolean stopped;
    private boolean asleep;
    /** Chunks that arrived, and sections marked since; guarded by this. */
    private final Keys columns = new Keys();
    private Keys marked = new Keys();
    private Keys taken = new Keys();
    /** What was last sent of each section, by chunk; guarded by the lock the ring is written under. */
    private final Map<Long, long[]> sent = new HashMap<Long, long[]>();
    private int sentDim = Integer.MIN_VALUE;

    SectionFeed21(Source source) {
        this.source = source;
        this.thread = new Thread(new Runnable() {
            @Override
            public void run() { loop(); }
        }, "marrow-chunks");
        thread.setDaemon(true);
        thread.setPriority(Thread.NORM_PRIORITY - 1);
        thread.start();
    }

    /** Whether it's new. */
    synchronized boolean mark(int sx, int sy, int sz) {
        if (columns.has(WorldLoadAccel.packSectionKey(sx, 0, sz))) return false;
        boolean fresh = marked.add(WorldLoadAccel.packSectionKey(sx, sy, sz));
        if (asleep) notify();
        return fresh;
    }

    synchronized void arrived(int cx, int cz) {
        columns.add(WorldLoadAccel.packSectionKey(cx, 0, cz));
        if (asleep) notify();
    }

    synchronized void left(int cx, int cz) { columns.remove(WorldLoadAccel.packSectionKey(cx, 0, cz)); }

    synchronized void clear() {
        columns.clear();
        marked.clear();
    }

    void stop() {
        stopped = true;
        thread.interrupt();
    }

    // What follows is called under the ring's lock.

    /** Whether this is what the mirror has of a section. */
    boolean has(int dim, int sx, int sy, int sz, long mark) {
        long[] s = dim == sentDim ? sent.get(WorldLoadAccel.packSectionKey(sx, 0, sz)) : null;
        int i = sy + TALL / 2;
        return s != null && i >= 0 && i < TALL && s[i] == mark;
    }

    void sent(int dim, int sx, int sy, int sz, long mark) {
        if (dim != sentDim) {
            sent.clear();
            sentDim = dim;
        }
        int i = sy + TALL / 2;
        if (i < 0 || i >= TALL) return;
        Long key = WorldLoadAccel.packSectionKey(sx, 0, sz);
        long[] s = sent.get(key);
        if (s == null) sent.put(key, s = new long[TALL]);
        s[i] = mark;
    }

    void forget(int cx, int cz) { sent.remove(WorldLoadAccel.packSectionKey(cx, 0, cz)); }

    void forgetAll() { sent.clear(); }

    /** A number for all there is to a section, never 0. */
    static long markOf(int op, int bpe, int flags, short[] palette, int paletteLen, long[] longs, int count, byte[] sky, byte[] block, int[] biomes) {
        long h = op * 31L + bpe;
        h = h * 0x9E3779B97F4A7C15L + (flags & ~ChunkIngestBridge.FLAG_PLAYER_EDIT);
        for (int i = 0; i < paletteLen; i++) h = (h ^ (palette[i] & 0xFFFF)) * 0x100000001B3L;
        for (int i = 0; i < count; i++) { h = (h ^ longs[i]) * 0x9E3779B97F4A7C15L; h ^= h >>> 29; }
        h = h * 31L + Arrays.hashCode(sky);
        h = h * 0x9E3779B97F4A7C15L + Arrays.hashCode(block);
        h = (h ^ (h >>> 31)) * 0xBF58476D1CE4E5B9L + Arrays.hashCode(biomes);
        h ^= h >>> 32;
        return h == 0L ? 1L : h;
    }

    private void loop() {
        long looked = 0L;
        while (!stopped) {
            try {
                long column = Long.MIN_VALUE;
                synchronized (this) {
                    if (columns.size() == 0 && marked.size() == 0) {
                        asleep = true;
                        wait();
                        asleep = false;
                    }
                    if (columns.size() > 0) column = nearest();
                }
                if (column != Long.MIN_VALUE) {
                    if (!column(WorldLoadAccel.unpackSectionX(column), WorldLoadAccel.unpackSectionZ(column))) Thread.sleep(FULL_MS);
                    continue;
                }
                long rest = GATHER_MS - (System.nanoTime() - looked) / 1000000L;
                if (rest > 0L && looked != 0L) Thread.sleep(Math.min(rest, GATHER_MS));
                looked = System.nanoTime();
                synchronized (this) {
                    Keys t = taken;
                    taken = marked;
                    marked = t;
                }
                for (int i = 0; i < taken.table.length && !stopped; i++) {
                    long k = taken.table[i];
                    if (k == Keys.NONE) continue;
                    int x = WorldLoadAccel.unpackSectionX(k), y = WorldLoadAccel.unpackSectionY(k), z = WorldLoadAccel.unpackSectionZ(k);
                    if (!source.section(x, y, z)) {
                        mark(x, y, z);
                        Thread.sleep(FULL_MS);
                    }
                }
                taken.clear();
            } catch (InterruptedException e) {
                /* stopped, or it goes on */
            } catch (Throwable t) {
                System.out.println("[Marrow] chunk feed: " + t);
                if (t instanceof VirtualMachineError) throw (VirtualMachineError) t;
            }
        }
    }

    /** Sends a chunk that arrived, all of it or, when there's no room for that, it stays in line. */
    private boolean column(int cx, int cz) {
        long[] has = source.column(cx, cz);
        boolean all = true;
        if (has != null) {
            for (int i = 0; i < 64; i++) {
                if (((has[1] >>> i) & 1L) != 0L && !source.section(cx, (int) has[0] + i, cz)) { all = false; break; }
            }
        }
        if (all) left(cx, cz);
        return all;
    }

    /** The chunk in line that's nearest to the camera. */
    private long nearest() {
        int cx = source.cameraX(), cz = source.cameraZ();
        long best = Long.MIN_VALUE, near = Long.MAX_VALUE;
        for (long k : columns.table) {
            if (k == Keys.NONE) continue;
            long dx = WorldLoadAccel.unpackSectionX(k) - cx, dz = WorldLoadAccel.unpackSectionZ(k) - cz;
            if (dx * dx + dz * dz < near) { near = dx * dx + dz * dz; best = k; }
        }
        return best;
    }

    /** A set of numbers that are never negative. */
    static final class Keys {
        static final long NONE = -1L;
        long[] table = none(1024);
        private int size;

        private static long[] none(int n) { long[] t = new long[n]; Arrays.fill(t, NONE); return t; }

        int size() { return size; }

        private int slot(long key) {
            long h = key * 0x9E3779B97F4A7C15L;
            int i = (int) (h >>> 40) & (table.length - 1);
            while (table[i] != NONE && table[i] != key) i = (i + 1) & (table.length - 1);
            return i;
        }

        boolean has(long key) { return size != 0 && table[slot(key)] == key; }

        boolean add(long key) {
            int i = slot(key);
            if (table[i] == key) return false;
            table[i] = key;
            if (++size * 2 > table.length) {
                long[] was = table;
                table = none(was.length * 2);
                for (long k : was) if (k != NONE) table[slot(k)] = k;
            }
            return true;
        }

        void remove(long key) {
            int i = slot(key);
            if (table[i] != key) return;
            size--;
            table[i] = NONE;
            /* Those after it may have been put there because of it. */
            for (int j = (i + 1) & (table.length - 1); table[j] != NONE; j = (j + 1) & (table.length - 1)) {
                long k = table[j];
                table[j] = NONE;
                table[slot(k)] = k;
            }
        }

        void clear() {
            if (size == 0) return;
            if (table.length > 1 << 15) table = none(1024); else Arrays.fill(table, NONE);
            size = 0;
        }
    }
}
