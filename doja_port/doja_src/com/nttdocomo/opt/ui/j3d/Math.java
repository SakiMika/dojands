package com.nttdocomo.opt.ui.j3d;

/** Mascot Capsule/DoJa fixed-point math. One turn is 4096 angle units. */
public final class Math {
    private Math() {}
    public static int sin(int a) {
        double r = (a & 4095) * (6.283185307179586 / 4096.0);
        return (int)(java.lang.Math.sin(r) * 4096.0);
    }
    public static int cos(int a) {
        double r = (a & 4095) * (6.283185307179586 / 4096.0);
        return (int)(java.lang.Math.cos(r) * 4096.0);
    }
    public static int sqrt(int v) {
        if (v <= 0) return 0;
        return (int)java.lang.Math.sqrt((double)v);
    }
    /** Integer atan2 returning 0..4095 for 0..2pi. */
    public static int atan2(int y, int x) {
        if ((x | y) == 0) return 0;
        int ay = y < 0 ? -y : y;
        int ax = x < 0 ? -x : x;
        int q;
        if (ax >= ay) {
            q = (ay << 10) / (ax == 0 ? 1 : ax);
            // cubic-ish correction: 0..1024 -> 0..512 angle units
            q = (q * (640 - ((q * q) >> 12))) >> 10;
        } else {
            int r = (ax << 10) / ay;
            r = (r * (640 - ((r * r) >> 12))) >> 10;
            q = 1024 - r;
        }
        if (x >= 0) return y >= 0 ? q : ((4096 - q) & 4095);
        return y >= 0 ? (2048 - q) : (2048 + q);
    }
}
