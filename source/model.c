#include "game.h"
#include <math.h>
#include <string.h>
// Visible rectangular voxel faces from creatures.py. Positions stay in
// bone-local units until the last transform. View space is right, ahead, down.
typedef struct {
  int8_t at[3];
  uint8_t width, height, normal, color, bone;
} Face;
typedef struct {
  uint32_t count[2];
  Face faces[];
} Models;
extern const Models geometry;
typedef struct {
  float x, y, z;
} V;
typedef struct {
  V base, axis[3];
  float viewer[3];
  uint32_t colors[6][17];
} Bone;
static Bone bones[8];
unsigned short scene_depth[188][240];
static uint32_t *pixels;
static int center;

static V add(V p, V q, float k) {
  return (V){p.x + q.x * k, p.y + q.y * k, p.z + q.z * k};
}
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static V offset(Bone *b, V p) {
  return add(add(add(b->base, b->axis[0], p.x), b->axis[1], p.y), b->axis[2],
             p.z);
}
static void rotate(Bone *b, int i, int j, float a) {
  V u = b->axis[i], v = b->axis[j];
  float s = sinf(a), c = cosf(a);
  b->axis[i] = add(add((V){0}, u, c), v, s);
  b->axis[j] = add(add((V){0}, v, c), u, -s);
}
static void swivel(Bone *b, V pivot, float yaw, float tilt, float lean) {
  V v = offset(b, pivot);
  if (yaw)
    rotate(b, 1, 0, yaw);
  if (tilt)
    rotate(b, 1, 2, tilt);
  if (lean)
    rotate(b, 2, 0, lean);
  b->base = add(b->base, add(v, offset(b, pivot), -1), 1);
}
static void shade(Bone *b, float light, float fog, float scale) {
  static const uint8_t rgb[][3] = {
      {0, 0, 0},       {34, 59, 76},   {49, 83, 98},    {99, 131, 136},
      {51, 103, 114},  {7, 10, 15},    {168, 61, 24},   {253, 156, 58},
      {219, 214, 177}, {0, 0, 0},      {140, 145, 129}, {181, 181, 149},
      {38, 32, 31},    {101, 103, 84}, {47, 70, 53},    {81, 91, 58},
      {255, 247, 193}};
  for (int axis = 0; axis < 3; axis++) {
    V a = b->axis[axis];
    b->viewer[axis] = -dot(b->base, a) / dot(a, a);
    for (int s = 0; s < 2; s++) {
      float facing =
          (s ? 1 : -1) * (-.81f * a.y - .37f * a.z - .28f * a.x) / scale;
      float illum = sat(light * (.42f + .66f * sat(facing)));
      for (int m = 1; m <= 16; m++) {
        int eye = m == 6 || m == 7 || m == 16;
        float w = eye ? sat(fog * 3) : illum;
        int r = rgb[m][0] * w * (eye ? 1 : .84f) + 4 * (1 - w);
        int g = rgb[m][1] * w + 13 * (1 - w);
        int blue = rgb[m][2] * w + 19 * (1 - w);
        b->colors[axis * 2 + s][m] = 0xff000000u | (blue << 16) | (g << 8) | r;
      }
    }
  }
}
static V lerp(V p, V q, float f) { return add(p, add(q, p, -1), f); }
static void draw_face(const Face *f) {
  Bone *b = bones + f->bone;
  int axis = f->normal / 2;
  if ((b->viewer[axis] > f->at[axis]) != (f->normal & 1))
    return;
  V a = offset(b, (V){f->at[0], f->at[1], f->at[2]});
  V v[5], p[8];
  v[0] = v[4] = a;
  v[1] = add(a, b->axis[(axis + 1) % 3], f->width);
  v[2] = add(v[1], b->axis[(axis + 2) % 3], f->height);
  v[3] = add(a, b->axis[(axis + 2) % 3], f->height);
  int n = 0;
  for (int i = 0; i < 4; i++) {
    V u = v[i], w = v[i + 1];
    if (u.y >= 1)
      p[n++] = u;
    if ((u.y >= 1) != (w.y >= 1))
      p[n++] = lerp(u, w, (1 - u.y) / (w.y - u.y));
  }
  if (n < 3)
    return;
  float low = 186, high = 10, left = 235, right = 5;
  for (int i = 0; i < n; i++) {
    float q = 1 / p[i].y, x = 120 + p[i].x * 110 * q,
          y = center + p[i].z * 220 * q;
    p[i] = (V){x, y, q * 24000};
    if (y < low)
      low = y;
    if (y > high)
      high = y;
    if (x < left)
      left = x;
    if (x > right)
      right = x;
  }
  if (right <= 5 || left >= 235 || high <= 10 || low >= 186)
    return;
  p[n] = p[0];
  int start = low < 10 ? 10 : (int)ceilf(low),
      end = high > 186 ? 186 : (int)ceilf(high);
  uint32_t c = b->colors[f->normal][f->color];
  if (f->color != 6 && f->color != 7 && f->color != 16) {
    // Break up broad flat areas with subtle stepped variations.
    unsigned tint =
        ((unsigned)(f->at[0] * 73 + f->at[1] * 13 + f->at[2] * 37) & 7u);
    c -= ((c >> 4) & 0x000f0f0fu) * (tint >> 1);
  }
  for (int j = start; j < end; j++) {
    float l = 1e6f, r = -1e6f, z0 = 0, z1 = 0;
    for (int i = 0; i < n; i++) {
      V u = p[i], w = p[i + 1];
      if ((u.y <= j) == (w.y <= j))
        continue;
      V mid = lerp(u, w, (j - u.y) / (w.y - u.y));
      if (mid.x < l) {
        l = mid.x;
        z0 = mid.z;
      }
      if (mid.x > r) {
        r = mid.x;
        z1 = mid.z;
      }
    }
    if (l >= r || l >= 235 || r < 5)
      continue;
    int x0 = l < 5 ? 5 : (int)ceilf(l), x1 = r > 235 ? 235 : (int)ceilf(r);
    float dz = (z1 - z0) / (r - l), z = z0 + (x0 - l) * dz;
    for (int x = x0; x < x1; x++, z += dz) {
      if (z < scene_depth[j][x])
        continue;
      scene_depth[j][x] = (unsigned short)z;
      uint32_t *q = pixels + STRIDE * j + x * 2;
      q[0] = q[1] = c;
    }
  }
}
static void hunter(Game *g, Beast *b) {
  float t = b->phase;
  for (int i = 0; i < 8; i++) {
    bones[i].base.z += .17f * sinf(t);
    swivel(&bones[i], (V){0}, .038f * sinf(t), .036f * cosf(.5f * t), 0);
  }
  float gape =
      b->attack > 0 ? .78f * sat((.58f - b->attack) * 4) : .06f * (1 + cosf(t));
  swivel(&bones[1], (V){0, 10, -3}, 0, -gape, 0);
  swivel(&bones[2], (V){0, -7, 0}, .45f * sinf(t), 0, 0);
  for (int i = 0; i < 5; i++)
    swivel(&bones[3 + i], (V){2 * i - 4, 8, -5}, 0, -.17f + .2f * sinf(t + i),
           .16f * cosf(.8f * t + i));
  (void)g;
}
static void giant(Game *g, Beast *b, float scale) {
  float gait = cosf(b->phase) * (g->foot_event & 1 ? -1 : 1) * b->pace;
  float breath = .12f * sinf(g->clock * 2.7f);
  for (int i = 0; i < 4; i++)
    bones[i].base.z += b->crouch + breath - .28f * fabsf(gait);
  float look = b->alert > 0 ? atan2f(g->x - b->x, g->y - b->y) - b->yaw : 0;
  if (look > PI)
    look -= 2 * PI;
  if (look < -PI)
    look += 2 * PI;
  float tilt = b->alert > 0 ? -.69f * sat((g->z - b->z + 31) / 23) : -.19f;
  swivel(&bones[1], (V){0, 4, 53}, .7f * (sat(look + .5f) - .5f), tilt,
         .18f + .08f * sinf(g->clock * 1.5f));
  for (int i = 0; i < 2; i++) {
    float s = i ? 1 : -1;
    Bone *arm = &bones[2 + i], *leg = &bones[4 + i];
    float swing = -s * gait * .18f + .07f + b->crouch * .064f, lean = -s * .02f;
    if (i && (b->attack > 0 || b->cool > 4.9f)) {
      float a = 1.55f - b->attack;
      if (b->attack > 0) {
        float up = sat(a / .94f), down = sat((a - 1.08f) / .47f);
        swing += up * (2.62f - swing);
        swing += (b->aim - .12f - swing) * down * down;
        lean = -.26f * up + .53f * down;
      } else {
        float recover = sat((b->cool - 4.9f) / .9f);
        swing += (b->aim - .12f - swing) * recover;
        lean += .29f * recover;
      }
    }
    swivel(arm, (V){s * 9, 0, 46}, 0, swing, lean);
    // Keep each foot at its own patch of ground and lift only the moving foot.
    float ahead = s * gait * 3.1f, side = s * 5 * scale;
    float x = b->x + cosf(b->yaw) * side + sinf(b->yaw) * ahead;
    float y = b->y - sinf(b->yaw) * side + cosf(b->yaw) * ahead;
    float foot = floor_depth(x, y) - b->z;
    if (i == (int)(g->foot_event & 1))
      foot -= sinf(b->phase) * 1.28f * b->pace;
    V old = leg->axis[2];
    leg->base.z += b->crouch;
    foot -= b->crouch;
    leg->axis[2] = add(old, old, foot / (28 * scale));
    leg->axis[2] = add(leg->axis[2], leg->axis[1], -ahead / (28 * scale));
    leg->base = add(leg->base, add(old, leg->axis[2], -1), 28);
  }
}
void enemies_draw(Game *g, uint32_t *frame, int horizon) {
  pixels = frame;
  center = horizon;
  float sn = sinf(g->heading), cs = cosf(g->heading);
  for (int k = 0; k < COUNT_BEASTS; k++) {
    Beast *b = g->enemy + k;
    float dx = b->x - g->x, dy = b->y - g->y, dz = b->z - g->z;
    float x = dx * cs - dy * sn, y = dx * sn + dy * cs, z = dz - (k ? 17 : 0);
    float d = sqrtf(x * x + y * y + z * z);
    float visibility = g->lights ? 100 : 35;
    if (d >= visibility || y < -14 || fabsf(x) > y * 1.12f + 24 ||
        fabsf(z) > .75f * y + 29)
      continue;
    float a = b->yaw - g->heading, s = k ? .54f : .385f, u = cosf(a) * s,
          v = sinf(a) * s;
    for (int i = 0; i < (k ? 6 : 8); i++) {
      Bone *p = bones + i;
      p->base = (V){x, y, dz};
      p->axis[0] = (V){u, -v, 0};
      p->axis[1] = (V){v, u, 0};
      p->axis[2] = (V){0, 0, -s};
    }
    if (k)
      giant(g, b, s);
    else
      hunter(g, b);
    float fog = sat((visibility - d) / visibility);
    float light = (g->lights ? 1.18f : .21f) * fog;
    for (int i = 0; i < (k ? 6 : 8); i++)
      shade(bones + i, light, fog, s);
    const Face *f = geometry.faces + (k ? geometry.count[0] : 0);
    for (unsigned i = 0; i < geometry.count[k]; i++)
      draw_face(f + i);
  }
}
