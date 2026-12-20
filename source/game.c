#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clamp(float x, float a, float b) { return maxf(a, minf(b, x)); }
static float d3(float x, float y, float z) {
  return sqrtf(x * x + y * y + z * z);
}
static float dist(Game *g, Object *o) {
  return d3(o->x - g->x, o->y - g->y, o->z - g->z);
}
static float rng(int n) {
  uint32_t x = (uint32_t)n * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28) + 4)) ^ x) * 277803737u;
  return ((x >> 22) ^ x) % 10000 / 10000.0f;
}
extern const unsigned short terrain[];
extern const uint32_t dashboard[];
extern const unsigned char glyph[];
static int bottom(float x, float y) {
  return terrain[((int)(y + 512)) * 1024 + (int)(x + 512)] & 511;
}
void game_init(Game *g, int best) {
  memset(g, 0, sizeof(*g));
  g->best = best;
  game_start(g);
  g->mode = MODE_TITLE;
}
void game_start(Game *g) {
  int best = g->best, en = g->en, dirty = g->config_dirty;
  unsigned prev = g->prev;
  memset(g, 0, sizeof(*g));
  g->best = best;
  g->en = en;
  g->config_dirty = dirty;
  g->prev = prev;
  g->mode = MODE_PLAY;
  g->z = -4;
  g->oxygen = 100;
  g->battery = 100;
  g->hull = 100;
  g->lights = 1;
  Object o[SZ] = {{18, 105, 48, 1, 0},   {-92, 170, 77, 1, 0},
                  {143, 215, 105, 1, 0}, {0, 0, 0, 0, 0},
                  {32, 130, 54, 2, 0},   {-115, 185, 84, 2, 0},
                  {160, 237, 112, 2, 0}, {-38, 70, 72, 3, 0}};
  memcpy(g->obj, o, sizeof(o));
  g->mx = -130;
  g->my = 180;
  g->mz = 61;
  g->notice = 5;
}
static float approach(float speed, float target, float delta) {
  return speed + clamp(target - speed, -delta, delta);
}
static float ease(float t) {
  t = clamp(t, 0, 1);
  return t * t * (3 - 2 * t);
}
static void title(Game *g) {
  game_start(g);
  g->mode = MODE_TITLE;
}
static void settings(Game *g) {
  g->back = g->mode;
  g->pending = g->en;
  g->mode = MODE_SETTINGS;
}
void game_step(Game *g, unsigned held, float ax, float ay, float dt) {
  unsigned p = held & ~g->prev;
  g->prev = held;
  dt = clamp(dt, 0, .1f);
  if (g->mode == MODE_SETTINGS) {
    if (p & (LEFT | RIGHT | UP | DOWN))
      g->pending ^= 1;
    if (p & COLLECT) {
      g->en = g->pending;
      g->config_dirty = 1;
      g->mode = g->back;
    } else if (p & CANCEL)
      g->mode = g->back;
    return;
  }
  if (g->mode == MODE_TITLE) {
    g->clock += dt;
    if (p & UP)
      g->menu = (g->menu + 3) % 4;
    if (p & DOWN)
      g->menu = (g->menu + 1) % 4;
    if (p & SONAR)
      g->mode = MODE_HELP;
    else if (p & LIGHT)
      settings(g);
    else if (p & (START | COLLECT)) {
      if (g->menu == 0)
        game_start(g);
      else if (g->menu == 1)
        settings(g);
      else if (g->menu == 2)
        g->mode = MODE_HELP;
      else
        g->quit = 1;
    }
    return;
  }
  if (g->mode == MODE_HELP) {
    if (p & (CANCEL | START | COLLECT))
      g->mode = MODE_TITLE;
    return;
  }
  if (g->mode == MODE_WIN || g->mode == MODE_LOSE) {
    if (p & (START | COLLECT))
      title(g);
    return;
  }
  if (p & START) {
    g->mode = g->mode == MODE_PAUSE ? MODE_PLAY : MODE_PAUSE;
    return;
  }
  if (g->mode == MODE_PAUSE) {
    if (p & CANCEL)
      title(g);
    else if (p & LIGHT)
      settings(g);
    return;
  }
  g->clock += dt;
  if (g->lift > 0) {
    g->lift += dt;
    // Ease the slings toward the launch point before lifting the cabin.
    float a = 1 - ease(g->lift / 3.8f);
    g->x = g->liftx * a;
    g->y = g->lifty * a;
    g->heading = g->lifta * a;
    if (g->heading < 0)
      g->heading += 2 * PI;
    g->pitch = g->liftPitch * a;
    g->z = -4 * ease((g->lift - 1.6f) / 4.3f);
    if (g->lift >= 6.3f) {
      g->mode = MODE_WIN;
      g->lift = 0;
      g->score = (int)(g->oxygen * 5 + g->hull * 3 + g->battery * 2);
      if (g->score > g->best) {
        g->best = g->score;
        g->save_dirty = 1;
      }
    }
    return;
  }
  if (g->launch < LOWER) {
    if (!g->launch && !(p & (DIVE | COLLECT)))
      return;
    g->launch = minf(g->launch + dt, LOWER);
    g->z = -4 + 8 * ease(g->launch / LOWER);
    return;
  }
  if (p & LOOK)
    g->pitch = g->pitch == 0 ? 48 : g->pitch > 0 ? -60 : 0;
  g->elapsed += dt;
  g->oxygen = maxf(0, g->oxygen - dt * .30f);
  g->battery = maxf(0, g->battery - dt * (g->lights ? .24f : .045f));
  g->ping = maxf(0, g->ping - dt);
  g->ping_cd = maxf(0, g->ping_cd - dt);
  g->hit = maxf(0, g->hit - dt);
  g->flash = maxf(0, g->flash - dt);
  g->notice = maxf(0, g->notice - dt);
  if (p & LIGHT)
    g->lights = !g->lights;
  if (g->battery < .1f)
    g->lights = 0;
  if ((p & SONAR) && g->ping_cd <= 0 && g->battery > 2) {
    g->battery -= 2;
    g->ping = 2.8f;
    g->ping_cd = 4;
    g->alert = 6;
  }
  float turn = clamp(ax + (!!(held & RIGHT)) - (!!(held & LEFT)), -1, 1),
        move = clamp(-ay + (!!(held & UP)) - (!!(held & DOWN)), -1, 1),
        vert = (!!(held & DIVE)) - (!!(held & RISE));
  // Full stick to cruise speed in 2.4 s. The same ramp brings the boat to rest.
  g->speed = approach(g->speed, move, dt / 2.4f);
  g->heave = approach(g->heave, vert, dt / 2.4f);
  // A shorter helm response keeps small heading corrections possible.
  g->yaw = approach(g->yaw, turn, dt / .38f);
  g->heading += g->yaw * dt * (1.45f / 1.5f);
  if (g->heading < 0)
    g->heading += 2 * PI;
  if (g->heading >= 2 * PI)
    g->heading -= 2 * PI;
  float vel = g->speed * (13.f / 1.5f) * (g->battery > .1f ? 1 : .55f);
  float nx = clamp(g->x + sinf(g->heading) * vel * dt, -500, 500);
  float ny = clamp(g->y + cosf(g->heading) * vel * dt, -500, 500);
  if (bottom(nx, ny) >= g->z - 1 && !(g->z < 3.6f && ship_inside(nx, ny))) {
    g->x = nx;
    g->y = ny;
  } else
    g->speed = 0;
  float cap = minf(300, bottom(g->x, g->y) - 2),
        floorZ = ship_inside(g->x, g->y) ? 3.6f : 0;
  g->z = clamp(g->z + g->heave * dt * 6, floorZ, cap);
  if (g->z <= floorZ || g->z >= cap)
    g->heave = 0;
  if (p & COLLECT)
    for (int i = 0; i < ART; i++)
      if (!g->obj[i].taken && dist(g, &g->obj[i]) < 16) {
        g->obj[i].taken = 1;
        g->cargo++;
        g->notice = 2;
        break;
      }
  int near = g->cargo == ART && g->z == 0 && g->x * g->x + g->y * g->y <= 100;
  if (near && !move && !turn && vert <= 0 && fabsf(g->speed) < .012f &&
      fabsf(g->yaw) < .012f)
    g->hold += dt;
  else
    g->hold = 0;
  if (g->hold >= 5 - .0001f && g->oxygen > 0 && g->hull > 0) {
    g->lift = .001f;
    g->liftx = g->x;
    g->lifty = g->y;
    g->lifta = g->heading > PI ? g->heading - 2 * PI : g->heading;
    g->liftPitch = g->pitch;
    g->speed = g->yaw = g->heave = 0;
    return;
  }
  // A light- and noise-sensitive hunter: it follows activity and loses track in
  // darkness.
  float dx = g->x - g->mx, dy = g->y - g->my, dz = g->z - g->mz,
        md = d3(dx, dy, dz);
  g->alert = maxf(0, g->alert - dt);
  if ((g->lights && md < 78) || (fabsf(g->speed) > .5f && md < 38))
    g->alert = maxf(g->alert, 2.5f);
  float targetx = g->x, targety = g->y, targetz = g->z;
  float speed = g->alert > 0 ? 11.4f : 4;
  if (g->alert <= 0) {
    targetx = -58 + 95 * sinf(g->elapsed * .14f);
    targety = 188 + 58 * cosf(g->elapsed * .12f);
    targetz = 72 + 20 * sinf(g->elapsed * .17f);
  }
  float vx = targetx - g->mx, vy = targety - g->my, vz = targetz - g->mz,
        d = maxf(1, d3(vx, vy, vz));
  g->mx += vx / d * speed * dt;
  g->my += vy / d * speed * dt;
  g->mz += vz / d * speed * dt;
  g->mz = clamp(g->mz, 4, bottom(g->mx, g->my) - 2);
  if (g->z > 1 && md < 10 && g->hit <= 0 && g->alert > 0) {
    g->hull = maxf(0, g->hull - 26);
    g->hit = 4;
    g->flash = .65f;
    g->mx -= dx / (md + .01f) * 22;
    g->my -= dy / (md + .01f) * 22;
    g->mz -= dz / (md + .01f) * 8;
    g->mx = clamp(g->mx, -500, 500);
    g->my = clamp(g->my, -500, 500);
  }
  if (g->oxygen <= 0 || g->hull <= 0) {
    g->reason = g->oxygen <= 0 ? 0 : 1;
    g->mode = MODE_LOSE;
  }
}
// Software rasterizer: native PSP-sized 32-bit ABGR framebuffer.
static uint32_t RGB(int r, int g, int b) {
  return 0xff000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}
static uint32_t *F;
static int clip_y = H;
static void rect(int x, int y, int w, int h, uint32_t c) {
  int a = x < 0 ? 0 : x, b = y < 0 ? 0 : y, e = x + w > W ? W : x + w,
      f = y + h > clip_y ? clip_y : y + h;
  if (a >= e || b >= f)
    return;
  for (int j = b; j < f; j++) {
    uint32_t *p = F + j * STRIDE + a;
    for (int i = a; i < e; i++)
      *p++ = c;
  }
}
static void pixel(int x, int y, uint32_t c) {
  if ((unsigned)x < W && (unsigned)y < (unsigned)clip_y)
    F[y * STRIDE + x] = c;
}
static void line(int x, int y, int X, int Y, uint32_t c) {
  int dx = abs(X - x), sx = x < X ? 1 : -1, dy = -abs(Y - y),
      sy = y < Y ? 1 : -1, e = dx + dy;
  for (int k = 0; k < 2000; k++) {
    pixel(x, y, c);
    if (x == X && y == Y)
      break;
    int e2 = 2 * e;
    if (e2 >= dy) {
      e += dy;
      x += sx;
    }
    if (e2 <= dx) {
      e += dx;
      y += sy;
    }
  }
}
static void disk(int x, int y, int rx, int ry, uint32_t c) {
  if (rx < 1 || ry < 1)
    return;
  int a = y - ry < 0 ? 0 : y - ry, b = y + ry >= clip_y ? clip_y - 1 : y + ry;
  if (a > b)
    return;
  for (int j = a; j <= b; j++) {
    float q = (float)(j - y) / ry;
    int r = (int)(rx * sqrtf(maxf(0, 1 - q * q)));
    rect(x - r, j, 2 * r + 1, 1, c);
  }
}
static void ring(int x, int y, int rx, int ry, uint32_t c) {
  int X = x + rx, Y = y;
  for (int i = 1; i <= 64; i++) {
    float a = i * 2 * PI / 64;
    int nx = x + (int)(cosf(a) * rx), ny = y + (int)(sinf(a) * ry);
    line(X, Y, nx, ny, c);
    X = nx;
    Y = ny;
  }
}
static void tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c) {
  int X[3] = {x0, x1, x2}, Y[3] = {y0, y1, y2};
  int lo = (int)maxf(0, minf(y0, minf(y1, y2))),
      hi = (int)minf(clip_y - 1, maxf(y0, maxf(y1, y2)));
  for (int y = lo; y <= hi; y++) {
    float a = 1e6, b = -1e6;
    for (int j = 0; j < 3; j++) {
      int k = (j + 1) % 3;
      if (Y[j] == Y[k])
        continue;
      if (y >= minf(Y[j], Y[k]) && y <= maxf(Y[j], Y[k])) {
        float x = X[j] + (float)(y - Y[j]) * (X[k] - X[j]) / (Y[k] - Y[j]);
        a = minf(a, x);
        b = maxf(b, x);
      }
    }
    if (a <= b)
      rect((int)a, y, (int)(b - a) + 1, 1, c);
  }
}
static uint32_t fog(int r, int g, int b, float d) {
  float f = clamp(1 - d / 190, .08f, 1);
  return RGB((int)(r * f + 3 * (1 - f)), (int)(g * f + 12 * (1 - f)),
             (int)(b * f + 19 * (1 - f)));
}
static int horizon;
static int project(Game *g, float x, float y, float z, int *X, int *Y,
                   float *D) {
  float dx = x - g->x, dy = y - g->y;
  float s = sinf(g->heading), c = cosf(g->heading);
  float d = dx * s + dy * c, side = dx * c - dy * s;
  if (d < 3 || d3(dx, dy, z - g->z) >= 100)
    return 0;
  *D = d;
  *X = (int)(240 + side * 215 / d);
  *Y = (int)(horizon + (z - g->z) * 215 / d);
  return *X > -350 && *X < 830 && *Y > -350 && *Y < 550;
}
static int blocked(Game *g, float x, float y, float z, float d) {
  int n = (int)d3(x - g->x, y - g->y, z - g->z);
  for (int j = 1; j < n - 1; j++) {
    float f = (float)j / n;
    if (bottom(g->x + (x - g->x) * f, g->y + (y - g->y) * f) <
        g->z + (z - g->z) * f)
      return 1;
  }
  return d < 0;
}
static void monster(Game *g) {
  int x, y;
  float d;
  if (!project(g, g->mx, g->my, g->mz, &x, &y, &d))
    return;
  if (blocked(g, g->mx, g->my, g->mz, d) || d > (g->lights ? 100 : 35))
    return;
  int r = (int)clamp(1850 / d, 6, 118);
  float bob = sinf(g->elapsed * 3);
  uint32_t c = fog(7, 18, 25, d), edge = fog(21, 42, 43, d);
  disk(x, y, r, r / 3 + 2, c);
  tri(x + r / 3, y - r / 5, x + r * 2, y - r / 2 + (int)(bob * r / 4), x + r,
      y + r / 7, c);
  tri(x + r, y, x + r * 2, y + r / 2 + (int)(bob * r / 4), x + r * 3 / 2,
      y - r / 10, c);
  tri(x - r / 4, y - r / 4, x + r / 4, y - r * 3 / 4, x + r / 2, y - r / 5,
      edge);
  for (int i = 0; i < 5; i++) {
    int q = x - r / 2 + i * r / 5;
    line(q, y + r / 4, q - r / 5,
         y + r / 2 + (int)(sinf(g->elapsed * 2 + i) * r / 7), c);
  }
  disk(x - r * 2 / 3, y - r / 10, maxf(1, r / 19), maxf(1, r / 23),
       RGB(181, 103, 71));
  line(x - r * 4 / 5, y + r / 10, x - r / 2, y + r / 6, edge);
}
#define GREEN 0xffa4ef93
#define DIM 0xff8db279
#define GOLD 0xff86dffa
#define RED 0xff6280ff
#define BLACK 0xff13110a
static int label(int x, int y, const char *s, int k, uint32_t c) {
  while (*s) {
    unsigned a = (unsigned char)*s++;
    if (a == 208 || a == 209) {
      unsigned b = (unsigned char)*s++;
      a = a == 208 ? (b == 129 ? 168 : b + 48) : (b == 145 ? 184 : b + 112);
    }
    if (x >= 0)
      for (int j = 0; j < 12; j++) {
        int mask = glyph[a * 12 + j];
        for (int i = 0; i < 8; i++)
          if (mask & (128 >> i))
            rect(x + i * k, y + j * k, k, k, c);
      }
    x += 8 * k;
  }
  return x;
}
static void mid(int y, const char *s, int k, uint32_t c) {
  int n = 0;
  for (; s[n]; n++)
    ;
  int w = 0;
  for (int i = 0; i < n; i++)
    if ((s[i] & 192) != 128)
      w += 8 * k;
  label(240 - w / 2, y, s, k, c);
}
static void msg(int y, const char *s, uint32_t c) {
  int w = 0;
  for (int i = 0; s[i]; i++)
    if ((s[i] & 192) != 128)
      w += 8;
  rect(232 - w / 2, y - 3, w + 16, 18, BLACK);
  rect(232 - w / 2, y - 3, 2, 18, c);
  mid(y, s, 1, c);
}
static uint32_t water[2][96][120], shade[11][128];
static float raylen[240];
static void init_water(void) {
  static int ready;
  if (ready)
    return;
  ready = 1;
  for (int i = 0; i < 240; i++) {
    float k = (i - 120) / 110.f;
    raylen[i] = sqrtf(1 + k * k);
  }
  for (int y = 0; y < 96; y++)
    for (int x = 0; x < 120; x++) {
      float d = (x * x * 0.000115f + (y - 51) * (y - 51) * .0004f);
      float l = 1 / (1 + d * 3);
      water[1][y][x] = RGB(3 + l * 17, 10 + l * 32, 16 + l * 32);
      water[0][y][x] = RGB(2 + l * 3, 6 + l * 7, 10 + l * 9);
    }
  int cols[][3] = {{117, 119, 107}, {97, 108, 98},   {85, 98, 94},
                   {110, 117, 110}, {120, 126, 111}, {60, 60, 55},
                   {114, 78, 56},   {143, 101, 68},  {87, 99, 94},
                   {131, 130, 116}, {57, 59, 57}};
  for (int m = 0; m < 11; m++)
    for (int i = 0; i < 128; i++) {
      float f = i / 110.f;
      shade[m][i] =
          RGB(4 + cols[m][0] * f, 14 + cols[m][1] * f, 20 + cols[m][2] * f);
    }
}
// Front-to-back height field. Each column stops drawing at its current skyline.
static void ocean(Game *g) {
  init_water();
  float sn = sinf(g->heading), cs = cosf(g->heading);
  horizon = 72 - (int)g->pitch;
  for (int y = 0; y < 188; y += 2) {
    uint32_t *p = F + y * STRIDE, *a = water[g->lights][y / 2];
    for (int i = 0; i < 120; i++) {
      uint32_t c = a[i];
      p[238 - 2 * i] = p[239 - 2 * i] = p[240 + 2 * i] = p[241 + 2 * i] = c;
    }
    memcpy(p + STRIDE, p, 480 * 4);
  }
  for (int i = 4; i < 236; i++) {
    float k = (i - 120) / 110.f, dx = sn + k * cs, dy = cs - k * sn,
          len = raylen[i];
    float beam = (g->lights ? 1.f / (1 + 2.1f * k * k) : .09f);
    int top = 188, x = 2 * i;
    for (float t = 1; t * len < 100 && top > 9; t += (t < 35 ? .76f : 1.35f)) {
      int xx = 512 + g->x + t * dx, yy = 512 + g->y + t * dy;
      if ((unsigned)xx >= 1024 || (unsigned)yy >= 1024)
        break;
      int cell = terrain[yy * 1024 + xx], m = cell >> 9;
      float dz = (cell & 511) - g->z;
      int y = horizon + (int)(dz * 220 / t);
      if (y >= top)
        continue;
      float range = t * len;
      float rr = range * range + dz * dz;
      if (rr >= 10000 && dz > 0)
        continue;
      if (y < 9)
        y = 9;
      float light = beam * (1 - range * .01f);
      int base = (int)(light * 130);
      int cap = y + (int)(180 / t);
      int noise = (xx * 17 + yy * 23) % 11;
      for (int j = y; j < top; j++) {
        int b = base * (j < cap ? 100 : 64) / 100;
        int mat = m;
        if (m >= 6 && j >= cap) {
          if (m == 7 && j >= cap + 310 / t && j < cap + 570 / t &&
              ((xx + yy) % 5 < 2))
            b /= 5;
          else if (m == 9 && j < cap + 550 / t && ((xx + yy) % 3))
            b /= 6;
          else if (j > cap + 880 / t)
            mat = 6;
          int sub = (int)((j - y) * t * .014f);
          int rust =
              ((unsigned)(xx * 53 + yy * 101 + sub * 7717) * 2654435761u) >> 27;
          if (rust < 6)
            mat = 6;
          b = b * (88 + rust) / 105;
          if ((j - cap) % 17 == 1)
            b += base / 9;
        } else if (j >= cap)
          b = b * 3 / 4;
        b = b * (150 - abs(j - 110)) / 145;
        b += noise * base / 72;
        uint32_t c = shade[mat][b > 127 ? 127 : b];
        uint32_t *q = F + j * STRIDE + x;
        q[0] = q[1] = c;
      }
      top = y;
    }
  }
  for (int i = 0; i < 123; i++) {
    int x = (int)(rng(i) * 480 + g->clock * (i % 4 + 1) - g->heading * 200 -
                  g->x * 1.6f + 4800) %
            480;
    int y =
        (int)(rng(i + 149) * 186 - g->clock * 1.6f - g->z * 3 + 18600) % 186;
    int v = (i % 5) * 8 + 28;
    if (!g->lights)
      v /= 3;
    pixel(x, y, RGB(v, v + 11, v + 14));
  }
  monster(g);
  for (int i = 0; i < 3; i++) {
    int x, y;
    float d;
    Object *o = g->obj + i;
    if (o->taken || !project(g, o->x, o->y, o->z, &x, &y, &d))
      continue;
    if (blocked(g, o->x, o->y, o->z, d))
      continue;
    int r = clamp(103 / d, 2, 16);
    uint32_t c = fog(249, 183, 63, d * 1.65f);
    tri(x - r, y, x, y - r * 2, x + r, y, c);
    tri(x - r, y, x + r, y, x, y + r, fog(142, 82, 39, d));
    line(x - r, y, x, y - r * 2, c);
    if (d < 62)
      rect(x - 1, y - r * 2 - 4, 3, 2, GOLD);
  }
}
static void radar(Game *g) {
  int x = 240, y = 222;
  float a = g->clock * 1.7f;
  for (int i = 1; i <= 3; i++)
    ring(x, y, i * 11, i * 11, RGB(23, 75, 48));
  line(x - 34, y, x + 34, y, RGB(30, 90, 52));
  line(x, y - 34, x, y + 34, RGB(30, 90, 52));
  for (int i = 16; i >= 0; i--) {
    float b = a - i * .03f;
    line(x, y, x + 33 * cosf(b), y + 33 * sinf(b),
         RGB(55 - i * 3, 200 - i * 10, 89 - i * 4));
  }
  if (g->ping > 0) {
    int r = (int)((2.8f - g->ping) * 12);
    ring(x, y, r, r, GREEN);
  }
  disk(x, y, 2, 2, GREEN);
  if (g->launch < LOWER)
    return;
  float sn = sinf(g->heading), cs = cosf(g->heading);
  for (int i = 0; i < 5; i++) {
    if (i < 3 && g->obj[i].taken)
      continue;
    float dx = (i == 4 ? g->mx : g->obj[i].x) - g->x,
          dy = (i == 4 ? g->my : g->obj[i].y) - g->y;
    float range = g->ping > 0 ? 300 : 105;
    float u = (dx * cs - dy * sn) * 32 / range,
          v = -(dx * sn + dy * cs) * 32 / range;
    if (u * u + v * v <= 1024)
      disk(x + u, y + v, 2, 2, i == 4 ? RED : i == 3 ? 0xffffda92 : GOLD);
  }
}
#define T(ru, enText) (g->en ? (enText) : (ru))
static void cockpit(Game *g) {
  for (int y = 0; y < 272; y++) {
    const uint32_t *p = dashboard + 480 * y;
    uint32_t *q = F + STRIDE * y;
    if (y >= 186 || y < 11) {
      memcpy(q, p, 480 * 4);
      continue;
    }
    for (int x = 0; x < 34; x++) {
      if (p[x] || x < 11 || x + y < 31)
        q[x] = p[x];
      if (p[479 - x] || x < 11 || x + y < 31)
        q[479 - x] = p[479 - x];
    }
    if (y >= 168)
      for (int x = 186; x < 295; x++)
        if (p[x] || x < 11 || x + y < 31)
          q[x] = p[x];
  }
  float v[] = {g->oxygen, g->battery, g->hull};
  const char *names[] = {"O2", T("АКБ", "BAT"), T("КОРП", "HULL")};
  for (int i = 0; i < 3; i++) {
    int y = 205 + i * 18;
    uint32_t c = v[i] < 25 ? RED : GREEN;
    label(25, y, names[i], 1, c);
    for (int j = 0; j < 10; j++) {
      int x = 65 + 9 * j;
      rect(x, y + 2, 7, 9, RGB(22, 46, 36));
      int h = (int)clamp((v[i] - 10 * j) * .9f, 0, 9);
      rect(x, y + 11 - h, 7, h, c);
    }
  }
  radar(g);
  char b[80];
  snprintf(b, 80, T("ГЛУБИНА  %03d М", "DEPTH    %03d M"), (int)maxf(0, g->z));
  label(324, 204, b, 1, GREEN);
  snprintf(b, 80, T("КУРС     %03d", "HEADING  %03d"),
           (int)(g->heading * 180 / PI));
  label(324, 222, b, 1, GREEN);
  ring(423, 225, 2, 2, GREEN);
  snprintf(b, 80, T("ГРУЗ      %d/3", "CARGO     %d/3"), g->cargo);
  label(324, 240, b, 1, g->cargo ? GOLD : DIM);
}
static void hud(Game *g) {
  if (g->lift > 0) {
    msg(141, T("ПОДЪЁМ НА БОРТ", "HOISTING"), GREEN);
    return;
  }
  if (!g->launch) {
    msg(146, T("L   СПУСК НА ВОДУ", "L   LOWER INTO WATER"), GOLD);
    return;
  }
  if (g->launch < LOWER)
    return;
  int t = 3;
  float d = 9999;
  for (int i = 0; i < ART; i++)
    if (!g->obj[i].taken && dist(g, g->obj + i) < d) {
      t = i;
      d = dist(g, g->obj + i);
    }
  Object *o = g->obj + t;
  float dx = o->x - g->x, dy = o->y - g->y;
  float turn = atan2f(dx, dy) - g->heading;
  while (turn > PI)
    turn -= 2 * PI;
  while (turn < -PI)
    turn += 2 * PI;
  char b[130];
  int range = (int)ceilf(sqrtf(dx * dx + dy * dy));
  snprintf(b, sizeof b, T("%s  %s%03d  %d М / %d М", "%s  %s%03d  %d M / %d M"),
           t == 3 ? T("СУДНО", "SHIP") : T("ЦЕЛЬ", "TARGET"),
           range < 4      ? "="
           : turn < -.045 ? "<"
           : turn > .045  ? ">"
                          : "=",
           (int)fabsf(turn * 180 / PI), range, (int)o->z);
  msg(20, b, t == 3 ? GREEN : GOLD);
  if (t < 3 && d < 16)
    msg(146, T("X  ПОДНЯТЬ АРТЕФАКТ", "X  RECOVER ARTIFACT"), GOLD);
  else if (g->hold > 0) {
    snprintf(b, sizeof b, T("ПОДЪЁМ ЧЕРЕЗ %d С", "HOIST IN %d S"),
             (int)ceilf(5 - g->hold));
    msg(132, b, GOLD);
    rect(162, 148, 156, 9, BLACK);
    rect(165, 151, 150, 3, RGB(56, 50, 42));
    rect(165, 151, (int)(30 * g->hold), 3, GOLD);
  } else if (ship_inside(g->x, g->y) && g->z < 4)
    msg(146, T("ПОД КОРПУСОМ   ОТОЙДИТЕ", "UNDER HULL   MOVE CLEAR"), GOLD);
  else if (t == 3 && range <= 10)
    msg(146,
        g->z == 0 ? T("ОСТАНОВИТЕСЬ НА 5 С", "HOLD STILL FOR 5 S")
                  : T("R  ВСПЛЫТЬ У СУДНА", "R  SURFACE FOR PICKUP"),
        GREEN);
  else if (g->flash > 0)
    msg(146, T("УДАР ПО КОРПУСУ", "HULL IMPACT"), RED);
  else if (g->notice > 0 && g->cargo)
    msg(146, T("ГРУЗ ЗАКРЕПЛЁН", "CARGO SECURED"), GREEN);
  else if (g->alert > 0 && d3(g->mx - g->x, g->my - g->y, g->mz - g->z) < 65)
    msg(146, T("КОНТАКТ РЯДОМ", "CONTACT NEARBY"), RED);
  else if (t == 3 && g->z == 0)
    msg(146, T("ПОДОЙДИТЕ К ЗОНЕ ПОДЪЁМА", "APPROACH THE PICKUP POINT"), GOLD);
  else if (bottom(g->x, g->y) - g->z < 3)
    msg(146, T("ДНО   R ВЫШЕ", "SEABED   R ASCEND"), GOLD);
  label(24, 163, g->lights ? T("СВЕТ +", "LAMP +") : T("СВЕТ -", "LAMP -"), 1,
        DIM);
  label(392, 163, g->ping_cd > 0 ? T("ЗАРЯД", "WAIT") : T("СОНАР", "SONAR"), 1,
        g->ping_cd > 0 ? GOLD : GREEN);
  if (g->hull < 30 && ((int)(g->clock * 2) & 1))
    label(335, 179, T("! КОРПУС !", "! HULL !"), 1, RED);
  if (g->flash > 0) {
    rect(12, 35, 3, 118, RED);
    rect(465, 35, 3, 118, RED);
  }
}
void game_draw(Game *g, uint32_t *fb) {
  F = fb;
  clip_y = 190;
  if (g->z > 0.15f || g->pitch > 0)
    ocean(g);
  if (g->z < 39)
    ship_view(g, fb);
  clip_y = H;
  cockpit(g);
  if (g->mode == MODE_PLAY) {
    hud(g);
    return;
  }
  if (g->mode == MODE_TITLE) {
    rect(45, 28, 193, 131, RGB(46, 69, 67));
    rect(46, 29, 191, 129, BLACK);
    label(60, 37, "A B Y S S", 2, GREEN);
    label(60, 62, T("НОЧНАЯ ВАХТА  0.3", "NIGHT WATCH   0.3"), 1, DIM);
    const char *items[] = {T("ПОГРУЖЕНИЕ", "DIVE"), T("НАСТРОЙКИ", "SETTINGS"),
                           T("УПРАВЛЕНИЕ", "CONTROLS"), T("ВЫХОД", "QUIT")};
    for (int i = 0; i < 4; i++) {
      int y = 83 + 17 * i;
      if (g->menu == i) {
        rect(51, y - 2, 181, 16, RGB(27, 46, 43));
        label(60, y, ">", 1, GOLD);
      }
      label(76, y, items[i], 1, g->menu == i ? GOLD : GREEN);
    }
    return;
  }
  rect(59, 25, 362, 140, DIM);
  rect(60, 26, 360, 138, BLACK);
  if (g->mode == MODE_SETTINGS) {
    mid(38, T("НАСТРОЙКИ", "SETTINGS"), 2, GREEN);
    mid(75, T("ЯЗЫК / LANGUAGE", "LANGUAGE / ЯЗЫК"), 1, DIM);
    mid(95, g->pending ? "< ENGLISH >" : "< РУССКИЙ >", 2, GOLD);
    mid(136, T("X  ПРИМЕНИТЬ      O  НАЗАД", "X  APPLY      O  BACK"), 1,
        GREEN);
  } else if (g->mode == MODE_HELP) {
    mid(33, T("УПРАВЛЕНИЕ", "CONTROLS"), 1, GOLD);
    mid(52,
        T("СТИК / СТРЕЛКИ   ХОД И ПОВОРОТ", "STICK / D-PAD   MOVE AND STEER"),
        1, GREEN);
    mid(68, T("L / R   ГЛУБЖЕ / ВЫШЕ", "L / R   DIVE / ASCEND"), 1, GREEN);
    mid(84,
        T("КВАДРАТ   СВЕТ     ТРЕУГОЛЬНИК   СОНАР",
          "SQUARE   LAMP     TRIANGLE   SONAR"),
        1, GREEN);
    mid(100, T("SELECT   НАКЛОН КАМЕРЫ", "SELECT   CAMERA TILT"), 1, GREEN);
    mid(116,
        T("X   ПОДНЯТЬ ГРУЗ    START   ПАУЗА",
          "X   RECOVER CARGO    START   PAUSE"),
        1, GREEN);
    mid(142, T("X   НАЗАД", "X   BACK"), 1, GOLD);
  } else if (g->mode == MODE_PAUSE) {
    mid(43, T("ПАУЗА", "PAUSED"), 2, GREEN);
    mid(83, T("START   ПРОДОЛЖИТЬ", "START   RESUME"), 1, GOLD);
    mid(105, T("КВАДРАТ   НАСТРОЙКИ", "SQUARE   SETTINGS"), 1, GREEN);
    mid(127, T("КРУГ   ПОКИНУТЬ МИССИЮ", "CIRCLE   ABANDON DIVE"), 1, DIM);
  } else {
    int win = g->mode == MODE_WIN;
    char b[80];
    mid(49,
        win ? T("ВЫ НА БОРТУ", "BACK ON BOARD")
            : T("СИГНАЛ ПОТЕРЯН", "SIGNAL LOST"),
        2, win ? GREEN : RED);
    snprintf(b, sizeof b, T("ОЧКИ %d    РЕКОРД %d", "SCORE %d    BEST %d"),
             g->score, g->best);
    mid(93,
        win         ? b
        : g->reason ? T("КОРПУС РАЗРУШЕН", "HULL BREACHED")
                    : T("КИСЛОРОД ИСЧЕРПАН", "OXYGEN DEPLETED"),
        1, GOLD);
    mid(134, T("X   В МЕНЮ", "X   MAIN MENU"), 1, DIM);
  }
}
