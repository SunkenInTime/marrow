package com.marrow.hostcore;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;

/**
 * Plays a script of input into the game, a step after another and moving smoothly every frame, to film mods
 * without a person or the system's own pointer. Only with {@code -Dmarrow.puppet=<file>}, vanilla 1.21.1.
 *
 * <p>A line a step: {@code wait s}, {@code key code [s]}, {@code move x y s}, {@code down [button]},
 * {@code up}, {@code click [button]}, {@code scroll n}, {@code type text}, {@code cmd text},
 * {@code look yaw pitch s}, {@code fly x y z s}, {@code ready}, which waits for a file of that name plus
 * {@code .go}, {@code film file} and {@code cut}, {@code time name} and {@code told}, which log how fast the
 * frames between them came,
 * and {@code say text}, which goes to the log. Pointer places are thousandths of the window.
 */
final class Puppet21 {
    interface Events { void push(byte[] record); }

    static Puppet21 fromProperty(Events events) {
        String file = System.getProperty("marrow.puppet");
        return file == null || file.isEmpty() ? null : new Puppet21(Paths.get(file), events);
    }

    private final Path file;
    private final Events events;
    private List<String> steps;
    private int at;
    private boolean fresh = true;
    private double since;
    private float x = 500, y = 500, fromX, fromY;
    private int buttons;
    private int key = -1;
    private double fx, fy, fz, fyaw, fpitch, yaw, pitch, px, py, pz;
    private boolean holdLook, holdPlace;
    private Method setPos, setYaw, setPitch, getX, getY, getZ, getYaw, getPitch, command, motion;
    private Field player, connection, oldYaw, oldPitch, oldX, oldY, oldZ, headYaw, headYawO;
    private int typed;
    private String timing;
    private final long[] times = new long[1 << 16];
    private int frames;
    private long lastFrame;
    /** Nanoseconds the frames being timed spent in each part, and the card's clock as each began and was drawn. */
    private final long[] phases = new long[8];
    private int[] clocks;
    private Method stamp, stamped;
    private String filming;
    private Film21 film;

    private Puppet21(Path file, Events events) {
        this.file = file;
        this.events = events;
    }

    private static Method m(Class<?> c, String name, Class<?>... args) throws Exception {
        for (Class<?> k = c; k != null; k = k.getSuperclass()) {
            try { Method m = k.getDeclaredMethod(name, args); m.setAccessible(true); return m; } catch (NoSuchMethodException e) { /* its parent's */ }
        }
        throw new NoSuchMethodException(name);
    }

    private static Field f(Class<?> c, String name) throws Exception {
        Field f = c.getDeclaredField(name);
        f.setAccessible(true);
        return f;
    }

    private void bind(ClassLoader cl) throws Exception {
        Class<?> e = cl.loadClass("bsr"), l = cl.loadClass("geb"), living = cl.loadClass("btn");
        player = f(cl.loadClass("fgo"), "s");
        connection = f(l, "h");
        command = m(cl.loadClass("fzg"), "c", String.class);
        setPos = m(e, "a_", double.class, double.class, double.class);
        motion = m(e, "n", double.class, double.class, double.class);
        setYaw = m(e, "t", float.class); setPitch = m(e, "u", float.class);
        getX = m(e, "dt"); getY = m(e, "dv"); getZ = m(e, "dz"); getYaw = m(e, "dE"); getPitch = m(e, "dG");
        oldYaw = f(e, "O"); oldPitch = f(e, "P"); oldX = f(e, "L"); oldY = f(e, "M"); oldZ = f(e, "N");
        headYaw = f(living, "ba"); headYawO = f(living, "bb");
    }

    private static double ease(double t) { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); }

    /** Plays on by {@code dt} seconds and writes the pointer and keys over the frame's. Returns whether it's playing. */
    boolean play(Object mc, OffHeapRegion frame, float dt, int width, int height) {
        try {
            if (steps == null) {
                steps = new ArrayList<String>();
                for (String s : Files.readAllLines(file)) if (!s.trim().isEmpty() && !s.startsWith("#")) steps.add(s.trim());
                bind(mc.getClass().getClassLoader());
                /* Whatever else the computer is doing, drawing comes first. */
                Thread.currentThread().setPriority(Thread.MAX_PRIORITY);
            }
            Object self = player.get(mc);
            if (self == null && at == 0) return false; /* it starts once there's someone in the world */
            since += dt;
            int most = 64;
            while (at < steps.size() && most-- > 0) {
                String line = steps.get(at);
                String[] w = line.split("\\s+");
                String rest = line.length() > w[0].length() ? line.substring(w[0].length() + 1) : "";
                boolean first = fresh;
                fresh = false;
                boolean done = true;
                switch (w[0]) {
                    case "wait": done = since >= num(w, 1, 0); break;
                    case "ready": {
                        Path go = Paths.get(file + ".go");
                        done = Files.exists(go);
                        if (first) System.out.println("[Puppet] ready");
                        if (done) Files.delete(go);
                        break;
                    }
                    case "film": filming = w[1]; break;
                    case "cut": filming = null; break;
                    case "time": timing = rest; frames = 0; lastFrame = 0; java.util.Arrays.fill(phases, 0L); elsewhere(); break;
                    case "told": tell(mc); break;
                    case "say": System.out.println("[Puppet] " + rest); break;
                    case "key":
                        key = (int) num(w, 1, 0);
                        done = since >= num(w, 2, 0.12);
                        if (done) key = -1;
                        break;
                    case "move": {
                        if (first) { fromX = x; fromY = y; }
                        double s = num(w, 3, 0.5), t = s <= 0 ? 1 : ease(since / s);
                        x = (float) (fromX + (num(w, 1, 0) - fromX) * t);
                        y = (float) (fromY + (num(w, 2, 0) - fromY) * t);
                        done = since >= s;
                        break;
                    }
                    case "down": buttons |= 1 << (int) num(w, 1, 0); done = since >= 0.05; break;
                    case "up": buttons = 0; done = since >= 0.05; break;
                    case "click":
                        if (since < 0.09) buttons |= 1 << (int) num(w, 1, 0); else buttons = 0;
                        done = since >= 0.16;
                        break;
                    case "scroll": {
                        if (first) {
                            byte[] r = new byte[InputDpiNormalizer.EVENT_RECORD_BYTES];
                            if (InputDpiNormalizer.encodeScrollEvent(0f, (float) num(w, 1, 1), 0, r, 0)) events.push(r);
                        }
                        done = since >= num(w, 2, 0.12);
                        break;
                    }
                    case "type": {
                        if (first) typed = 0;
                        while (typed < rest.length() && since > typed * 0.055) {
                            byte[] r = new byte[InputDpiNormalizer.EVENT_RECORD_BYTES];
                            if (InputDpiNormalizer.encodeCharEvent(rest.charAt(typed), 0, r, 0)) events.push(r);
                            typed++;
                        }
                        done = typed >= rest.length();
                        break;
                    }
                    case "cmd": if (self != null) command.invoke(connection.get(self), rest); break;
                    case "free": holdLook = false; holdPlace = false; break;
                    case "look": {
                        if (self == null) break;
                        if (first) { fyaw = ((Number) getYaw.invoke(self)).doubleValue(); fpitch = ((Number) getPitch.invoke(self)).doubleValue(); }
                        double s = num(w, 3, 1), t = s <= 0 ? 1 : ease(since / s), turn = num(w, 1, 0) - fyaw;
                        turn -= Math.floor((turn + 180) / 360) * 360;
                        yaw = fyaw + turn * t;
                        pitch = fpitch + (num(w, 2, 0) - fpitch) * t;
                        holdLook = true;
                        done = since >= s;
                        break;
                    }
                    case "fly": {
                        if (self == null) break;
                        if (first) { fx = ((Number) getX.invoke(self)).doubleValue(); fy = ((Number) getY.invoke(self)).doubleValue(); fz = ((Number) getZ.invoke(self)).doubleValue(); }
                        double s = num(w, 4, 1), t = s <= 0 ? 1 : ease(since / s);
                        px = fx + (num(w, 1, 0) - fx) * t;
                        py = fy + (num(w, 2, 0) - fy) * t;
                        pz = fz + (num(w, 3, 0) - fz) * t;
                        holdPlace = true;
                        done = since >= s;
                        if (w.length > 5 && !done && at + 1 < steps.size() && steps.get(at + 1).startsWith("look")) {
                            /* flown and turned together: the turn is the next line, over the same time */
                            String[] n = steps.get(at + 1).split("\\s+");
                            if (first) { fyaw = ((Number) getYaw.invoke(self)).doubleValue(); fpitch = ((Number) getPitch.invoke(self)).doubleValue(); }
                            double turn = num(n, 1, 0) - fyaw;
                            turn -= Math.floor((turn + 180) / 360) * 360;
                            yaw = fyaw + turn * t;
                            pitch = fpitch + (num(n, 2, 0) - fpitch) * t;
                            holdLook = true;
                        }
                        break;
                    }
                    default: System.out.println("[Puppet] what is: " + line);
                }
                if (!done) break;
                at++;
                since = 0;
                fresh = true;
                if (at == steps.size()) { System.out.println("[Puppet] done"); holdLook = false; holdPlace = false; buttons = 0; key = -1; }
            }
            if (self != null && holdPlace) {
                setPos.invoke(self, px, py, pz);
                oldX.set(self, px); oldY.set(self, py); oldZ.set(self, pz);
                motion.invoke(self, 0.0, 0.0, 0.0);
            }
            if (self != null && holdLook) {
                setYaw.invoke(self, (float) yaw); setPitch.invoke(self, (float) pitch);
                oldYaw.set(self, (float) yaw); oldPitch.set(self, (float) pitch);
                headYaw.set(self, (float) yaw); headYawO.set(self, (float) yaw);
            }
            if (at >= steps.size()) return false;
            write(frame, width, height);
            return true;
        } catch (Throwable t) {
            System.out.println("[Puppet] stopped: " + t + (t.getCause() != null ? " because " + t.getCause() : ""));
            steps = new ArrayList<String>();
            at = 0;
            return false;
        }
    }

    /** Puts the pointer and keys over the frame's, if a script is playing. */
    void write(OffHeapRegion frame, int width, int height) {
        if (steps == null || at >= steps.size()) return;
        frame.putFloat(HostAbi.HF_MOUSE_X, x * width / 1000f);
        frame.putFloat(HostAbi.HF_MOUSE_Y, y * height / 1000f);
        frame.putInt(HostAbi.HF_MOUSE_BUTTONS, buttons);
        for (int i = 0; i < 8; i++) frame.putLong(HostAbi.HF_KEY_BITMAP + i * 8L, key >= i * 64 && key < i * 64 + 64 ? 1L << (key & 63) : 0L);
    }

    /** How much of the world is loaded, and how much of it is being drawn. */
    private static String seen(Object mc) {
        try {
            ClassLoader cl = mc.getClass().getClassLoader();
            Object level = f(mc.getClass(), "r").get(mc);
            Object chunks = m(cl.loadClass("fzb"), "j").invoke(m(cl.loadClass("fzf"), "i").invoke(level));
            return chunks + " chunks loaded, " + m(cl.loadClass("gex"), "k").invoke(f(mc.getClass(), "f").get(mc)) + " sections drawn";
        } catch (Throwable t) { return "not counted: " + t; }
    }

    private void tell(Object mc) {
        if (timing == null || frames == 0) return;
        long[] t = java.util.Arrays.copyOf(times, frames);
        java.util.Arrays.sort(t);
        long all = 0;
        int slow = 0;
        for (long n : t) { all += n; if (n > 16700000L) slow++; }
        System.out.printf("[Puppet] %s: %d frames, %.0f fps, middle %.1f ms, 99%% under %.1f ms, worst %.1f ms, %d over 16.7 ms%n", timing, frames,
            frames * 1e9 / all, t[frames / 2] / 1e6, t[(int) (frames * 0.99)] / 1e6, t[frames - 1] / 1e6, slow);
        StringBuilder b = new StringBuilder("[Puppet]   a frame:");
        for (int i = 0; i < PHASES.length; i++) b.append(String.format(" %s %.2f", PHASES[i], phases[i] / 1e6 / frames));
        try {
            long card = 0;
            int n = clocks == null ? 0 : Math.min(frames, clocks.length / 2) - 1;
            for (int i = 0; i < n; i++) card += (Long) stamped.invoke(null, clocks[i * 2 + 1], 0x8866) - (Long) stamped.invoke(null, clocks[i * 2], 0x8866);
            if (n > 0) b.append(String.format(", card %.2f", card / 1e6 / n));
        } catch (Throwable e) { b.append(", card: ").append(e); }
        System.out.println(b.append(" ms; the rest of the computer used ").append(elsewhere()).append("%; ").append(seen(mc)));
        timing = null;
    }

    /** Percent of the processor used by everything but the game since the last call. */
    private static long elsewhere() {
        java.lang.management.OperatingSystemMXBean os = java.lang.management.ManagementFactory.getOperatingSystemMXBean();
        if (!(os instanceof com.sun.management.OperatingSystemMXBean)) return -1;
        com.sun.management.OperatingSystemMXBean o = (com.sun.management.OperatingSystemMXBean) os;
        return Math.round((o.getSystemCpuLoad() - o.getProcessCpuLoad()) * 100);
    }

    private static final String[] PHASES = {"tick", "ingest", "world", "hud", "swap", "dirty", "other"};

    /** What part of the script is being timed, or null. */
    String timing() { return timing; }

    /** As a frame begins: what the last one spent where. */
    void began(ClassLoader cl, long... spent) {
        if (timing == null) return;
        for (int i = 0; i < spent.length; i++) phases[i] += spent[i];
        stamp(cl, 0);
    }

    /** Asking for the card's clock can hold the driver up, by a millisecond a frame on NVIDIA, so only when it's wanted. */
    private static final boolean CARD = Boolean.getBoolean("marrow.puppet.card");

    private void stamp(ClassLoader cl, int end) {
        if (!CARD) return;
        try {
            if (clocks == null) {
                Class<?> g = cl.loadClass("org.lwjgl.opengl.GL33C");
                stamp = g.getMethod("glQueryCounter", int.class, int.class);
                stamped = g.getMethod("glGetQueryObjecti64", int.class, int.class);
                int[] ids = new int[1 << 13];
                g.getMethod("glGenQueries", int[].class).invoke(null, (Object) ids);
                clocks = ids;
            }
            if (frames * 2 + end < clocks.length) stamp.invoke(null, clocks[frames * 2 + end], 0x8E28);
        } catch (Throwable t) { System.out.println("[Puppet] no clock: " + t); clocks = new int[0]; }
    }

    /** Once a frame, when it's drawn. */
    void drawn(Object mc, int width, int height) {
        if (timing != null) {
            stamp(mc.getClass().getClassLoader(), 1);
            long now = System.nanoTime();
            if (lastFrame != 0 && frames < times.length) times[frames++] = now - lastFrame;
            lastFrame = now;
        }
        try {
            if (film == null && filming != null) { Film21.tidy(); film = new Film21(mc.getClass().getClassLoader(), filming, width, height, 60, System.getProperty("marrow.film", "-vf vflip,format=yuv420p -c:v libx264 -preset veryfast -crf 16")); }
            if (film != null && filming == null) { film.end(); film = null; }
            if (film != null) film.frame();
        } catch (Throwable t) {
            System.out.println("[Film] stopped: " + t + (t.getCause() != null ? " because " + t.getCause() : ""));
            filming = null;
            film = null;
        }
    }

    private static double num(String[] w, int i, double other) { return i < w.length ? Double.parseDouble(w[i]) : other; }
}
