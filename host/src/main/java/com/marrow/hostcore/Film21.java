package com.marrow.hostcore;

import java.io.File;
import java.io.OutputStream;
import java.lang.reflect.Method;
import java.nio.ByteBuffer;
import java.util.concurrent.LinkedBlockingQueue;

/**
 * Films the window's own picture into a video through ffmpeg, whatever is in front of it on the desktop. Used by
 * {@link Puppet21}. The card copies each frame into memory that stays mapped, and a thread of its own passes that
 * on, so the game never waits for either. The picture is upside down, as the card has it, unless the encoder's
 * options turn it.
 */
final class Film21 {
    private static final int RING = 16;
    /** Frames to leave the card before asking whether a copy is done, since asking holds the driver up. */
    private static final int REST = 3;

    private static final class Shot {
        int buffer;
        ByteBuffer mem;
        long fence;
        int copies;
        int age;
        /** 0 free, 1 being copied, 2 being written. */
        volatile int state;
    }

    private final int width, height, fps;
    private final LinkedBlockingQueue<Shot> queue = new LinkedBlockingQueue<Shot>();
    private final Shot end = new Shot();
    private final Shot[] ring = new Shot[RING];
    private int next, first;
    private long start = -1;
    private long shot;
    private int late;
    private final Method bind, read, store, fence, wait, drop, unmap, delete;

    Film21(ClassLoader cl, final String file, int width, int height, int fps, final String encoder) throws Exception {
        this.width = width & ~1;
        this.height = height & ~1;
        this.fps = fps;
        Class<?> g11 = cl.loadClass("org.lwjgl.opengl.GL11C"), g15 = cl.loadClass("org.lwjgl.opengl.GL15C"), g32 = cl.loadClass("org.lwjgl.opengl.GL32C"), g45 = cl.loadClass("org.lwjgl.opengl.GL45C");
        bind = g15.getMethod("glBindBuffer", int.class, int.class);
        read = g11.getMethod("glReadPixels", int.class, int.class, int.class, int.class, int.class, int.class, long.class);
        store = g11.getMethod("glPixelStorei", int.class, int.class);
        fence = g32.getMethod("glFenceSync", int.class, int.class);
        wait = g32.getMethod("glClientWaitSync", long.class, int.class, long.class);
        drop = g32.getMethod("glDeleteSync", long.class);
        unmap = g45.getMethod("glUnmapNamedBuffer", int.class);
        delete = g15.getMethod("glDeleteBuffers", int.class);
        Method create = g45.getMethod("glCreateBuffers"), storage = g45.getMethod("glNamedBufferStorage", int.class, long.class, int.class);
        Method map = g45.getMethod("glMapNamedBufferRange", int.class, long.class, long.class, int.class);
        long len = (long) this.width * this.height * 4;
        for (int i = 0; i < RING; i++) {
            Shot s = ring[i] = new Shot();
            s.buffer = (Integer) create.invoke(null);
            storage.invoke(null, s.buffer, len, 0x1 | 0x40 | 0x80 | 0x200);
            s.mem = (ByteBuffer) map.invoke(null, s.buffer, 0L, len, 0x1 | 0x40 | 0x80);
        }
        Thread writer = new Thread(new Runnable() {
            @Override
            public void run() { write(file, encoder); }
        }, "marrow-film");
        writer.setDaemon(true);
        writer.start();
    }

    private void write(String file, String encoder) {
        try {
            java.util.List<String> cmd = new java.util.ArrayList<String>(java.util.Arrays.asList("ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr0",
                "-s", width + "x" + height, "-r", String.valueOf(fps), "-i", "-"));
            cmd.addAll(java.util.Arrays.asList(encoder.split(" ")));
            cmd.addAll(java.util.Arrays.asList("-movflags", "+faststart", file));
            Process ffmpeg = new ProcessBuilder(cmd).redirectErrorStream(true).redirectOutput(new File(file + ".log")).start();
            OutputStream out = ffmpeg.getOutputStream();
            byte[] some = new byte[1 << 20];
            for (;;) {
                Shot s = queue.take();
                if (s == end) break;
                for (int i = 0; i < s.copies; i++) {
                    s.mem.clear();
                    while (s.mem.hasRemaining()) {
                        int n = Math.min(some.length, s.mem.remaining());
                        s.mem.get(some, 0, n);
                        out.write(some, 0, n);
                    }
                }
                s.state = 0;
            }
            out.close();
            System.out.println("[Film] ffmpeg ended with " + ffmpeg.waitFor());
        } catch (Exception e) {
            System.out.println("[Film] stopped: " + e);
            for (Shot s : ring) s.state = 0;
        }
    }

    /** Once a frame, when it's drawn: takes it if one is due, as many times over as frames were missed. */
    void frame() throws Exception {
        pass(false);
        long now = System.nanoTime();
        if (start < 0) start = now;
        long due = (now - start) * fps / 1000000000L + 1;
        if (due <= shot) return;
        Shot s = ring[next];
        if (s.state != 0) {
            late++;
            return;
        }
        s.copies = (int) (due - shot);
        shot = due;
        s.age = 0;
        bind.invoke(null, 0x88EB, s.buffer);
        store.invoke(null, 0x0D05, 4);
        read.invoke(null, 0, 0, width, height, 0x80E1, 0x1401, 0L);
        bind.invoke(null, 0x88EB, 0);
        s.fence = (Long) fence.invoke(null, 0x9117, 0);
        s.state = 1;
        next = (next + 1) % RING;
    }

    /** Hands the copies that are done to the writer, in order; all of them, waiting for each, at the end. */
    private void pass(boolean all) throws Exception {
        for (Shot s : ring) s.age++;
        while (ring[first].state == 1 && (all || ring[first].age > REST)) {
            Shot s = ring[first];
            int r = (Integer) wait.invoke(null, s.fence, 1, all ? 1000000000L : 0L);
            if (!all && r != 0x911A && r != 0x911C) return;
            drop.invoke(null, s.fence);
            s.state = 2;
            queue.add(s);
            first = (first + 1) % RING;
        }
    }

    void end() throws Exception {
        pass(true);
        queue.put(end);
        System.out.println("[Film] " + shot + " frames, " + late + " turns with nowhere to put one");
        /* The writer may still be reading the ring; it's let go of once a next film would start, or with the game. */
        done.add(this);
    }

    private static final java.util.ArrayList<Film21> done = new java.util.ArrayList<Film21>();

    /** Frees what earlier films used, once they're written. */
    static void tidy() throws Exception {
        for (java.util.Iterator<Film21> it = done.iterator(); it.hasNext();) {
            Film21 f = it.next();
            boolean busy = false;
            for (Shot s : f.ring) busy |= s.state != 0;
            if (busy) continue;
            for (Shot s : f.ring) {
                f.unmap.invoke(null, s.buffer);
                f.delete.invoke(null, s.buffer);
            }
            it.remove();
        }
    }
}
