#include "game.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// World coordinates in metres, with positive vertical axis pointing down.
// A common near-clipped mesh serves the crane, free navigation and recovery.
typedef struct {
  float x, y, z;
} V;
#define C(r, g, b)                                                             \
  (0xff000000u | ((unsigned)(b) << 16) | ((unsigned)(g) << 8) | (unsigned)(r))
#define VIEW 186
static unsigned short depth[VIEW][W];
static uint32_t *frame;
static float cs, sn, eye, roll, base;
static Game *boat;
static int waterline[W];
static int waterTop, waterBottom;
extern const uint32_t sea[];
static float sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease(float x) {
  x = sat(x);
  return x * x * (3 - 2 * x);
}
static unsigned shade(unsigned c, int a) {
  return 0xff000000u | ((((c & 0xff00ffu) * a) >> 8) & 0xff00ffu) |
         ((((c & 0xff00u) * a) >> 8) & 0xff00u);
}
static V view(V a) {
  float x = a.x - boat->x, y = a.y - boat->y;
  return (V){x * cs - y * sn, x * sn + y * cs, a.z - eye + roll};
}
static V lerp(V a, V b, float t) {
  return (V){a.x + t * (b.x - a.x), a.y + t * (b.y - a.y),
             a.z + t * (b.z - a.z)};
}
static void quad(V a, V b, V c, V d, unsigned color, int wet) {
  V v[5] = {view(a), view(b), view(c), view(d)}, p[8];
  int n = 0;
  v[4] = v[0];
  for (int i = 0; i < 4; i++) {
    V A = v[i], B = v[i + 1];
    if (A.y >= .45f)
      p[n++] = A;
    if ((A.y >= .45f) != (B.y >= .45f))
      p[n++] = lerp(A, B, (.45f - A.y) / (B.y - A.y));
  }
  if (n < 3)
    return;
  float low = VIEW, high = 0;
  for (int i = 0; i < n; i++) {
    float r = 1 / p[i].y;
    float x = 240 + p[i].x * 220 * r, y = base + p[i].z * 220 * r;
    p[i] = (V){x, y, r * 24000};
    if (y < low)
      low = y;
    if (y > high)
      high = y;
  }
  p[n] = p[0];
  int start = (int)ceilf(low), end = (int)ceilf(high);
  if (start < 10)
    start = 10;
  if (end > VIEW)
    end = VIEW;
  if (wet && start < waterTop)
    start = waterTop;
  if (!wet && end > waterBottom)
    end = waterBottom;
  if (start >= end)
    return;
  for (int j = start; j < end; j++) {
    float x0 = 1e6f, x1 = -1e6f, z0 = 0, z1 = 0;
    for (int i = 0; i < n; i++) {
      V A = p[i], B = p[i + 1];
      if ((A.y <= j) == (B.y <= j))
        continue;
      V m = lerp(A, B, (j - A.y) / (B.y - A.y));
      if (m.x < x0) {
        x0 = m.x;
        z0 = m.z;
      }
      if (m.x > x1) {
        x1 = m.x;
        z1 = m.z;
      }
    }
    if (x1 <= x0 || x0 >= 470 || x1 < 10)
      continue;
    int l = x0 < 10 ? 10 : (int)ceilf(x0), r = x1 >= 470 ? 470 : (int)ceilf(x1);
    float step = (z1 - z0) / (x1 - x0), q = z0 + step * (l - x0);
    unsigned col = wet ? shade(color, 245 - (j >> 1)) : color;
    for (int x = l; x < r; x++, q += step) {
      if ((j >= waterline[x]) != wet)
        continue;
      if (q + .25f >= depth[j][x]) {
        depth[j][x] = (unsigned short)q;
        frame[j * STRIDE + x] = col;
      }
    }
  }
}
static void box(float x, float y, float z, float w, float h, float top,
                unsigned c) {
  V a = {x, y, z}, b = {x + w, y, z}, d = {x, y + h, z}, f = {x + w, y + h, z};
  V A = {x, y, z - top}, B = {x + w, y, z - top}, D = {x, y + h, z - top},
    F = {x + w, y + h, z - top};
  quad(a, b, B, A, c, 0);
  quad(d, f, F, D, shade(c, 183), 0);
  quad(a, d, D, A, shade(c, 157), 0);
  quad(b, f, F, B, shade(c, 205), 0);
  quad(A, B, F, D, c, 0);
  quad(a, b, f, d, shade(c, 119), 0);
}
static void spar(V a, V b, float w, unsigned c) {
  V l = a, r = b;
  l.x += w;
  r.x += w;
  quad(a, l, r, b, c, 0);
  l = a;
  r = b;
  l.z += w;
  r.z += w;
  quad(a, l, r, b, shade(c, 205), 0);
  l = a;
  r = b;
  l.y += w;
  r.y += w;
  quad(a, l, r, b, c, 0);
}
int ship_inside(float x, float y) {
  return y > 10.55f && y < 17.45f && x > -20.5f && x < 5.5f &&
         x < 5.7f - 1.15f * fabsf(y - 14);
}
static void vessel(float dist) {
  // Horizontal rings define stern, chamfered bow, boot stripe and keel.
  static const float outline[][2] = {{-20, 12},  {-18, 11}, {-4, 11},
                                     {1, 11.35}, {5, 14},   {1, 16.65},
                                     {-4, 17},   {-18, 17}, {-20, 16}};
  static const float z[] = {-2.85f, -2.62f, -.58f, 0, .62f, 2.1f, 2.85f};
  static const float scale[] = {1, .995f, .96f, .95f, .925f, .84f, .72f};
  static const unsigned cols[] = {C(124, 137, 135), C(53, 66, 79),
                                  C(166, 60, 37),   C(50, 72, 76),
                                  C(27, 65, 68),    C(18, 45, 51)};
  for (int k = 0; k < 6; k++) {
    if (k >= 3 && waterTop == VIEW)
      continue;
    if (k < 3 && waterBottom == 0)
      continue;
    V ring[2][10];
    for (int i = 0; i < 10; i++)
      for (int j = 0; j < 2; j++) {
        float s = scale[k + j];
        ring[j][i] = (V){-8 + (outline[i % 9][0] + 8) * s,
                         14 + (outline[i % 9][1] - 14) * s, z[k + j]};
      }
    for (int i = 0; i < 9; i++) {
      unsigned col = shade(
          cols[k], (int[]){151, 248, 223, 181, 137, 181, 215, 148, 114}[i]);
      quad(ring[0][i], ring[0][i + 1], ring[1][i + 1], ring[1][i], col, k >= 3);
      if (k == 0 || k == 5) {
        V m = {-8, 14, k ? 2.85f : -2.85f};
        quad(m, ring[k ? 1 : 0][i], ring[k ? 1 : 0][i + 1], m,
             k ? C(13, 38, 47) : C(79, 78, 70), k != 0);
      }
    }
  }
  if (!waterBottom)
    return;
  unsigned ivory = C(146, 153, 149), dark = C(47, 56, 66),
           light = C(255, 195, 104), rim = C(87, 97, 103),
           yellow = C(202, 124, 39);
  box(-11, 11.55, -2.85, 8.5, 4.9, 1.9, ivory);
  box(-11.15, 11.45, -4.75, 8.8, 5.1, .22, dark);
  box(-9.45, 11.85, -4.97, 6, 4.3, 1.7, C(185, 180, 159));
  box(-9.7, 11.68, -6.67, 6.45, 4.64, .26, rim);
  for (int side = 0; side < 2; side++) {
    float y = side ? 16.17 : 11.77;
    for (int i = 0; i < 6; i++)
      box(-9.17 + i * .94f, y, -5.43, .68, .08, .86, i == 1 ? dark : light);
    y = side ? 16.46 : 11.45;
    for (int i = 0; i < 7; i++)
      box(-10.68 + i * 1.14f, y, -3.46, .65, .09, .63,
          i % 3 == 1 ? light : dark);
    if (dist < 95) {
      for (int i = 0; i < 6; i++) {
        float x = -16.6f + i * 2.35f;
        box(x, side ? 16.99 : 10.91, -1.37, .46, .10, .46, C(18, 27, 34));
        box(x + .07, side ? 17.1 : 10.87, -1.44, .32, .04, .32,
            i % 3 ? light : rim);
      }
      float rail = side ? 16.94 : 11.06;
      spar((V){-18, rail, -3.57}, (V){.3, rail, -3.57}, .062, rim);
      for (int i = 0; i < 14; i++)
        box(-18 + i * 1.39f, rail, -2.86, .066, .055, .72, rim);
    }
  }
  for (int i = 0; i < 4; i++)
    box(-3.43, 12.12 + i * .97f, -5.45, .06, .65, .82, light);
  box(-8.1, 13, -6.93, .16, .17, 2.95, rim);
  box(-9.2, 13, -8.6, 2.32, .1, .11, ivory);
  box(-8.13, 13, -9.88, .23, .23, .19, C(255, 86, 42));
  box(-16.5, 12, -2.85, 1.95, 2, 1.5, dark);
  box(-16.12, 12.5, -4.35, 1.17, 1.1, 2.2, yellow);
  spar((V){-15.7, 12.8, -6.35}, (V){-12.5, 10, -8.55}, .52, yellow);
  spar((V){-12.5, 10, -8.55}, (V){0, 0, -8.55}, .38, yellow);
  spar((V){-15.4, 12.73, -5}, (V){-12.3, 10, -8.12}, .18, ivory);
  spar((V){0, 0, -8.4}, (V){0, 0, -5.7}, .045, rim);
  box(-.12, -.12, -5.55, .29, .26, .38, yellow);
}
static int round_shift(float a) { return (int)(a >= 0 ? a + .5f : a - .5f); }
void ship_view(Game *g, uint32_t *fb) {
  boat = g;
  frame = fb;
  sn = sinf(g->heading);
  cs = cosf(g->heading);
  float dist = sqrtf(g->x * g->x + g->y * g->y), t = g->clock;
  float bob = sinf(t * 1.35f) * .065f;
  roll = .06f * sinf(t * 1.07f);
  eye = g->z - 1.25f + bob;
  base =
      99 - g->pitch - 27 * ease(-eye / 5.25f) - 27 * ease((eye + 1.25f) / 4.5f);
  float seam = base - 128 * eye;
  waterTop = VIEW;
  waterBottom = 0;
  for (int x = 0; x < W; x++) {
    int row = (int)(seam + 2.6f * sinf(x * .056f + t * 2) +
                    1.2f * sinf(x * .149f - t * 3));
    waterline[x] = row;
    if (row < waterTop)
      waterTop = row < 0 ? 0 : row;
    if (row > waterBottom)
      waterBottom = row > VIEW ? VIEW : row;
  }
  int hd = round_shift(g->heading * 220);
  if (hd > 691)
    hd -= 1382;
  // Keep the moon fixed in world space while the pilot turns. Other azimuths
  // use star-only tiles.
  int lookup[W];
  for (int x = 0; x < W; x++) {
    int u = x + hd;
    lookup[x] = (u >= 0 && u < W) ? u : ((u + 1440) % 224);
  }
  if (waterBottom > 0) {
    for (int y = 10; y < waterBottom; y++) {
      int sy = (int)(y + 112 - base);
      if (sy < 0)
        sy = 0;
      if (sy > 271)
        sy = 271;
      int ripple = sy < 112 ? 0
                            : round_shift(4 * sinf(t * 2 + y * 1.23f) +
                                          2 * sinf(t * 3 + y * .23f));
      const uint32_t *src = sea + sy * 480;
      for (int x = 10; x < 470; x++)
        if (y < waterline[x]) {
          int sx = lookup[x] + ripple;
          if (sx < 0)
            sx += 224;
          if (sx >= 480)
            sx -= 224;
          fb[y * STRIDE + x] = src[sx];
        }
    }
  }
  if (waterTop < VIEW) {
    int strength = (int)(118 * (1 - ease((eye - 1) / 8)));
    if (strength)
      for (int y = waterTop; y < VIEW; y++) {
        int a = strength * (200 - y) / 200;
        for (int x = 10; x < 470; x += 2)
          if (y >= waterline[x]) {
            unsigned c = fb[y * STRIDE + x];
            unsigned ray = (unsigned)(a * (60 + ((x + y / 3) % 57) / 3) / 100);
            c += C(0, ray / 2, ray / 2) & 0xffffff;
            fb[y * STRIDE + x] = fb[y * STRIDE + x + 1] = c;
          }
      }
  }
  if (dist < 230 && eye < 37) {
    memset(depth, 0, sizeof depth);
    vessel(dist);
  }
  if (waterTop < VIEW && waterBottom > 0) {
    for (int x = 10; x < 470; x++) {
      int y = waterline[x];
      if (y > 10 && y < VIEW - 1) {
        fb[y * STRIDE + x] = C(102, 157, 164);
        fb[(y + 1) * STRIDE + x] = C(29, 69, 78);
      }
    }
  }
  if (eye > -.9f && eye < 7) {
    for (int i = 0; i < 43; i++) {
      int x = (i * 117 + 29) % 452 + 14,
          y = 186 - ((int)(t * (28 + i % 15)) + i * 91) % 182;
      if (y > waterline[x] + 3 && y > 11 && y < 184) {
        int r = i % 3 + 1;
        fb[y * STRIDE + x] = C(89, 144, 152);
        fb[y * STRIDE + x + 1] = C(145, 181, 177);
        fb[(y + 1) * STRIDE + x - r] = C(68, 106, 119);
        fb[(y + 1) * STRIDE + x + r] = C(71, 119, 135);
      }
    }
  }
  // Lines tension as the crane lifts, and slip out of view during descent.
  float cable =
      g->lift > 0 ? ease(g->lift / 1.6f) : 1 - ease((g->launch - 4.1f) / 1.9f);
  if (cable > 0)
    for (int y = 10; y < VIEW; y++)
      for (int side = 0; side < 2; side++) {
        int x = (int)(cable * (42 - y * .052f));
        if (side)
          x = 475 - x;
        for (int i = 0; i < 5; i++)
          fb[y * STRIDE + x + i] = (y + i) % 6 == 0 ? C(81, 87, 83)
                                   : i == 0         ? C(13, 16, 19)
                                                    : C(36, 38, 41);
      }
}
