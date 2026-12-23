/* Hojas de los rayos (6645F0 y 664B90) en nativo; las usan m44B730.c y m44AC90.c */
#ifndef RAYO_HOJAS_H
#define RAYO_HOJAS_H
/* 6645F0: s = inicio del rayo, e = fin, k = factores de pendiente; caja (A,B)-(C,D) */
static inline int m44B_caja(float sx, float sy, float ex, float ey, float k0, float k1, float A, float B, float C, float D) {
    float t;
    if (sy >= B && D >= sy && sx >= A && C >= sx) return 1;
    if (ey >= B && D >= ey && ex >= A && C >= ex) return 1;
    if (A > sx && ex > A) { t = (ey - sy) * (A - sx); t = t * k0; t = t + sy; if (t >= B && D >= t) return 1; }
    if (B > sy && ey > B) { t = (ex - sx) * (B - sy); t = t * k1; t = t + sx; if (t >= A && C >= t) return 1; }
    if (sx > C && C > ex) { t = (ey - sy) * (C - sx); t = t * k0; t = t + sy; if (t >= B && D >= t) return 1; }
    if (sy > D && D > ey) { t = (ex - sx) * (D - sy); t = t * k1; t = t + sx; if (t >= A && C >= t) return 1; }
    return 0;
}
/* 664B90: rayo r (sx,sy,ex,ey) contra el segmento g (ax,ay,bx,by); punto de corte en *hx,*hy */
static inline int m44B_corte(const float *r, const float *g, float *hx, float *hy) {
    float d1x = r[2] - r[0], d1y = r[3] - r[1], d2x = g[2] - g[0], d2y = g[3] - g[1];
    float den = d2x * d1y - d2y * d1x;
    float ab = FB32(BITS32(den) & BITS32(MF32(g_img + 0x1502558u)));
    if (MF32(g_img + 0x150255Cu) >= ab) return 0;
    float qx = g[0] - r[0], qy = g[1] - r[1];
    float u = qy * d1x - qx * d1y, v = qy * d2x - qx * d2y;
    float lo = den * MF32(g_img + 0x1502560u), hi = den - lo;
    if (!(u >= lo) || !(hi >= u) || !(v >= lo) || !(hi >= v)) return 0;
    float tx = v * d1x, ty = v * d1y, k = MF32(g_img + 0x1502564u) / den;
    *hx = r[0] + k * tx; *hy = r[1] + k * ty;
    return 1;
}
#endif
