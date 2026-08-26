package com.nttdocomo.ui;

import com.nttdocomo.ui.graphics3d.DrawableObject3D;
import com.nttdocomo.ui.graphics3d.Fog;
import com.nttdocomo.ui.graphics3d.Graphics3D;
import com.nttdocomo.ui.util3d.Transform;

/** DoJa drawing facade backed by the MIDP/NDS framebuffer. */
public final class Graphics implements Graphics3D, com.nttdocomo.opt.ui.j3d.Graphics3D {
    public static final int BLACK = 0;
    public static final int BLUE = 1;
    public static final int LIME = 2;
    public static final int AQUA = 3;
    public static final int RED = 4;
    public static final int FUCHSIA = 5;
    public static final int YELLOW = 6;
    public static final int WHITE = 7;
    public static final int GRAY = 8;
    public static final int NAVY = 9;
    public static final int GREEN = 10;
    public static final int TEAL = 11;
    public static final int MAROON = 12;
    public static final int PURPLE = 13;
    public static final int OLIVE = 14;
    public static final int SILVER = 15;

    public static final int FLIP_NONE = 0;
    public static final int FLIP_HORIZONTAL = 1;
    public static final int FLIP_VERTICAL = 2;
    public static final int FLIP_ROTATE_180 = 3;
    public static final int FLIP_ROTATE_90 = 4;
    public static final int FLIP_ROTATE_90_HORIZONTAL = 5;
    public static final int FLIP_ROTATE_90_VERTICAL = 6;
    public static final int FLIP_ROTATE_270 = 7;

    private final javax.microedition.lcdui.Graphics midp;
    private final Canvas owner;
    private final Image imageOwner;
    private final int width;
    private final int height;
    private Font font = Font.getFont(Font.FACE_SYSTEM | Font.STYLE_PLAIN | Font.SIZE_TINY);
    private int color;
    private int lockDepth;
    private boolean presentPending;
    private int flipMode;
    private boolean pictoColorEnabled;
    private Fog fog;
    private Transform transform;

    // Legacy DoJa/Mascot Capsule J3D state (Monster Hunter SH904i path).
    private com.nttdocomo.opt.ui.j3d.AffineTrans legacyView = new com.nttdocomo.opt.ui.j3d.AffineTrans();
    private com.nttdocomo.opt.ui.j3d.Texture[] legacyTextures;
    private int legacyTexture = -1;
    private int legacyCenterX = 120, legacyCenterY = 160;
    private int legacyClipX = 0, legacyClipY = 0, legacyClipW = 240, legacyClipH = 320;
    private int legacyNear = 1, legacyFar = 4096, legacyAngle = 512, legacyAmbient = 4096;
    private boolean legacyLight, legacySemi, legacySphere;
    private boolean legacyInit;
    private boolean legacyNativeInit;
    /* v82: Monster Hunter uses different Graphics instances for its legacy J3D
       surface and its Canvas/direct-present surface.  Per-instance legacyInit
       therefore cannot decide whether a 2D present should tick the gameplay 3D. */
    private static boolean legacy3DGlobal;
    private final nds.doja.Software3DRenderer renderer3d;

    Graphics(javax.microedition.lcdui.Graphics graphics, Canvas canvas, int w, int h) {
        this(graphics, canvas, null, w, h);
    }

    Graphics(javax.microedition.lcdui.Graphics graphics, Canvas canvas, Image image, int w, int h) {
        if (graphics == null) throw new NullPointerException();
        midp = graphics;
        owner = canvas;
        imageOwner = image;
        width = w;
        height = h;
        renderer3d = new nds.doja.Software3DRenderer(midp, w, h);
        clearClip();
    }

    public void lock() {
        lockDepth++;
    }

    private static int directPresentFrames;
    private static boolean directPresentNotice;

    public void unlock(boolean flush) {
        if (flush) presentPending = true;
        if (lockDepth > 0) lockDepth--;

        /* v69: DoJa direct-graphics compatibility. Monster Hunter renders the
         * complete 240x320 frame into an off-screen Image, copies that Image
         * to Canvas.getGraphics(), then closes the outer lock with
         * unlock(false). Its paint(Graphics) method is intentionally empty.
         *
         * On a real handset, closing the direct-graphics lock still makes the
         * finished back buffer visible; the boolean is not a permission to
         * keep the finished Canvas buffer hidden forever. The old bridge only
         * presented when it saw true, which left this title on the debug
         * console even though the game loop had reached J3D.
         *
         * Only Canvas-backed Graphics objects are presented here. Image-backed
         * Graphics (owner == null) stay off-screen, so model/texture scratch
         * buffers are not accidentally published. */
        if (lockDepth == 0 && owner != null) {
            presentPending = false;
            presentOwner();
            directPresentFrames++;
            if (!flush && !directPresentNotice) {
                directPresentNotice = true;
                System.out.println("GFX DIRECT: unlock(false) present");
             } else if ((directPresentFrames % 1200) == 0) {
                System.out.print("GFX HB121: present frame ");
                System.out.println(directPresentFrames);
            }
        }
    }

    public void dispose() {
        lockDepth = 0;
        presentPending = false;
    }

    public void setOrigin(int x, int y) {
        midp.translate(x - midp.getTranslateX(), y - midp.getTranslateY());
    }

    public void clearClip() {
        int tx = midp.getTranslateX();
        int ty = midp.getTranslateY();
        midp.setClip(-tx, -ty, width, height);
    }

    public void clipRect(int x, int y, int w, int h) {
        midp.clipRect(x, y, w, h);
    }

    public void setClip(int x, int y, int w, int h) {
        midp.setClip(x, y, w, h);
    }

    public void setColor(int rgb) {
        color = rgb & 0x00FFFFFF;
        midp.setColor(color);
    }

    public int getColor() {
        return color;
    }

    /**
     * DoJa 2.0+ pictogram color control.  Our bitmap/SJIS font path already
     * renders glyphs using the current Graphics color, so the compatibility
     * backend only needs to retain the flag.  Monster Hunter enables it once
     * during startup.
     */
    public void setPictoColorEnabled(boolean enabled) {
        pictoColorEnabled = enabled;
    }

    /** Internal diagnostic accessor; not part of the public DoJa API. */
    public boolean _isPictoColorEnabled() {
        return pictoColorEnabled;
    }

    public void setFont(Font value) {
        if (value != null) font = value;
    }

    public void setFlipMode(int mode) {
        if (mode < FLIP_NONE || mode > FLIP_ROTATE_270) {
            throw new IllegalArgumentException("flip mode");
        }
        flipMode = mode;
    }

    public int getFlipMode() {
        return flipMode;
    }

    public void fillRect(int x, int y, int w, int h) {
        if (owner != null && legacyPendingHardwareFrames > 0 && x == 0 && y == 0 && w == width && h == height &&
            (color == 0x000000 || color == 0xFFFFFF || color == 0xC0C0C0 || color == 0xCCCCCC)) {
            if (legacyClearSkipCount < 6) {
                legacyClearSkipCount++;
                System.out.println("PLAY169 BYTECODE skip full clear");
            }
            markOwner();
            return;
        }
        midp.fillRect(x, y, w, h);
        markOwner();
    }

    public void drawRect(int x, int y, int w, int h) {
        midp.drawRect(x, y, w, h);
        markOwner();
    }

    public void drawLine(int x1, int y1, int x2, int y2) {
        midp.drawLine(x1, y1, x2, y2);
        markOwner();
    }

    /**
     * DoJa polygon fill compatibility.  Monster Hunter currently calls this
     * with three vertices, which maps exactly to the MIDP/NDS triangle path.
     * Larger convex polygons are triangulated as a fan.
     */
    public void fillPolygon(int[] xPoints, int[] yPoints, int nPoints) {
        if (xPoints == null || yPoints == null) throw new NullPointerException();
        if (nPoints < 0 || nPoints > xPoints.length || nPoints > yPoints.length)
            throw new IllegalArgumentException("polygon count");
        if (nPoints < 3) return;
        int x0 = xPoints[0];
        int y0 = yPoints[0];
        for (int i = 1; i + 1 < nPoints; i++) {
            midp.fillTriangle(x0, y0, xPoints[i], yPoints[i],
                xPoints[i + 1], yPoints[i + 1]);
        }
        markOwner();
    }

    public void drawString(String text, int x, int y) {
        if (text != null) {
            font.drawString(this, text, x, y);
            markOwner();
        }
    }

    public void drawImage(Image image, int x, int y) {
        if (image == null) return;
        if (owner != null && image._isLegacy3DHardwareBacked() &&
            (legacyCompose3DTraceCount < 6 || (legacyCompose3DTraceCount % 120) == 0)) {
            legacyCompose3DTraceCount++;
            System.out.print("PLAY169 COMPOSE3D#");System.out.print(legacyCompose3DTraceCount);
            System.out.print(" full dst=");System.out.print(x);System.out.print(",");System.out.print(y);
            System.out.print(" wh=");System.out.print(image.getWidth());System.out.print("x");System.out.print(image.getHeight());
            System.out.print(" gp=");System.out.print(legacyGameplaySeen?1:0);
            System.out.print(" fc=");System.out.print(legacyFigureCallTraceCount);
            System.out.print(" fr=");System.out.println(legacyFigureRoutedCount);
        }
        if (owner != null && legacyShouldBypassBlankCompose(image)) {
            if (legacyBlankComposeSkipCount < 8) {
                legacyBlankComposeSkipCount++;
                System.out.println("PLAY169 BYTECODE skip blank 240x320 compose");
            }
            legacyPendingHardwareFrames = 0;
            legacyPendingHardwareImage = null;
            markOwner();
            return;
        }
        int alpha = image._alpha();
        if (alpha <= 0) return;
        boolean nativeAlpha = alpha < 255 && !image._hasSoftwareColorKey();
        javax.microedition.lcdui.Image src = nativeAlpha
            ? image._baseDisplayImage() : image._displayImage();
        int anchor = javax.microedition.lcdui.Graphics.TOP |
            javax.microedition.lcdui.Graphics.LEFT;
        if (flipMode == FLIP_NONE) {
            if (nativeAlpha) nds.doja.FastPath.drawImageAlpha(midp, src, x, y, 0, alpha);
            else midp.drawImage(src, x, y, anchor);
        } else {
            if (nativeAlpha) {
                nds.doja.FastPath.drawImageAlpha(midp, src, x, y,
                    midpTransform(flipMode), alpha);
            } else {
                midp.drawRegion(src, 0, 0, src.getWidth(), src.getHeight(),
                    midpTransform(flipMode), x, y, anchor);
            }
        }
        if (legacyPendingHardwareFrames > 0) legacyPendingHardwareFrames--;
        if(owner != null && legacyGameplaySeen && legacyGameplayHardwareImage != null && image == legacyGameplayHardwareImage){
            noteLegacyGameplayCompose(image,"full");
        }
        markOwner();
    }

    public void drawImage(Image image, int x, int y, int sx, int sy, int w, int h) {
        if (image == null || w <= 0 || h <= 0) return;
        if (owner != null && image._isLegacy3DHardwareBacked() &&
            (legacyCompose3DTraceCount < 6 || (legacyCompose3DTraceCount % 120) == 0)) {
            legacyCompose3DTraceCount++;
            System.out.print("PLAY169 COMPOSE3D#");System.out.print(legacyCompose3DTraceCount);
            System.out.print(" region dst=");System.out.print(x);System.out.print(",");System.out.print(y);
            System.out.print(" src=");System.out.print(sx);System.out.print(",");System.out.print(sy);
            System.out.print(" ");System.out.print(w);System.out.print("x");System.out.print(h);
            System.out.print(" gp=");System.out.print(legacyGameplaySeen?1:0);
            System.out.print(" fc=");System.out.print(legacyFigureCallTraceCount);
            System.out.print(" fr=");System.out.println(legacyFigureRoutedCount);
        }
        if (owner != null && legacyShouldBypassBlankCompose(image)) {
            if (legacyBlankComposeSkipCount < 8) {
                legacyBlankComposeSkipCount++;
                System.out.println("PLAY169 BYTECODE skip blank region compose");
            }
            legacyPendingHardwareFrames = 0;
            legacyPendingHardwareImage = null;
            markOwner();
            return;
        }

        int alpha = image._alpha();
        if (alpha <= 0) return;

        /*
         * DoJa titles commonly use sprite atlases with source rectangles that
         * touch or slightly cross the physical bitmap edge.  Real DoJa
         * implementations clip those draws.  MIDP drawRegion(), however,
         * throws IllegalArgumentException for any out-of-bounds source pixel.
         *
         * v56 clips the source rectangle before entering MIDP.  Destination
         * compensation is transform-aware so a clipped flipped/rotated sprite
         * remains in the same logical place instead of visibly jumping.
         */
        int srcWidth = image.getWidth();
        int srcHeight = image.getHeight();
        int left = sx < 0 ? -sx : 0;
        int top = sy < 0 ? -sy : 0;
        int right = sx + w > srcWidth ? sx + w - srcWidth : 0;
        int bottom = sy + h > srcHeight ? sy + h - srcHeight : 0;

        if (left + right >= w || top + bottom >= h) return;

        if (left != 0 || top != 0 || right != 0 || bottom != 0) {
            switch (flipMode) {
                case FLIP_HORIZONTAL:
                    x += right;
                    y += top;
                    break;
                case FLIP_VERTICAL:
                    x += left;
                    y += bottom;
                    break;
                case FLIP_ROTATE_180:
                    x += right;
                    y += bottom;
                    break;
                case FLIP_ROTATE_90:
                    x += bottom;
                    y += left;
                    break;
                case FLIP_ROTATE_90_HORIZONTAL:
                    x += bottom;
                    y += right;
                    break;
                case FLIP_ROTATE_90_VERTICAL:
                    x += top;
                    y += left;
                    break;
                case FLIP_ROTATE_270:
                    x += top;
                    y += right;
                    break;
                default:
                    x += left;
                    y += top;
                    break;
            }
            sx += left;
            sy += top;
            w -= left + right;
            h -= top + bottom;
        }

        boolean nativeAlpha = alpha < 255 && !image._hasSoftwareColorKey();
        javax.microedition.lcdui.Image src = nativeAlpha
            ? image._baseDisplayImage() : image._displayImage();
        int anchor = javax.microedition.lcdui.Graphics.TOP |
            javax.microedition.lcdui.Graphics.LEFT;
        int transform = midpTransform(flipMode);

        if (nativeAlpha) {
            nds.doja.FastPath.drawRegionAlpha(midp, src, sx, sy, w, h,
                transform, x, y, alpha);
        } else {
            midp.drawRegion(src, sx, sy, w, h, transform, x, y, anchor);
        }
        if (legacyPendingHardwareFrames > 0) legacyPendingHardwareFrames--;
        if(owner != null && legacyGameplaySeen && legacyGameplayHardwareImage != null && image == legacyGameplayHardwareImage){
            noteLegacyGameplayCompose(image,"region");
        }
        markOwner();
    }

    public int[] getRGBPixels(int x, int y, int w, int h, int[] pixels, int offset) {
        if (w < 0 || h < 0 || offset < 0) throw new IllegalArgumentException();
        if (pixels == null) pixels = new int[offset + w * h];
        midp.getPixels(pixels, offset, w, x, y, w, h, 8888);
        return pixels;
    }

    public int[] getPixels(int x, int y, int w, int h, int[] pixels, int offset) {
        return getRGBPixels(x, y, w, h, pixels, offset);
    }

    public void setRGBPixels(int x, int y, int w, int h, int[] pixels, int offset) {
        if (pixels == null) throw new NullPointerException();
        midp.drawRGB(pixels, offset, w, x, y, w, h, true);
        markOwner();
    }

    public void setPixels(int x, int y, int w, int h, int[] pixels, int offset) {
        setRGBPixels(x, y, w, h, pixels, offset);
    }

    public static int getColorOfRGB(int red, int green, int blue) {
        return ((red & 255) << 16) | ((green & 255) << 8) | (blue & 255);
    }

    public static int getColorOfRGB(int red, int green, int blue, int alpha) {
        return ((alpha & 255) << 24) | getColorOfRGB(red, green, blue);
    }

    public static int getColorOfName(int name) {
        switch (name) {
            case BLACK: return 0x000000;
            case BLUE: return 0x0000FF;
            case LIME: return 0x00FF00;
            case AQUA: return 0x00FFFF;
            case RED: return 0xFF0000;
            case FUCHSIA: return 0xFF00FF;
            case YELLOW: return 0xFFFF00;
            case WHITE: return 0xFFFFFF;
            case GRAY: return 0x808080;
            case NAVY: return 0x000080;
            case GREEN: return 0x008000;
            case TEAL: return 0x008080;
            case MAROON: return 0x800000;
            case PURPLE: return 0x800080;
            case OLIVE: return 0x808000;
            case SILVER: return 0xC0C0C0;
            default: return 0;
        }
    }

    public void _drawGlyph(int[] pixels, int x, int y, int w, int h) {
        midp.drawRGB(pixels, 0, w, x, y, w, h, true);
        markOwner();
    }

    public void _drawGlyphImage(javax.microedition.lcdui.Image image, int x, int y) {
        midp.drawImage(image, x, y,
            javax.microedition.lcdui.Graphics.TOP | javax.microedition.lcdui.Graphics.LEFT);
        markOwner();
    }

    /* Graphics3D compatibility surface. The software renderer can be expanded
       independently without making ordinary 2D DoJa games depend on it. */
    public void flushBuffer() {
        renderer3d.flush();
        if (owner != null) {
            if (lockDepth > 0) {
                presentPending = true;
            } else {
                presentOwner();
            }
        }
        markOwner();
    }

    private static boolean gameplay3DTickNotice;
    private static int gameplay3DPresentTicks;

    private void presentOwner() {
        if (owner != null) owner._flush();
        /* v82: the J3D Graphics object and the Canvas/direct-present Graphics
         * object are not the same object in Monster Hunter.  v81 checked the
         * per-instance legacyInit flag here, so the GFX heartbeat could advance
         * forever while NativeJ3D.flush() was never called.  Use a process-wide
         * "J3D seen" flag instead: once ANY Graphics object initialized J3D,
         * every successful Canvas present can keep the isolated gameplay 3D alive. */
        if (legacy3DGlobal) {
            nds.doja.NativeJ3D.flush();
            gameplay3DPresentTicks++;
            if (!gameplay3DTickNotice) {
                gameplay3DTickNotice = true;
                System.out.println("PLAY169 TICK: global present-driven gameplay active");
            } else if ((gameplay3DPresentTicks % 1200) == 0) {
                System.out.print("PLAY169 HB: gameplay tick ");
                System.out.println(gameplay3DPresentTicks);
            }
        }
    }

    public void renderObject3D(DrawableObject3D object, Transform value) {
        if (object != null) object._render(this, value);
    }

    /** Internal entry used by Primitive._render(). */
    public void _renderPrimitive(com.nttdocomo.ui.graphics3d.Primitive primitive, Transform model) {
        renderer3d.render(primitive, model);
    }

    public void setClipRectFor3D(int x, int y, int w, int h) {
        renderer3d.setClip(x, y, w, h);
    }

    public void setFog(Fog value) {
        fog = value;
        renderer3d.setFog(value);
    }

    public void setPerspectiveView(float near, float far, float angle) {
        renderer3d.setPerspective(near, far, angle);
    }

    public void setTransform(Transform value) {
        transform = value;
        renderer3d.setTransform(value);
    }

    /* v129 render-target routing. Monster Hunter uses the legacy J3D API on
       more than one Graphics object. The 240x320 gameplay surface uses the
       handset projection center (120,200), while scratch/off-screen passes
       retain the default center (120,160). Only the gameplay surface (or a
       real Canvas target) may drive the NDS hardware BG0. Auxiliary Image
       passes stay off-screen instead of leaking giant textured quads onto the
       visible gameplay scene. */
    private boolean legacyHardwareTarget() {
        if (owner != null) return true;
        /* v129: the actual Monster Hunter map renderer uses a 240x320
         * Image-backed Graphics3D with the handset-default center 120,160.
         * v100-v129 classified this as IMAGE-SKIP, which made the 3D map
         * completely black.  Route this specific perspective context to the
         * hardware 3D engine; keep other image/scratch passes suppressed. */
        if (imageOwner == null || width != 240 || height != 320 ||
            legacyNear != 128 || legacyFar != 10240 || legacyCenterX != 120) return false;
        /* v129: c=120,200 + clip 0,64,240,236 is the real gameplay
         * Figure/Primitive pass. v118 left it as IMAGE-SKIP, so the 2D map
         * appeared but hunter/monsters never reached NativeJ3D. */
        if (legacyCenterY == 200 && legacyClipX == 0 && legacyClipY == 64 &&
            legacyClipW == 240 && legacyClipH == 236) return true;
        /* v129: do not route generic c=120,160 image passes anymore.
         * Those include pre-map/menu/showroom scratch frames that can leak a
         * giant model before the real map starts.  The transition path is
         * already handled by the dedicated JAM bytecode patch, so only the
         * verified gameplay window may drive NativeJ3D here. */
        return false;
    }

    /* v133: some Monster Hunter Figures are submitted through a second
       240x320 image Graphics3D that keeps the handset default center 120,160.
       Routing that context unconditionally caused the pre-map giant-model bug
       in v126.  Allow it only after a verified 120,200 gameplay draw has
       actually reached restoreLegacy3DContext(). */
    private boolean legacyFigureHardwareTarget() {
        /* v150: do not let the verified c=120,200 hardware route bypass the
           visible-map gate.  v148 still rendered the hunter on the black
           transition because legacyHardwareTarget() returned true before the
           eighth compose was actually painted. */
        if (!legacyGameplayComposeSeen) return false;
        if (legacyHardwareTarget()) return true;
        /* Only a Figure object previously observed in the actor queue may use
           a sibling Image target after the map is visibly composed. */
        if (!legacyGameplaySeen || !legacyKnownFigureRoute) return false;
        if (legacyNear <= 0 || legacyFar <= legacyNear || legacyFar > 32767) return false;
        if (owner != null) return true;
        if (imageOwner == null) return false;
        if (width <= 0 || height <= 0 || width > 512 || height > 512) return false;
        return true;
    }

    private static boolean legacyGameplaySeen;
    private static Image legacyGameplayHardwareImage;
    /* v154: cache the last verified gameplay PrimitiveArray and its exact J3D
       state so MAPREADY can produce one complete map+actor hardware frame. */
    private static com.nttdocomo.opt.ui.j3d.PrimitiveArray legacyMapPrimitive;
    private static com.nttdocomo.opt.ui.j3d.Texture legacyMapPrimitiveTexture;
    private static int legacyMapPrimitiveStart,legacyMapPrimitiveCount,legacyMapPrimitiveMode;
    private static int legacyMapCenterX,legacyMapCenterY,legacyMapClipX,legacyMapClipY,legacyMapClipW,legacyMapClipH;
    private static int legacyMapNear,legacyMapFar,legacyMapAngle,legacyMapAmbient,legacyMapFlags;
    private static int[] legacyMapView=new int[12];
    private static boolean legacyMapPrimitiveValid;
    private static int legacyMapSnapshotCount,legacyMapFrameReplayCount;
    /* v168: preserve the strongest verified map primitive instead of the last
       arbitrary map snapshot. Earlier combined-frame attempts replayed a tiny
       six-face/zero-draw batch and therefore produced actor-on-black frames. */
    private static com.nttdocomo.opt.ui.j3d.PrimitiveArray legacyBestMapPrimitive;
    private static com.nttdocomo.opt.ui.j3d.Texture legacyBestMapTexture;
    private static int legacyBestMapStart,legacyBestMapCount,legacyBestMapMode,legacyBestMapFaces;
    private static int legacyBestMapCenterX,legacyBestMapCenterY,legacyBestMapClipX,legacyBestMapClipY,legacyBestMapClipW,legacyBestMapClipH;
    private static int legacyBestMapNear,legacyBestMapFar,legacyBestMapAngle,legacyBestMapAmbient,legacyBestMapFlags;
    private static int[] legacyBestMapView=new int[12];
    /* v150: the gameplay Image is intentionally hardware-backed, so its Java
       software bitmap can remain uniformly blank even while the DS 3D engine is
       visibly drawing the map.  v148 therefore stayed forever at MAPBLANK.

       Do not inspect the software bitmap anymore.  Instead latch the direct-
       present counter at the first verified gameplay 3D context and require a
       conservative number of real Canvas presents plus repeated composition of
       the exact gameplay Image.  This keeps queued actors off the pre-map black
       transition while allowing replay once the visible map has had time to
       settle on hardware. */
    private static final int LEGACY_MAP_READY_PRESENT_DELAY = 90;
    private static final int LEGACY_MAP_READY_COMPOSES = 4;
    private static int legacyGameplayLatchPresentFrame = -1;
    private static int legacyGameplayComposeHits;
    private static int legacyGameplayBlankComposeHits;
    private static void noteLegacyGameplayCompose(Image image,String kind){
        if(legacyGameplayComposeSeen || image==null || !legacyGameplaySeen) return;
        legacyGameplayComposeHits++;
        int age=(legacyGameplayLatchPresentFrame>=0)?(directPresentFrames-legacyGameplayLatchPresentFrame):0;
        boolean softBlank=legacyLooksBlank(image);
        if(softBlank) legacyGameplayBlankComposeHits++;
        if(age < LEGACY_MAP_READY_PRESENT_DELAY || legacyGameplayComposeHits < LEGACY_MAP_READY_COMPOSES){
            if(legacyGameplayComposeHits<=12 || (legacyGameplayComposeHits%30)==0){
                System.out.print("PLAY169 MAPWAIT age=");System.out.print(age);
                System.out.print("/");System.out.print(LEGACY_MAP_READY_PRESENT_DELAY);
                System.out.print(" comp=");System.out.print(legacyGameplayComposeHits);
                System.out.print("/");System.out.print(LEGACY_MAP_READY_COMPOSES);
                System.out.print(" blank=");System.out.print(softBlank?1:0);
                System.out.print(" ");System.out.println(kind);
            }
            return;
        }
        legacyGameplayComposeSeen=true;
        legacyGameplayComposeTraceCount++;
        int queuedAtReady=legacyPendingFigureCount;
        legacyPendingReplayRequested=false;
        System.out.print("PLAY169 MAPREADY age=");System.out.print(age);
        System.out.print(" comp=");System.out.print(legacyGameplayComposeHits);
        System.out.print(" blankSeen=");System.out.print(legacyGameplayBlankComposeHits);
        System.out.print(" queued=");System.out.print(legacyPendingFigureCount);
        System.out.print(" map=");System.out.print(legacyMapPrimitiveValid?1:0);
        System.out.print(" ");System.out.println(kind);
        /* v169: v168 finally made the hunter visible, but delaying until
           MAPREADY and redrawing only the strongest terrain batch replaced the
           game's complete scene with a partial 3D reconstruction (missing sky/
           HUD regions) and made the actor blend over the wrong frame. Do not
           synthesize a map frame here anymore. The queued actor is now joined
           earlier, immediately after the first PrimitiveArray that actually
           returns mapFaces>0, while the game's original command stream is still
           being built. Anything still queued this late is stale and is dropped. */
        if(queuedAtReady>0){
            for(int i=0;i<legacyPendingFigureCount;i++){
                legacyPendingFigures[i]=null;legacyPendingFigureTextures[i]=null;
            }
            legacyPendingFigureCount=0;legacyPendingJoinArmed=false;
            System.out.print("PLAY169 MAPDROP late=");System.out.print(queuedAtReady);
            System.out.print(" best=");System.out.println(legacyBestMapFaces);
        }
    }
    private boolean legacyFigureRoutedActive;
    private static int legacyFigure160TraceCount;
    private static int legacyFigureCallTraceCount;
    private static int legacyFigureRoutedCount;
    private static int legacyFigureDropCount;
    private static int legacyFigureLastCenterX;
    private static int legacyFigureLastCenterY;
    private static int legacyFigureLastPattern;
    private static int legacyFigureLastAction;
    private static int legacyFigureLastFrame;
    private static int legacyFigureFlushStatCount;
    private static int legacyCompose3DTraceCount;
    private static int legacyFigureSceneRouteTraceCount;
    private static int legacyFigureBroadRouteTraceCount;
    private static int legacyFigureUnknownLiveCount;
    /* v142: Figure calls arrive before the first verified gameplay PrimitiveArray
       pass. Buffer those submissions instead of drawing them on the pre-map black
       screen; replay them immediately after the real 120,200 gameplay context
       latches so they share the correct 3D frame with the map. */
    private static final int LEGACY_PENDING_FIG_MAX = 16;
    private static com.nttdocomo.opt.ui.j3d.Figure[] legacyPendingFigures = new com.nttdocomo.opt.ui.j3d.Figure[LEGACY_PENDING_FIG_MAX];
    private static com.nttdocomo.opt.ui.j3d.Texture[] legacyPendingFigureTextures = new com.nttdocomo.opt.ui.j3d.Texture[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigurePattern = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureAction = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureFrame = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureCenterX = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureCenterY = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureClipX = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureClipY = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureClipW = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureClipH = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureNear = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureFar = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureAngle = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureAmbient = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureFlags = new int[LEGACY_PENDING_FIG_MAX];
    private static int[] legacyPendingFigureView = new int[LEGACY_PENDING_FIG_MAX*12];
    private static int[] legacyReplayViewScratch = new int[12];
    private static int legacyPendingFigureCount;
    private static int legacyFigureBufferedCount;
    private static int legacyFigureReplayCount;
    private static int legacyFigureBufferDropCount;
    private static boolean legacyPendingReplayRequested;
    /* v150: do not replay pre-map Figures until the actual 240x320 gameplay
       Image has been composed to the visible Canvas at least once. */
    private static boolean legacyGameplayComposeSeen;
    private static int legacyGameplayComposeTraceCount;
    /* Buffered pre-map Figure objects are the only sibling Image Figures that
       may use the v146 placement recovery after gameplay starts. */
    private static com.nttdocomo.opt.ui.j3d.Figure[] legacyKnownActorFigures = new com.nttdocomo.opt.ui.j3d.Figure[LEGACY_PENDING_FIG_MAX];
    private boolean legacyKnownFigureRoute;
    private static boolean legacyPendingReplayBusy;
    /* v157: never flush an actor-only hardware frame.  Actor submissions are
       buffered until a real gameplay PrimitiveArray has been submitted, then
       joined to that same NativeJ3D command buffer before the game's normal
       flush. */
    private static boolean legacyPendingJoinArmed;
    private static int legacyMapJoinCount;
    private static int legacyTargetTraceCount;
    private static int legacyTargetSkipCount;
    private static int legacyComposeSkipCount;
    private static Image legacyPendingHardwareImage;
    private static int legacyPendingHardwareFrames;
    private static int legacyBlankComposeSkipCount;
    private static int legacyClearSkipCount;
    private static boolean legacyLooksBlank(Image image) {
        try {
            if (image == null) return false;
            int iw = image.getWidth();
            int ih = image.getHeight();
            if (iw != 240 || ih != 320) return false;
            javax.microedition.lcdui.Image src = image._baseDisplayImage();
            int[] px = new int[9];
            int[] xs = new int[]{0, iw/2, iw-1, iw/4, (iw*3)/4, iw/2, iw/2, iw/4, (iw*3)/4};
            int[] ys = new int[]{0, ih/2, ih-1, ih/4, (ih*3)/4, ih/4, (ih*3)/4, ih/2, ih/2};
            for (int i = 0; i < 9; i++) {
                src.getRGB(px, i, 1, xs[i], ys[i], 1, 1);
            }
            int first = px[0] & 0x00FFFFFF;
            for (int i = 1; i < px.length; i++) {
                if ((px[i] & 0x00FFFFFF) != first) return false;
            }
            return true;
        } catch (Throwable t) {
            return false;
        }
    }

    private static boolean legacyShouldBypassBlankCompose(Image image) {
        if (legacyPendingHardwareFrames <= 0 || image == null) return false;
        if (image._isLegacy3DHardwareBacked()) return true;
        if (legacyPendingHardwareImage != null && image == legacyPendingHardwareImage) return true;
        return legacyLooksBlank(image);
    }

    private void traceLegacyTarget(boolean routed) {
        if (legacyTargetTraceCount >= 6 && (!routed || legacyTargetSkipCount >= 4)) return;
        if (routed) legacyTargetTraceCount++; else legacyTargetSkipCount++;
        System.out.print("PLAY169 TARGET ");
        if (owner != null) System.out.print("MAIN");
        else if (routed && legacyCenterY == 200) System.out.print("IMAGE-GAME");
        else if (routed) System.out.print("IMAGE-3D");
        else System.out.print("IMAGE-SKIP");
        System.out.print(" ");System.out.print(width);System.out.print("x");System.out.print(height);
        System.out.print(" c=");System.out.print(legacyCenterX);System.out.print(",");System.out.print(legacyCenterY);
        System.out.print(" z=");System.out.print(legacyNear);System.out.print("..");System.out.println(legacyFar);
    }

    private void ensureLegacy3D() {
        if (!legacyInit) legacyInit = true;
        if (legacyHardwareTarget() && !legacyNativeInit) {
            nds.doja.NativeJ3D.init();
            legacyNativeInit = true;
            legacy3DGlobal = true;
        }
    }
    private void pushLegacyState() {
        if (!legacyInit || !legacyHardwareTarget()) return;
        ensureLegacy3D();
        int flags = (legacyLight?1:0) | (legacySemi?2:0) | (legacySphere?4:0);
        nds.doja.NativeJ3D.state(legacyCenterX, legacyCenterY, legacyClipX, legacyClipY,
            legacyClipW, legacyClipH, legacyNear, legacyFar, legacyAngle, legacyAmbient, flags);
    }
    public void enableLight(boolean v){legacyLight=v;ensureLegacy3D();pushLegacyState();}
    public void enableSemiTransparent(boolean v){legacySemi=v;ensureLegacy3D();pushLegacyState();}
    public void enableSphereMap(boolean v){legacySphere=v;ensureLegacy3D();pushLegacyState();}
    public void setAmbientLight(int v){legacyAmbient=v;ensureLegacy3D();pushLegacyState();}
    public void setClipRect3D(int x,int y,int w,int h){legacyClipX=x;legacyClipY=y;legacyClipW=w;legacyClipH=h;ensureLegacy3D();pushLegacyState();}
    public void setPerspective(int n,int f,int a){legacyNear=n;legacyFar=f;legacyAngle=a;ensureLegacy3D();pushLegacyState();}
    public void setScreenCenter(int x,int y){legacyCenterX=x;legacyCenterY=y;ensureLegacy3D();pushLegacyState();}
    public void setDirectionLight(com.nttdocomo.opt.ui.j3d.Vector3D d,int i){if(d==null)throw new NullPointerException();ensureLegacy3D();if(legacyHardwareTarget())nds.doja.NativeJ3D.light(d.x,d.y,d.z,i);}
    public void setViewTrans(com.nttdocomo.opt.ui.j3d.AffineTrans v){
        if(v==null)throw new NullPointerException();
        /* v129: snapshot the matrix. Monster Hunter reuses/mutates AffineTrans
         * objects across several Graphics3D instances; retaining the reference
         * lets one context silently change another context's saved view. */
        legacyView.setElement(v.m00,v.m01,v.m02,v.m03,v.m10,v.m11,v.m12,v.m13,v.m20,v.m21,v.m22,v.m23);
        ensureLegacy3D();
        if(legacyHardwareTarget()) nds.doja.NativeJ3D.view(legacyView._array());
    }
    public void setPrimitiveTexture(int i){legacyTexture=i;if(legacyTextures!=null&&i>=0&&i<legacyTextures.length&&legacyTextures[i]!=null){ensureLegacy3D();if(legacyHardwareTarget())nds.doja.NativeJ3D.bindTexture(legacyTextures[i]._handle());}}
    public void setPrimitiveTextureArray(com.nttdocomo.opt.ui.j3d.Texture t){legacyTextures=t==null?null:new com.nttdocomo.opt.ui.j3d.Texture[]{t}; if(t!=null){ensureLegacy3D();if(legacyHardwareTarget())nds.doja.NativeJ3D.bindTexture(t._handle());}}
    public void setPrimitiveTextureArray(com.nttdocomo.opt.ui.j3d.Texture[] t){legacyTextures=t;if(t!=null&&legacyTexture>=0&&legacyTexture<t.length&&t[legacyTexture]!=null){ensureLegacy3D();if(legacyHardwareTarget())nds.doja.NativeJ3D.bindTexture(t[legacyTexture]._handle());}}
    public void renderPrimitives(com.nttdocomo.opt.ui.j3d.PrimitiveArray a,int count){renderPrimitives(a,0,count,0);}
    private static int legacyContextTraceCount;
    private boolean restoreLegacy3DContext(boolean restorePrimitiveTexture, boolean figurePass){
        if (!legacyInit) legacyInit = true;
        boolean routed=figurePass ? legacyFigureHardwareTarget() : legacyHardwareTarget();
        if (routed && !legacyNativeInit) {
            nds.doja.NativeJ3D.init();
            legacyNativeInit = true;
            legacy3DGlobal = true;
        }
        traceLegacyTarget(routed);
        if(figurePass && routed && legacyCenterY==160 && legacyFigure160TraceCount<8){
            legacyFigure160TraceCount++;
            System.out.print("PLAY169 FIGROUTE#");System.out.print(legacyFigure160TraceCount);
            System.out.print(" c=");System.out.print(legacyCenterX);System.out.print(",");System.out.print(legacyCenterY);
            System.out.print(" clip=");System.out.print(legacyClipX);System.out.print(",");System.out.print(legacyClipY);System.out.print(",");System.out.print(legacyClipW);System.out.print(",");System.out.print(legacyClipH);
            System.out.print(" z=");System.out.print(legacyNear);System.out.print("..");System.out.println(legacyFar);
        }
        if(!routed) return false;
        if(legacyCenterY==200 && legacyClipX==0 && legacyClipY==64 && legacyClipW==240 && legacyClipH==236){
            boolean firstGameplayLatch=!legacyGameplaySeen;
            legacyGameplaySeen=true;
            if(firstGameplayLatch){
                legacyGameplayLatchPresentFrame=directPresentFrames;
                legacyGameplayComposeHits=0;
                legacyGameplayBlankComposeHits=0;
                System.out.print("PLAY169 MAPLATCH present=");System.out.println(legacyGameplayLatchPresentFrame);
            }
            if(imageOwner!=null && legacyGameplayHardwareImage==null){
                legacyGameplayHardwareImage=imageOwner;
                System.out.println("PLAY169 SCENEIMG latch 240x320");
            }
            if(firstGameplayLatch && legacyPendingFigureCount>0){
                legacyPendingReplayRequested=true;
                System.out.print("PLAY169 FIGQUEUE ready=");System.out.println(legacyPendingFigureCount);
            }
        }
        if(imageOwner != null && (!figurePass || imageOwner == legacyGameplayHardwareImage)) {
            /* v139: sibling actor Images are routed straight to hardware for
               Figure rendering only. Do not tag those Images as hardware-backed,
               otherwise later Image composition can bypass/corrupt the 2D map. */
            imageOwner._markLegacy3DHardwareBacked();
            legacyPendingHardwareImage = imageOwner;
            legacyPendingHardwareFrames = 2;
        }
        /* v129: NativeJ3D is a singleton, while DoJa Graphics3D state belongs
         * to each Graphics object. Replaying state/view before every draw stops
         * an off-screen Graphics from leaving center=120,160/default projection
         * active when gameplay expects its own center/projection/view. */
        int flags = (legacyLight?1:0) | (legacySemi?2:0) | (legacySphere?4:0);
        nds.doja.NativeJ3D.state(legacyCenterX, legacyCenterY, legacyClipX, legacyClipY,
            legacyClipW, legacyClipH, legacyNear, legacyFar, legacyAngle, legacyAmbient, flags);
        nds.doja.NativeJ3D.view(legacyView._array());
        if(restorePrimitiveTexture && legacyTextures!=null && legacyTexture>=0 && legacyTexture<legacyTextures.length && legacyTextures[legacyTexture]!=null)
            nds.doja.NativeJ3D.bindTexture(legacyTextures[legacyTexture]._handle());
        if(legacyContextTraceCount<10){
            legacyContextTraceCount++;
            System.out.print("PLAY169 CTX#");System.out.print(legacyContextTraceCount);
            System.out.print(" c=");System.out.print(legacyCenterX);System.out.print(",");System.out.print(legacyCenterY);
            System.out.print(" clip=");System.out.print(legacyClipX);System.out.print(",");System.out.print(legacyClipY);System.out.print(",");System.out.print(legacyClipW);System.out.print(",");System.out.print(legacyClipH);
            System.out.print(" z=");System.out.print(legacyNear);System.out.print("..");System.out.print(legacyFar);
            System.out.print(" f=");System.out.print(legacyAngle);
            System.out.print(" vT=");System.out.print(legacyView.m03);System.out.print(",");System.out.print(legacyView.m13);System.out.print(",");System.out.println(legacyView.m23);
        }
        return true;
    }
    private static boolean bufferLegacyFigure(Graphics g, com.nttdocomo.opt.ui.j3d.Figure f){
        if(g==null || f==null) return false;
        /* Only buffer the 240x320 image-backed actor passes observed in the game.
           Other pre-map/scratch Figure targets remain dropped. */
        if(g.imageOwner==null || g.width!=240 || g.height!=320 || g.legacyNear<=0 || g.legacyFar<=g.legacyNear)
            return false;
        int slot=legacyPendingFigureCount;
        if(slot>=LEGACY_PENDING_FIG_MAX){legacyFigureBufferDropCount++;return false;}
        com.nttdocomo.opt.ui.j3d.Texture tex=null;
        com.nttdocomo.opt.ui.j3d.Texture[] ts=f._textures();
        if(ts!=null && ts.length>0) tex=ts[0];
        legacyPendingFigures[slot]=f;
        legacyKnownActorFigures[slot]=f;
        legacyPendingFigureTextures[slot]=tex;
        legacyPendingFigurePattern[slot]=f._pattern();
        legacyPendingFigureAction[slot]=f._actionIndex();
        legacyPendingFigureFrame[slot]=f._frame();
        legacyPendingFigureCenterX[slot]=g.legacyCenterX;legacyPendingFigureCenterY[slot]=g.legacyCenterY;
        legacyPendingFigureClipX[slot]=g.legacyClipX;legacyPendingFigureClipY[slot]=g.legacyClipY;
        legacyPendingFigureClipW[slot]=g.legacyClipW;legacyPendingFigureClipH[slot]=g.legacyClipH;
        legacyPendingFigureNear[slot]=g.legacyNear;legacyPendingFigureFar[slot]=g.legacyFar;
        legacyPendingFigureAngle[slot]=g.legacyAngle;legacyPendingFigureAmbient[slot]=g.legacyAmbient;
        legacyPendingFigureFlags[slot]=(g.legacyLight?1:0)|(g.legacySemi?2:0)|(g.legacySphere?4:0);
        int vb=slot*12;
        legacyPendingFigureView[vb]=g.legacyView.m00;legacyPendingFigureView[vb+1]=g.legacyView.m01;legacyPendingFigureView[vb+2]=g.legacyView.m02;legacyPendingFigureView[vb+3]=g.legacyView.m03;
        legacyPendingFigureView[vb+4]=g.legacyView.m10;legacyPendingFigureView[vb+5]=g.legacyView.m11;legacyPendingFigureView[vb+6]=g.legacyView.m12;legacyPendingFigureView[vb+7]=g.legacyView.m13;
        legacyPendingFigureView[vb+8]=g.legacyView.m20;legacyPendingFigureView[vb+9]=g.legacyView.m21;legacyPendingFigureView[vb+10]=g.legacyView.m22;legacyPendingFigureView[vb+11]=g.legacyView.m23;
        legacyPendingFigureCount=slot+1;
        legacyFigureBufferedCount++;
        if(legacyFigureBufferedCount<=16){
            System.out.print("PLAY169 FIGBUF#");System.out.print(legacyFigureBufferedCount);
            System.out.print(" slot=");System.out.print(slot);
            System.out.print(" c=");System.out.print(legacyPendingFigureCenterX[slot]);System.out.print(",");System.out.print(legacyPendingFigureCenterY[slot]);
            System.out.print(" clip=");System.out.print(legacyPendingFigureClipX[slot]);System.out.print(",");System.out.print(legacyPendingFigureClipY[slot]);System.out.print(",");System.out.print(legacyPendingFigureClipW[slot]);System.out.print(",");System.out.print(legacyPendingFigureClipH[slot]);
            System.out.print(" vT=");System.out.print(legacyPendingFigureView[vb+3]);System.out.print(",");System.out.print(legacyPendingFigureView[vb+7]);System.out.print(",");System.out.print(legacyPendingFigureView[vb+11]);
            System.out.print(" p=");System.out.print(legacyPendingFigurePattern[slot]);
            System.out.print(" a=");System.out.print(legacyPendingFigureAction[slot]);
            System.out.print(" f=");System.out.println(legacyPendingFigureFrame[slot]);
        }
        return true;
    }

    private static boolean isKnownActorFigure(com.nttdocomo.opt.ui.j3d.Figure f){
        if(f==null) return false;
        for(int i=0;i<legacyKnownActorFigures.length;i++) if(legacyKnownActorFigures[i]==f) return true;
        return false;
    }

    private static void replayPendingFigures(){
        if(legacyPendingReplayBusy || legacyPendingFigureCount<=0 || !legacyGameplaySeen) return;
        legacyPendingReplayBusy=true;
        int n=legacyPendingFigureCount;
        legacyPendingFigureCount=0;
        for(int i=0;i<n;i++){
            com.nttdocomo.opt.ui.j3d.Figure f=legacyPendingFigures[i];
            com.nttdocomo.opt.ui.j3d.Texture t=legacyPendingFigureTextures[i];
            int p=legacyPendingFigurePattern[i],a=legacyPendingFigureAction[i],fr=legacyPendingFigureFrame[i];
            int vb=i*12;
            for(int j=0;j<12;j++) legacyReplayViewScratch[j]=legacyPendingFigureView[vb+j];
            if(f!=null){
                nds.doja.NativeJ3D.state(legacyPendingFigureCenterX[i],legacyPendingFigureCenterY[i],
                    legacyPendingFigureClipX[i],legacyPendingFigureClipY[i],legacyPendingFigureClipW[i],legacyPendingFigureClipH[i],
                    legacyPendingFigureNear[i],legacyPendingFigureFar[i],legacyPendingFigureAngle[i],legacyPendingFigureAmbient[i],legacyPendingFigureFlags[i] | 8 | 16);
                nds.doja.NativeJ3D.view(legacyReplayViewScratch);
                if(t!=null) nds.doja.NativeJ3D.bindTexture(t._handle());
                nds.doja.NativeJ3D.figure(f._data(),p,a,fr);
                legacyFigureRoutedCount++;
                legacyFigureReplayCount++;
                if(legacyFigureReplayCount<=16){
                    System.out.print("PLAY169 FIGREPLAY#");System.out.print(legacyFigureReplayCount);
                    System.out.print(" c=");System.out.print(legacyPendingFigureCenterX[i]);System.out.print(",");System.out.print(legacyPendingFigureCenterY[i]);
                    System.out.print(" clip=");System.out.print(legacyPendingFigureClipX[i]);System.out.print(",");System.out.print(legacyPendingFigureClipY[i]);System.out.print(",");System.out.print(legacyPendingFigureClipW[i]);System.out.print(",");System.out.print(legacyPendingFigureClipH[i]);
                    System.out.print(" vT=");System.out.print(legacyReplayViewScratch[3]);System.out.print(",");System.out.print(legacyReplayViewScratch[7]);System.out.print(",");System.out.print(legacyReplayViewScratch[11]);
                    System.out.print(" p=");System.out.print(p);System.out.print(" a=");System.out.print(a);System.out.print(" f=");System.out.println(fr);
                }
            }
            legacyPendingFigures[i]=null;
            legacyPendingFigureTextures[i]=null;
        }
        legacyPendingReplayBusy=false;
    }

    private static void captureBestDrawnMap(int mapFaces){
        if(mapFaces<=legacyBestMapFaces || !legacyMapPrimitiveValid || legacyMapPrimitive==null)return;
        legacyBestMapFaces=mapFaces;
        legacyBestMapPrimitive=legacyMapPrimitive;legacyBestMapTexture=legacyMapPrimitiveTexture;
        legacyBestMapStart=legacyMapPrimitiveStart;legacyBestMapCount=legacyMapPrimitiveCount;legacyBestMapMode=legacyMapPrimitiveMode;
        legacyBestMapCenterX=legacyMapCenterX;legacyBestMapCenterY=legacyMapCenterY;
        legacyBestMapClipX=legacyMapClipX;legacyBestMapClipY=legacyMapClipY;legacyBestMapClipW=legacyMapClipW;legacyBestMapClipH=legacyMapClipH;
        legacyBestMapNear=legacyMapNear;legacyBestMapFar=legacyMapFar;legacyBestMapAngle=legacyMapAngle;legacyBestMapAmbient=legacyMapAmbient;legacyBestMapFlags=legacyMapFlags;
        for(int i=0;i<12;i++)legacyBestMapView[i]=legacyMapView[i];
        System.out.print("PLAY169 MAPBEST faces=");System.out.print(mapFaces);
        System.out.print(" count=");System.out.print(legacyBestMapCount);
        System.out.print(" mode=");System.out.print(legacyBestMapMode);
        System.out.print(" tex=");System.out.println(legacyBestMapTexture!=null?1:0);
    }

    private static int replayOnePendingActorAfterMap(int mapFaces){
        if(mapFaces<=0 || legacyPendingFigureCount<=0 || legacyPendingReplayBusy) return 0;
        int slot=-1;
        for(int i=legacyPendingFigureCount-1;i>=0;i--){
            if(legacyPendingFigures[i]!=null && legacyPendingFigurePattern[i]==0){slot=i;break;}
        }
        if(slot<0) return 0;
        legacyPendingReplayBusy=true;
        com.nttdocomo.opt.ui.j3d.Figure f=legacyPendingFigures[slot];
        com.nttdocomo.opt.ui.j3d.Texture t=legacyPendingFigureTextures[slot];
        int vb=slot*12;
        for(int j=0;j<12;j++) legacyReplayViewScratch[j]=legacyPendingFigureView[vb+j];
        nds.doja.NativeJ3D.state(legacyPendingFigureCenterX[slot],legacyPendingFigureCenterY[slot],
            legacyPendingFigureClipX[slot],legacyPendingFigureClipY[slot],legacyPendingFigureClipW[slot],legacyPendingFigureClipH[slot],
            legacyPendingFigureNear[slot],legacyPendingFigureFar[slot],legacyPendingFigureAngle[slot],legacyPendingFigureAmbient[slot],
            legacyPendingFigureFlags[slot] | 8 | 16);
        nds.doja.NativeJ3D.view(legacyReplayViewScratch);
        if(t!=null) nds.doja.NativeJ3D.bindTexture(t._handle());
        nds.doja.NativeJ3D.figure(f._data(),legacyPendingFigurePattern[slot],legacyPendingFigureAction[slot],legacyPendingFigureFrame[slot]);
        legacyFigureRoutedCount++;legacyFigureReplayCount++;
        System.out.print("PLAY169 MAPJOIN slot=");System.out.print(slot);
        System.out.print(" mapFaces=");System.out.print(mapFaces);
        System.out.print(" p=");System.out.print(legacyPendingFigurePattern[slot]);
        System.out.print(" a=");System.out.print(legacyPendingFigureAction[slot]);
        System.out.print(" f=");System.out.println(legacyPendingFigureFrame[slot]);
        for(int i=0;i<legacyPendingFigureCount;i++){
            legacyPendingFigures[i]=null;legacyPendingFigureTextures[i]=null;
        }
        legacyPendingFigureCount=0;
        legacyPendingReplayRequested=false;
        legacyPendingReplayBusy=false;
        return 1;
    }

    private static void snapshotGameplayPrimitive(Graphics g,com.nttdocomo.opt.ui.j3d.PrimitiveArray a,int start,int count,int mode){
        if(g==null||a==null||count<=0)return;
        if(g.imageOwner==null||g.width!=240||g.height!=320||g.legacyCenterX!=120||g.legacyCenterY!=200||
           g.legacyClipX!=0||g.legacyClipY!=64||g.legacyClipW!=240||g.legacyClipH!=236)return;
        legacyMapPrimitive=a;legacyMapPrimitiveStart=start;legacyMapPrimitiveCount=count;legacyMapPrimitiveMode=mode;
        legacyMapPrimitiveTexture=null;
        if(g.legacyTextures!=null&&g.legacyTexture>=0&&g.legacyTexture<g.legacyTextures.length)
            legacyMapPrimitiveTexture=g.legacyTextures[g.legacyTexture];
        legacyMapCenterX=g.legacyCenterX;legacyMapCenterY=g.legacyCenterY;
        legacyMapClipX=g.legacyClipX;legacyMapClipY=g.legacyClipY;legacyMapClipW=g.legacyClipW;legacyMapClipH=g.legacyClipH;
        legacyMapNear=g.legacyNear;legacyMapFar=g.legacyFar;legacyMapAngle=g.legacyAngle;legacyMapAmbient=g.legacyAmbient;
        legacyMapFlags=(g.legacyLight?1:0)|(g.legacySemi?2:0)|(g.legacySphere?4:0);
        int[] mv=g.legacyView._array();for(int i=0;i<12;i++)legacyMapView[i]=mv[i];
        legacyMapPrimitiveValid=true;legacyMapSnapshotCount++;
        if(legacyMapSnapshotCount<=8){
            System.out.print("PLAY169 MAPSNAP#");System.out.print(legacyMapSnapshotCount);
            System.out.print(" count=");System.out.print(count);System.out.print(" mode=");System.out.print(mode);
            System.out.print(" tex=");System.out.print(legacyMapPrimitiveTexture!=null?1:0);
            System.out.print(" vT=");System.out.print(legacyMapView[3]);System.out.print(",");System.out.print(legacyMapView[7]);System.out.print(",");System.out.println(legacyMapView[11]);
        }
    }

    public void renderPrimitives(com.nttdocomo.opt.ui.j3d.PrimitiveArray a,int start,int count,int mode){
        if(a==null||count<=0)return;
        if(!restoreLegacy3DContext(true,false)) return;
        snapshotGameplayPrimitive(this,a,start,count,mode);
        int mapFlags=(legacyLight?1:0)|(legacySemi?2:0)|(legacySphere?4:0);
        /* Submit the real map primitive first.  Only after it is in the native
           command buffer may queued actors join the frame.  No manual flush is
           performed here: the game's normal flush presents map+actors together. */
        int mapFaces=nds.doja.NativeJ3D.primitives(a._type(),a.getVertexArray(),a.getNormalArray(),a.getColorArray(),a.getTextureCoordArray(),start,count,mode,mapFlags);
        if(mapFaces>0) captureBestDrawnMap(mapFaces);
        int joined=0;
        if(mapFaces>0 && legacyPendingFigureCount>0) joined=replayOnePendingActorAfterMap(mapFaces);
        if(legacyMapSnapshotCount<=12){
            System.out.print("PLAY169 MAPDRAW faces=");System.out.print(mapFaces);
            System.out.print(" best=");System.out.print(legacyBestMapFaces);
            System.out.print(" joined=");System.out.print(joined);
            System.out.print(" queued=");System.out.println(legacyPendingFigureCount);
        }
    }
    public void renderFigure(com.nttdocomo.opt.ui.j3d.Figure f){
        if(f==null)return;
        legacyFigureCallTraceCount++;
        legacyFigureLastCenterX=legacyCenterX;legacyFigureLastCenterY=legacyCenterY;
        legacyFigureLastPattern=f._pattern();legacyFigureLastAction=f._actionIndex();legacyFigureLastFrame=f._frame();
        /* v161: keep buffering through the gameplay-latched-but-not-visible
           transition, but discard the stale pre-map queue once MAPREADY is
           reached. Only real post-map Figure calls are allowed to render. */
        if(!legacyGameplayComposeSeen){
            if(bufferLegacyFigure(this,f)){
                if(legacyGameplaySeen) legacyPendingReplayRequested=true;
                return;
            }
            legacyFigureDropCount++;
            return;
        }
        boolean knownActor=isKnownActorFigure(f);
        boolean candidateUnknown=!knownActor && legacyCenterX==120 && legacyCenterY==200 &&
            legacyClipX==0 && legacyClipY==64 && legacyClipW==240 && legacyClipH==236 &&
            f._pattern()==0 && legacyFigureUnknownLiveCount<2;
        if(knownActor && f._pattern()!=0){
            legacyFigureDropCount++;
            if(legacyFigureCallTraceCount<=24){
                System.out.print("PLAY169 FIGPATDROP p=");System.out.print(f._pattern());
                System.out.print(" a=");System.out.print(f._actionIndex());
                System.out.print(" f=");System.out.println(f._frame());
            }
            return;
        }
        /* v162: queued pre-map actors are now discarded again. Route any known
           live post-map actor Figure directly, and also allow up to two unknown
           gameplay-context pattern==0 Figure calls as candidates. v161 showed
           that post-map Figure traffic exists; this checks whether the visible
           hunter route is created as a fresh Figure instance rather than one of
           the buffered pre-map objects. */
        if(knownActor || candidateUnknown){
            if(!restoreLegacy3DContext(true,true)){
                legacyFigureDropCount++;
                return;
            }
            com.nttdocomo.opt.ui.j3d.Texture tex=null;
            com.nttdocomo.opt.ui.j3d.Texture[] ts=f._textures();
            if(ts!=null && ts.length>0) tex=ts[0];
            if(tex!=null) nds.doja.NativeJ3D.bindTexture(tex._handle());
            legacyFigureRoutedActive=true;
            nds.doja.NativeJ3D.figure(f._data(),f._pattern(),f._actionIndex(),f._frame());
            legacyFigureRoutedCount++;
            if(knownActor){
                if(legacyFigureRoutedCount<=24){
                    System.out.print("PLAY169 FIGLIVE#");System.out.print(legacyFigureRoutedCount);
                    System.out.print(" c=");System.out.print(legacyCenterX);System.out.print(",");System.out.print(legacyCenterY);
                    System.out.print(" clip=");System.out.print(legacyClipX);System.out.print(",");System.out.print(legacyClipY);System.out.print(",");System.out.print(legacyClipW);System.out.print(",");System.out.print(legacyClipH);
                    System.out.print(" p=");System.out.print(f._pattern());
                    System.out.print(" a=");System.out.print(f._actionIndex());
                    System.out.print(" f=");System.out.println(f._frame());
                }
            }else{
                legacyFigureUnknownLiveCount++;
                System.out.print("PLAY169 FIGUNLIVE#");System.out.print(legacyFigureUnknownLiveCount);
                System.out.print(" c=");System.out.print(legacyCenterX);System.out.print(",");System.out.print(legacyCenterY);
                System.out.print(" clip=");System.out.print(legacyClipX);System.out.print(",");System.out.print(legacyClipY);System.out.print(",");System.out.print(legacyClipW);System.out.print(",");System.out.print(legacyClipH);
                System.out.print(" p=");System.out.print(f._pattern());
                System.out.print(" a=");System.out.print(f._actionIndex());
                System.out.print(" f=");System.out.println(f._frame());
            }
            return;
        }
        /* Unknown post-map Figure passes are still scratch/effect candidates by
           default. Only the small, explicitly bounded candidate route above is
           allowed onto hardware. */
        legacyFigureDropCount++;
        if(legacyFigureCallTraceCount<=20){
            System.out.print("PLAY169 FIGUNKNOWN drop p=");System.out.print(f._pattern());
            System.out.print(" a=");System.out.print(f._actionIndex());
            System.out.print(" f=");System.out.println(f._frame());
        }
    }
    public void flush(){
        legacyFigureFlushStatCount++;
        if(legacyFigureFlushStatCount<=12 || (legacyFigureFlushStatCount%120)==0){
            System.out.print("PLAY169 JSTAT fl=");System.out.print(legacyFigureFlushStatCount);
            System.out.print(" fc=");System.out.print(legacyFigureCallTraceCount);
            System.out.print(" fr=");System.out.print(legacyFigureRoutedCount);
            System.out.print(" fd=");System.out.print(legacyFigureDropCount);
            System.out.print(" gp=");System.out.print(legacyGameplaySeen?1:0);
            System.out.print(" mr=");System.out.print(legacyGameplayComposeSeen?1:0);
            System.out.print(" si=");System.out.print(legacyGameplayHardwareImage!=null?1:0);
            System.out.print(" fb=");System.out.print(legacyFigureBufferedCount);
            System.out.print(" rp=");System.out.print(legacyFigureReplayCount);
            System.out.print(" fq=");System.out.print(legacyPendingFigureCount);
            System.out.print(" bd=");System.out.print(legacyFigureBufferDropCount);
            System.out.print(" c=");System.out.print(legacyFigureLastCenterX);System.out.print(",");System.out.print(legacyFigureLastCenterY);
            System.out.print(" p=");System.out.print(legacyFigureLastPattern);
            System.out.print(" a=");System.out.print(legacyFigureLastAction);
            System.out.print(" f=");System.out.println(legacyFigureLastFrame);
        }
        if(legacyInit && (legacyHardwareTarget() || legacyFigureRoutedActive)) nds.doja.NativeJ3D.flush();
        legacyFigureRoutedActive=false;
        markOwner();
    }

    public Fog _fog() { return fog; }

    private void markOwner() {
        if (imageOwner != null) imageOwner._markDirty();
    }

    private static int midpTransform(int mode) {
        // MIDP Sprite transform numeric constants.
        switch (mode) {
            case FLIP_HORIZONTAL: return 2;  // TRANS_MIRROR
            case FLIP_VERTICAL: return 1;    // TRANS_MIRROR_ROT180
            case FLIP_ROTATE_180: return 3;  // TRANS_ROT180
            case FLIP_ROTATE_90: return 5;   // TRANS_ROT90
            case FLIP_ROTATE_90_HORIZONTAL: return 7; // TRANS_MIRROR_ROT90
            case FLIP_ROTATE_90_VERTICAL: return 4;   // TRANS_MIRROR_ROT270
            case FLIP_ROTATE_270: return 6;  // TRANS_ROT270
            default: return 0;
        }
    }
}
