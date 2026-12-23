package com.marrow.hostcore;

import java.awt.image.BufferedImage;
import java.io.InputStream;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Optional;
import java.util.Set;
import javax.imageio.ImageIO;

/**
 * What the client can see that the frame doesn't carry, for mods that draw maps and radars: which world this
 * is, its time and biome, and everything alive nearby, once a tick, as text in the config key
 * {@code client.scene}. Vanilla 1.21.1 only, by its published names. Read with {@code Core.cfg_get_str}.
 *
 * <p>Lines, their fields split by tabs: {@code w} world key, dimension, its folder, day time, biome, game mode,
 * permission level, seed or empty, roof, coordinate scale, name, bed; {@code e} id, type, kind (0 hostile, 1 neutral,
 * 2 passive, 3 player, 4 item, 5 other), x, y, z, last x, y, z, yaw, health, name if it has one, flags (1 self,
 * 2 invisible, 4 sneaking or hidden).
 *
 * <p>A mob's face is 8 by 8 pixels cut from its texture, sent once as hex ABGR in {@code client.face.<type>}.
 */
final class ClientScene21 {
    /** Texture, then where the face is on it and how big the texture is meant to be; more of them lie on top. */
    private static final Map<String, String> FACES = new HashMap<String, String>();

    static {
        String[] all = {
            "zombie=zombie/zombie:8,8,8,8:64x64", "husk=zombie/husk:8,8,8,8:64x64", "drowned=zombie/drowned:8,8,8,8:64x64;zombie/drowned_outer_layer:8,8,8,8:64x64",
            "skeleton=skeleton/skeleton:8,8,8,8:64x32", "stray=skeleton/stray:8,8,8,8:64x32;skeleton/stray_overlay:8,8,8,8:64x32", "wither_skeleton=skeleton/wither_skeleton:8,8,8,8:64x32", "bogged=skeleton/bogged:8,8,8,8:64x32",
            "creeper=creeper/creeper:8,8,8,8:64x32", "spider=spider/spider:40,12,8,8:64x32;spider_eyes:40,12,8,8:64x32", "cave_spider=spider/cave_spider:40,12,8,8:64x32;spider_eyes:40,12,8,8:64x32",
            "enderman=enderman/enderman:8,8,8,8:64x32;enderman/enderman_eyes:8,8,8,8:64x32", "witch=witch:8,8,8,10:64x128", "slime=slime/slime:8,8,8,8:64x32", "magma_cube=slime/magmacube:8,8,8,8:64x32",
            "blaze=blaze:8,8,8,8:64x32", "ghast=ghast/ghast:16,16,16,16:64x32", "piglin=piglin/piglin:8,8,10,8:64x64", "piglin_brute=piglin/piglin_brute:8,8,10,8:64x64", "zombified_piglin=piglin/zombified_piglin:8,8,10,8:64x64",
            "hoglin=hoglin/hoglin:80,20,14,6:128x64", "zoglin=hoglin/zoglin:80,20,14,6:128x64", "phantom=phantom:7,10,7,3:64x64;phantom_eyes:7,10,7,3:64x64", "guardian=guardian:16,16,12,12:64x64", "elder_guardian=guardian_elder:16,16,12,12:64x64",
            "silverfish=silverfish:2,2,3,2:64x32", "endermite=endermite:2,2,4,3:64x32", "shulker=shulker/shulker:6,58,6,6:64x64", "vindicator=illager/vindicator:8,8,8,10:64x64", "evoker=illager/evoker:8,8,8,10:64x64", "pillager=illager/pillager:8,8,8,10:64x64", "illusioner=illager/illusioner:8,8,8,10:64x64",
            "vex=illager/vex:5,5,5,5:32x32", "ravager=illager/ravager:16,16,16,20:128x128", "warden=warden/warden:10,42,16,16:128x128", "breeze=breeze/breeze:4,32,8,8:128x128;breeze/breeze_eyes:4,32,8,8:128x128", "zombie_villager=zombie_villager/zombie_villager:8,8,8,10:64x64", "wither=wither/wither:8,8,8,8:64x64", "ender_dragon=enderdragon/dragon:128,46,16,16:256x256", "giant=zombie/zombie:8,8,8,8:64x64",
            "pig=pig/pig:8,8,8,8:64x32;pig/pig:17,17,4,3:64x32@2,4,4,3", "cow=cow/cow:6,6,8,8:64x32", "mooshroom=cow/red_mooshroom:6,6,8,8:64x32", "sheep=sheep/sheep:8,8,6,6:64x32", "chicken=chicken:3,3,4,6:64x32;chicken:16,2,4,2:64x32@0,2,4,2", "rabbit=rabbit/brown:37,5,5,4:64x32",
            "horse=horse/horse_brown:7,20,6,5:64x64", "donkey=horse/donkey:7,20,6,5:64x64", "mule=horse/mule:7,20,6,5:64x64", "skeleton_horse=horse/horse_skeleton:7,20,6,5:64x64", "zombie_horse=horse/horse_zombie:7,20,6,5:64x64", "llama=llama/creamy:6,20,8,8:128x64", "trader_llama=llama/creamy:6,20,8,8:128x64", "camel=camel/camel:66,30,7,8:128x128",
            "wolf=wolf/wolf:4,4,6,6:64x32;wolf/wolf:4,14,3,3:64x32@1,3,3,3", "cat=cat/tabby:5,5,5,4:64x32;cat/tabby:2,26,3,2:64x32@1,2,3,2", "ocelot=cat/ocelot:5,5,5,4:64x32;cat/ocelot:2,26,3,2:64x32@1,2,3,2", "fox=fox/fox:7,11,8,6:48x32", "panda=panda/panda:9,15,13,10:64x64", "polar_bear=bear/polarbear:7,7,7,7:128x64", "parrot=parrot/parrot_red_blue:4,4,2,3:32x32", "bat=bat:2,9,4,3:32x32",
            "squid=squid/squid:12,12,12,16:64x32", "glow_squid=squid/glow_squid:12,12,12,16:64x32", "dolphin=dolphin:6,6,8,7:64x64", "turtle=turtle/big_sea_turtle:9,6,6,5:128x64", "cod=fish/cod:14,3,2,4:32x32", "salmon=fish/salmon:25,3,2,4:32x32", "pufferfish=fish/pufferfish:8,8,8,8:32x32", "tropical_fish=fish/tropical_a:8,6,2,3:32x32", "tadpole=tadpole/tadpole:2,2,3,2:16x16", "axolotl=axolotl/axolotl_lucy:5,6,8,5:64x64", "frog=frog/temperate_frog:32,15,7,5:48x48",
            "bee=bee/bee:10,10,7,7:64x64", "goat=goat/goat:44,56,5,7:64x64", "allay=allay/allay:5,5,5,5:32x32", "sniffer=sniffer/sniffer:21,42,13,18:192x192", "armadillo=armadillo:46,40,3,5:64x64", "strider=strider/strider:16,16,16,14:64x128",
            "villager=villager/villager:8,8,8,10:64x64;villager/villager:26,2,2,4:64x64@3,6,2,4", "wandering_trader=wandering_trader:8,8,8,10:64x64;wandering_trader:26,2,2,4:64x64@3,6,2,4", "iron_golem=iron_golem/iron_golem:8,8,8,10:128x128;iron_golem/iron_golem:26,2,2,4:128x128@3,6,2,4", "snow_golem=snow_golem:8,8,8,8:64x64",
            "player=player/wide/steve:8,8,8,8:64x64;player/wide/steve:40,8,8,8:64x64"
        };
        for (String s : all) FACES.put(s.substring(0, s.indexOf('=')), s.substring(s.indexOf('=') + 1));
    }

    interface Sink { void set(String key, String value); }

    private final Sink sink;
    private boolean broken;
    private boolean ready;
    /** Counts what was sent, so a mod can tell there's news without reading it all. */
    private int ticks;
    private final Set<String> sentFaces = new HashSet<String>();
    private final Map<Object, String> types = new HashMap<Object, String>();
    private Object worldOf;
    private String worldKey = "";
    private String worldName = "";
    private String seed = "";
    private String bed = "";

    private Field fLevel, fPlayer, fGameMode, fIp, fXo, fYo, fZo, fRoot, fRenderer;
    private Method mFov, mCamera, mServer, mServerData, mEntities, mDimension, mLocation, mDayTime, mBiome, mUnwrap, mDimType, mCeiling, mScale, mType, mId, mX, mY, mZ, mYaw, mHead, mName, mInvisible, mCustom, mBlockPos, mKey, mCategory, mHealth, mSleepPos, mGetString, mPath, mOverworld, mSeed, mMode, mModeName, mPerm, mResources, mOpen, mParse, mPosX, mPosY, mPosZ, mData, mLevelName, mDead;
    private Class<?> cLiving, cItem, cNeutral, cEnemy, cPlayer;

    ClientScene21(Sink sink) { this.sink = sink; }

    private static Method m(Class<?> c, String name, Class<?>... args) throws Exception {
        for (Class<?> k = c; k != null; k = k.getSuperclass()) {
            try {
                Method m = k.getDeclaredMethod(name, args);
                m.setAccessible(true);
                return m;
            } catch (NoSuchMethodException e) {
                for (Class<?> i : k.getInterfaces()) {
                    try { return m(i, name, args); } catch (NoSuchMethodException none) { /* the next one */ }
                }
            }
        }
        throw new NoSuchMethodException(c.getName() + "." + name);
    }

    private static Field f(Class<?> c, String name) throws Exception {
        Field f = c.getDeclaredField(name);
        f.setAccessible(true);
        return f;
    }

    private void bind(ClassLoader cl) throws Exception {
        Class<?> mc = cl.loadClass("fgo"), level = cl.loadClass("dcw"), entity = cl.loadClass("bsr"), type = cl.loadClass("bsx"), server = cl.loadClass("net.minecraft.server.MinecraftServer");
        fLevel = f(mc, "r"); fPlayer = f(mc, "s"); fGameMode = f(mc, "q");
        mServer = m(mc, "V"); mServerData = m(mc, "S"); mResources = m(mc, "ab");
        mEntities = m(cl.loadClass("fzf"), "e");
        mDimension = m(level, "af"); mLocation = m(cl.loadClass("akq"), "a"); mDayTime = m(level, "aa"); mDimType = m(level, "D_");
        mBiome = m(cl.loadClass("dcz"), "t", cl.loadClass("jd")); mUnwrap = m(cl.loadClass("jm"), "e");
        mCeiling = m(cl.loadClass("dwy"), "h"); mScale = m(cl.loadClass("dwy"), "k");
        mType = m(entity, "am"); mId = m(entity, "an"); mX = m(entity, "dt"); mY = m(entity, "dv"); mZ = m(entity, "dz"); mYaw = m(entity, "dE"); mHead = m(entity, "ct"); mName = m(entity, "ah"); mInvisible = m(entity, "ci"); mCustom = m(entity, "ai"); mBlockPos = m(entity, "do");
        fXo = f(entity, "L"); fYo = f(entity, "M"); fZo = f(entity, "N");
        mKey = m(type, "a", type); mCategory = m(type, "f");
        cLiving = cl.loadClass("btn"); cItem = cl.loadClass("cjh"); cNeutral = cl.loadClass("btt"); cEnemy = cl.loadClass("cjv"); cPlayer = cl.loadClass("cmx");
        mHealth = m(cLiving, "ew"); mSleepPos = m(cLiving, "fF"); mDead = m(cLiving, "ex");
        mGetString = m(cl.loadClass("wz"), "getString");
        fRoot = f(cl.loadClass("erd"), "l"); mPath = m(server, "a", cl.loadClass("erd")); mOverworld = m(server, "I"); mSeed = m(cl.loadClass("aqu"), "C"); mData = m(server, "bb"); mLevelName = m(cl.loadClass("erl"), "e");
        fIp = f(cl.loadClass("fzt"), "b");
        mMode = m(cl.loadClass("fzo"), "j"); mModeName = m(cl.loadClass("dct"), "b"); mPerm = m(cl.loadClass("geb"), "G");
        mOpen = m(cl.loadClass("auh"), "open", cl.loadClass("akr")); mParse = m(cl.loadClass("akr"), "a", String.class);
        fRenderer = f(mc, "j");
        mCamera = m(cl.loadClass("ges"), "l");
        for (Method o : cl.loadClass("ges").getDeclaredMethods()) {
            Class<?>[] a = o.getParameterTypes();
            if (o.getName().equals("a") && o.getReturnType() == double.class && a.length == 3 && a[1] == float.class && a[2] == boolean.class) { o.setAccessible(true); mFov = o; }
        }
        Class<?> v = cl.loadClass("kh");
        mPosX = m(v, "u"); mPosY = m(v, "v"); mPosZ = m(v, "w");
        ready = true;
    }

    void tick(Object mc) {
        if (broken || mc == null) return;
        try {
            if (!ready) bind(mc.getClass().getClassLoader());
            Object level = fLevel.get(mc), self = fPlayer.get(mc);
            if (level == null || self == null) {
                if (worldOf != null) { worldOf = null; sink.set("client.scene", ""); sink.set("client.tick", Integer.toString(++ticks)); }
                return;
            }
            if (worldOf == null) {
                worldOf = level;
                bed = "";
                Object server = mServer.invoke(mc);
                if (server != null) {
                    Path save = ((Path) mPath.invoke(server, fRoot.get(null))).toAbsolutePath().normalize();
                    worldKey = key("singleplayer", String.valueOf(save.getFileName()));
                    worldName = String.valueOf(mLevelName.invoke(mData.invoke(server)));
                    seed = String.valueOf(mSeed.invoke(mOverworld.invoke(server)));
                } else {
                    Object data = mServerData.invoke(mc);
                    String ip = data == null ? "unknown" : String.valueOf(fIp.get(data));
                    worldKey = key("server", ip);
                    worldName = ip;
                    seed = "";
                }
            }
            StringBuilder s = new StringBuilder(4096);
            String dim = String.valueOf(mLocation.invoke(mDimension.invoke(level)));
            Object at = mBlockPos.invoke(self), type = mDimType.invoke(level);
            Object biome = ((Optional<?>) mUnwrap.invoke(mBiome.invoke(level, at))).orElse(null);
            Object slept = ((Optional<?>) mSleepPos.invoke(self)).orElse(null);
            if (slept != null) bed = dim + "," + mPosX.invoke(slept) + "," + mPosY.invoke(slept) + "," + mPosZ.invoke(slept);
            s.append("w\t").append(worldKey).append('\t').append(dim).append('\t').append(key("dim", dim)).append('\t').append(mDayTime.invoke(level)).append('\t')
                .append(biome == null ? "" : mLocation.invoke(biome)).append('\t').append(mModeName.invoke(mMode.invoke(fGameMode.get(mc)))).append('\t')
                .append(mPerm.invoke(self)).append('\t').append(seed).append('\t').append(Boolean.TRUE.equals(mCeiling.invoke(type)) ? 1 : 0).append('\t')
                .append(mScale.invoke(type)).append('\t').append(clean(worldName)).append('\t').append(bed).append('\t').append(mHealth.invoke(self)).append('\t').append(mFov.invoke(fRenderer.get(mc), mCamera.invoke(fRenderer.get(mc)), 1.0f, true)).append('\n');
            int n = 0;
            for (Object e : (Iterable<?>) mEntities.invoke(level)) {
                if (n >= 400) break;
                boolean me = e == self, living = cLiving.isInstance(e), item = cItem.isInstance(e);
                if (!living && !item || living && !me && Boolean.TRUE.equals(mDead.invoke(e))) continue;
                Object t = mType.invoke(e);
                String id = types.get(t);
                if (id == null) { id = String.valueOf(mKey.invoke(null, t)); types.put(t, id); }
                if (id.endsWith("armor_stand")) continue;
                int kind = item ? 4 : cPlayer.isInstance(e) ? 3 : cNeutral.isInstance(e) ? 1 : cEnemy.isInstance(e) ? 0 : 2;
                boolean named = kind == 3 || Boolean.TRUE.equals(mCustom.invoke(e));
                s.append("e\t").append(mId.invoke(e)).append('\t').append(id).append('\t').append(kind);
                num(s, mX.invoke(e)); num(s, mY.invoke(e)); num(s, mZ.invoke(e));
                num(s, fXo.get(e)); num(s, fYo.get(e)); num(s, fZo.get(e));
                num(s, living ? mHead.invoke(e) : mYaw.invoke(e));
                num(s, living ? mHealth.invoke(e) : 0f);
                s.append('\t').append(named ? clean(String.valueOf(mGetString.invoke(mName.invoke(e)))) : "").append('\t')
                    .append((me ? 1 : 0) | (Boolean.TRUE.equals(mInvisible.invoke(e)) ? 2 : 0)).append('\n');
                n++;
                if (!item && sentFaces.add(id)) face(mc, id);
            }
            sink.set("client.scene", s.toString());
            sink.set("client.tick", Integer.toString(++ticks));
        } catch (Throwable t) {
            broken = true;
            System.out.println("[Marrow] client.scene stopped: " + t + (t.getCause() != null ? " because " + t.getCause() : ""));
        }
    }

    /** The folder name Diorama gives a world or dimension. */
    private static String key(String kind, String identity) throws Exception {
        String clean = identity.toLowerCase(java.util.Locale.ROOT).replaceAll("[^a-z0-9._-]+", "_");
        byte[] digest = java.security.MessageDigest.getInstance("SHA-256").digest((kind + ":" + identity).getBytes("UTF-8"));
        return kind + "-" + (clean.isEmpty() ? "unnamed" : clean) + "-" + String.format("%02x%02x%02x%02x", digest[0] & 255, digest[1] & 255, digest[2] & 255, digest[3] & 255);
    }

    private static void num(StringBuilder s, Object v) {
        long k = Math.round(((Number) v).doubleValue() * 1000.0);
        s.append('\t');
        if (k < 0) { s.append('-'); k = -k; }
        s.append(k / 1000).append('.');
        long r = k % 1000;
        if (r < 100) s.append('0');
        if (r < 10) s.append('0');
        s.append(r);
    }

    private static String clean(String s) { return s.replace('\t', ' ').replace('\n', ' '); }

    private void face(Object mc, String id) {
        String recipe = FACES.get(id.substring(id.indexOf(':') + 1));
        if (recipe == null || !id.startsWith("minecraft:")) return;
        try {
            BufferedImage out = new BufferedImage(8, 8, BufferedImage.TYPE_INT_ARGB);
            for (String part : recipe.split(";")) {
                String[] p = part.split(":");
                String[] to = p[2].contains("@") ? p[2].substring(p[2].indexOf('@') + 1).split(",") : null;
                String size = to != null ? p[2].substring(0, p[2].indexOf('@')) : p[2];
                String[] r = p[1].split(",");
                InputStream in = (InputStream) mOpen.invoke(mResources.invoke(mc), mParse.invoke(null, "minecraft:textures/entity/" + p[0] + ".png"));
                BufferedImage img;
                try { img = ImageIO.read(in); } finally { in.close(); }
                double k = img.getWidth() / Double.parseDouble(size.substring(0, size.indexOf('x')));
                int fw = Integer.parseInt(r[2]), fh = Integer.parseInt(r[3]);
                int tw = to == null ? 8 : Integer.parseInt(to[2]), th = to == null ? 8 : Integer.parseInt(to[3]), tx = to == null ? 0 : Integer.parseInt(to[0]), ty = to == null ? 0 : Integer.parseInt(to[1]);
                for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) {
                    int sx = (int) ((Integer.parseInt(r[0]) + (x + 0.5) * fw / tw) * k), sy = (int) ((Integer.parseInt(r[1]) + (y + 0.5) * fh / th) * k);
                    if (sx >= img.getWidth() || sy >= img.getHeight() || tx + x > 7 || ty + y > 7) continue;
                    int c = img.getRGB(sx, sy);
                    if ((c >>> 24) > 100) out.setRGB(tx + x, ty + y, c | 0xFF000000);
                }
            }
            StringBuilder hex = new StringBuilder(512);
            for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
                int c = out.getRGB(x, y);
                hex.append(String.format("%08x", (c & 0xFF00FF00) | ((c & 0xFF) << 16) | ((c >> 16) & 0xFF)));
            }
            sink.set("client.face." + id, hex.toString());
        } catch (Throwable t) {
            System.out.println("[Marrow] no face for " + id + ": " + t);
        }
    }
}
