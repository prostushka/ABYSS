#include "game.h"
#include <math.h>
#include <string.h>
// Visible rectangular voxel faces from creatures.py. Positions stay in
// bone-local units until the last transform. View space is right, ahead, down.
typedef struct {
  int8_t at[3];
  // normal: bits 0..2 axis/sign, 3..5 occlusion, 6..7 rim.
  uint8_t width, height, normal, color, bone;
} Face;
typedef struct {
  uint16_t count;
  int8_t lo[3], hi[3];
} Batch;
typedef struct {
  uint32_t hunter;
  Batch batches[7]; // torso, head (near/far), left arm/leg, right arm/leg
  Face faces[];
} Models;
extern const Models geometry;
typedef struct {
  float x, y, z;
} V;
typedef struct {
  V base, axis[3];
  float viewer[3];
  uint32_t rim;
  uint32_t colors[6][24];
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
// The same lamp gives the Wanderer a warm underside and a cold upper rim.
// Compute colour per bone and face direction, never per screen pixel.
static void shade_walker(Bone *b, float light, float scale) {
  b->rim = ((uint32_t)(22 * light) << 16) | ((uint32_t)(15 * light) << 8) |
           (uint32_t)(6 * light);
  static const uint8_t rgb[][3] = {
      [5] = {7, 8, 7}, [10] = {157, 152, 144}, {186, 173, 149}, {24, 19, 17},
      {99, 99, 94},    {27, 41, 38},           {53, 65, 57},    {252, 245, 219},
      {135, 131, 117}, {33, 35, 36},           {87, 61, 45},    {139, 88, 67},
      {100, 65, 51},   {203, 172, 137},        {43, 32, 26}};
  for (int axis = 0; axis < 3; axis++) {
    V a = b->axis[axis];
    b->viewer[axis] = -dot(b->base, a) / dot(a, a);
    for (int s = 0; s < 2; s++) {
      float k = (s ? 1 : -1) / scale;
      float warm = sat(k * (-.73f * a.y + .64f * a.z + .33f * a.x));
      float cold = sat(k * (-.68f * a.z + .13f * a.y - .42f * a.x));
      float direct = sat(-k * a.y);
      float red = light * (.08f + .92f * warm + .26f * cold);
      float green = light * (.12f + .64f * warm + .41f * cold);
      float blue = light * (.145f + .47f * warm + .53f * cold);
      float water = 1 - sat(light);
      for (int m = 5; m < 24; m++) {
        float r = rgb[m][0] * red, g = rgb[m][1] * green, bl = rgb[m][2] * blue;
        if (m == 16 || m == 17 || m == 18) {
          float spec = sat(light * (m == 16 ? 1.9f : .35f + .55f * direct));
          r = rgb[m][0] * spec;
          g = rgb[m][1] * spec;
          bl = rgb[m][2] * spec;
        }
        b->colors[axis * 2 + s][m] =
            0xff000000u | ((unsigned)(bl + 19 * water) << 16) |
            ((unsigned)(g + 13 * water) << 8) | (unsigned)(r + 4 * water);
      }
    }
  }
}
static V lerp(V p, V q, float f) { return add(p, add(q, p, -1), f); }
static void draw_face(const Face *f) {
  Bone *b = bones + f->bone;
  int normal = f->normal & 7;
  int axis = normal / 2;
  if ((b->viewer[axis] > f->at[axis]) != (normal & 1))
    return;
  V a = offset(b, (V){f->at[0], f->at[1], f->at[2]});
  V v[5], clipped[8], *p = v;
  v[0] = v[4] = a;
  v[1] = add(a, b->axis[(axis + 1) % 3], f->width);
  v[2] = add(v[1], b->axis[(axis + 2) % 3], f->height);
  v[3] = add(a, b->axis[(axis + 2) % 3], f->height);
  int n = 4;
  if (v[0].y < 1 || v[1].y < 1 || v[2].y < 1 || v[3].y < 1) {
    p = clipped;
    n = 0;
    for (int i = 0; i < 4; i++) {
      V u = v[i], w = v[i + 1];
      if (u.y >= 1)
        p[n++] = u;
      if ((u.y >= 1) != (w.y >= 1))
        p[n++] = lerp(u, w, (1 - u.y) / (w.y - u.y));
    }
    if (n < 3)
      return;
  }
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
  if (start >= end || ceilf(left) >= right)
    return; // Subpixel surfaces contain no column or scanline.
  uint32_t c = b->colors[normal][f->color];
  if (f->normal >= 8) {
    unsigned dim = (f->normal >> 3) & 7;
    // Keep dark tones cool in the shadow of the forehead and ribs.
    c -= ((c >> 3) & 0x001f1f1fu) * dim;
    c += ((f->normal >> 6) * b->rim);
  } else if (f->color != 6 && f->color != 7 && f->color != 16) {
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
  float tilt = -.19f;
  if (b->alert > 0) {
    // Track the sub from above as well as below, without moving the camera.
    float x = g->x - b->x, y = g->y - b->y;
    float angle = atan2f(b->z - b->crouch - g->z - 31.35f,
                         fmaxf(5, sqrtf(x * x + y * y) - 4));
    tilt = fminf(.55f, fmaxf(-.78f, angle));
  }
  // Head vertices are relative to the neck on a three-times finer grid.
  Bone *head = &bones[1];
  head->base = offset(head, (V){0, 4, 53});
  head->base.z -= .2f + fmaxf(0, tilt) * 1.35f;
  for (int j = 0; j < 3; j++)
    head->axis[j] = add((V){0}, head->axis[j], 1.f / 3);
  swivel(head, (V){0}, .7f * (sat(look + .5f) - .5f), tilt,
         .285f + .065f * sinf(g->clock * 1.5f));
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
// Reject an entire articulated part if its oriented box is outside
// the viewing frustum. The raised hand is tested separately from the face.
static int visible(const Bone *b, const Batch *batch) {
  V mid = {0}, half = {0};
  for (int i = 0; i < 3; i++) {
    V a = b->axis[i];
    float radius = .5f * (batch->hi[i] - batch->lo[i]);
    mid = add(mid, a, .5f * (batch->hi[i] + batch->lo[i]));
    half = add(half, (V){fabsf(a.x), fabsf(a.y), fabsf(a.z)}, radius);
  }
  mid = add(b->base, mid, 1);
  float near = fmaxf(1, mid.y - half.y), far = mid.y + half.y;
  if (far < 1 || fabsf(mid.x) > half.x + 1.06f * far)
    return 0;
  float upper = 10 - center, lower = 186 - center;
  return (mid.z + half.z) * 220 >= upper * (upper > 0 ? near : far) &&
         (mid.z - half.z) * 220 <= lower * (lower > 0 ? far : near);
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
    if (k == HUNTER) {
      for (int i = 0; i < 8; i++)
        shade(bones + i, light, fog, s);
      for (unsigned i = 0; i < geometry.hunter; i++)
        draw_face(geometry.faces + i);
    } else {
      const Face *f = geometry.faces + geometry.hunter;
      int headBatch = (!g->lights || bones[1].base.y > 45) ? 2 : 1;
      for (int j = 0; j < 7; j++) {
        const Batch *batch = geometry.batches + j;
        int id = f->bone;
        // Two adjacent batches share the head bone and its rotation.
        if ((id != 1 || j == headBatch) && visible(bones + id, batch)) {
          shade_walker(bones + id, light, id == 1 ? s / 3 : s);
          for (int i = 0; i < batch->count; i++)
            draw_face(f + i);
        }
        f += batch->count;
      }
    }
  }
}
