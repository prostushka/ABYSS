#include "game.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define N 251
#define TOTAL (N * N)
static float sq(float x) { return x * x; }
static float len(float x, float y) { return sqrtf(x * x + y * y); }
static float limit(float x, float a, float b) {
  return x < a ? a : x > b ? b : x;
}
static float ramp(float a, float b, float step) {
  return a + limit(b - a, -step, step);
}
static float wrap(float x) {
  return x > PI ? x - 2 * PI : x < -PI ? x + 2 * PI : x;
}
static int cell(float x) { return (int)((x + 502) * .25f); }
static int idx(float x, float y) { return cell(y) * N + cell(x); }
static int allowed(int k, int a) {
  return k == WALKER ? (navmap[a] & 512) != 0 : navmap[a] != 0;
}
int nav_free(int k, float x, float y) {
  return fabsf(x) <= 500 && fabsf(y) <= 500 && allowed(k, idx(x, y));
}
static int height(int x, int y) { return terrain[y * 1024 + x] & 511; }
float floor_depth(float x, float y) {
  x = limit(x + 512, 0, 1022);
  y = limit(y + 512, 0, 1022);
  int i = (int)x, j = (int)y;
  float u = x - i, v = y - j;
  return (1 - v) * ((1 - u) * height(i, j) + u * height(i + 1, j)) +
         v * ((1 - u) * height(i, j + 1) + u * height(i + 1, j + 1));
}
// Supercover grid walk. Visit both neighbours on a corner crossing.
// Attack rays traverse the original one-metre cells, including thin masts.
static int trace(int k, float x, float y, float z, float X, float Y, float Z) {
  int los = k < 0, stride = los ? 1024 : N;
  float scale = los ? 1 : .25f, shift = los ? 512 : 502;
  x = (x + shift) * scale;
  y = (y + shift) * scale;
  X = (X + shift) * scale;
  Y = (Y + shift) * scale;
  int i = (int)x, j = (int)y, tx = (int)X, ty = (int)Y;
  int sx = X > x ? 1 : -1, sy = Y > y ? 1 : -1;
  float incx = X == x ? 1e9f : 1 / fabsf(X - x),
        incy = Y == y ? 1e9f : 1 / fabsf(Y - y);
  float ax = X == x ? 1e9f : (sx > 0 ? i + 1 - x : x - i) * incx;
  float ay = Y == y ? 1e9f : (sy > 0 ? j + 1 - y : y - j) * incy;
  float t = 0;
  for (;;) {
    if (i < 0 || j < 0 || i >= stride || j >= stride)
      return 0;
    int a = i + j * stride;
    if (i == tx)
      ax = 1e9f;
    if (j == ty)
      ay = 1e9f;
    float end = limit(ax < ay ? ax : ay, 0, 1);
    if (los) {
      float depth = z + (Z - z) * (Z > z ? end : t);
      if (depth + .35f >= height(i, j) ||
          (ship_inside(i - 511.5f, j - 511.5f) && depth < 3.6f))
        return 0;
    } else if (!allowed(k, a))
      return 0;
    if (i == tx && j == ty)
      return 1;
    t = end;
    if (fabsf(ax - ay) < .00001f) {
      if (los) {
        if (z + (Z - z) * t + .35f >= height(i + sx, j) ||
            z + (Z - z) * t + .35f >= height(i, j + sy))
          return 0;
      } else if (!allowed(k, a + sx) || !allowed(k, a + sy * stride))
        return 0;
      i += sx;
      j += sy;
      ax += incx;
      ay += incy;
    } else if (ax < ay) {
      i += sx;
      ax += incx;
    } else {
      j += sy;
      ay += incy;
    }
  }
}
int nav_line(int k, float x, float y, float X, float Y) {
  return nav_free(k, x, y) && nav_free(k, X, Y) && trace(k, x, y, 0, X, Y, 0);
}
int sight_clear(float x, float y, float z, float X, float Y, float Z) {
  return fabsf(x) <= 510 && fabsf(y) <= 510 && fabsf(X) <= 510 &&
         fabsf(Y) <= 510 && trace(-1, x, y, z, X, Y, Z);
}
// Temporary shared BFS storage. Replan on demand, not once per frame.
// The closest reachable cell is also useful if the player hides in a wreck.
static uint16_t queue[TOTAL], parent[TOTAL], visited[TOTAL], serial;
static float cx(int pos) { return (pos % N - 125) * 4; }
static float cy(int pos) { return (pos / N - 125) * 4; }
static void plan(Beast *b, int k, float x, float y) {
  b->wx = x;
  b->wy = y;
  b->goalX = x;
  b->goalY = y;
  b->replan = .75f;
  if (nav_line(k, b->x, b->y, x, y))
    return;
  int start = idx(b->x, b->y), target = idx(x, y), best = start;
  int gx = target % N, gy = target / N;
  if (!++serial) {
    memset(visited, 0, sizeof visited);
    serial = 1;
  }
  // For a blocked destination, also stop when the best possible distance
  // is reached. Most close encounters need only a few dozen cells.
  int lower = 0;
  if (!allowed(k, target)) {
    lower = 1000000;
    for (int v = -12; v <= 12; v++)
      for (int u = -12; u <= 12; u++) {
        int d2 = u * u + v * v;
        if (d2 >= lower || (unsigned)(gx + u) >= N || (unsigned)(gy + v) >= N)
          continue;
        if (allowed(k, target + u + v * N))
          lower = d2;
      }
    if (lower >= 169)
      lower = 0;
  }
  int head = 0, tail = 0, dmin = 1000000;
  queue[tail++] = start;
  visited[start] = serial;
  // Limit a single search to a local detour; continue from that waypoint.
  while (head < tail && head < 7200) {
    int a = queue[head++], i = a % N, j = a / N;
    int dist = (gx - i) * (gx - i) + (gy - j) * (gy - j);
    if (dist < dmin) {
      dmin = dist;
      best = a;
      if (dist == lower)
        break;
    }
    for (int v = -1; v <= 1; v++)
      for (int u = -1; u <= 1; u++) {
        if ((unsigned)(i + u) >= N || (unsigned)(j + v) >= N)
          continue;
        int p = a + u + N * v;
        if (visited[p] == serial || !allowed(k, p))
          continue;
        if (u && v && (!allowed(k, a + u) || !allowed(k, a + v * N)))
          continue;
        queue[tail++] = p;
        parent[p] = a;
        visited[p] = serial;
      }
  }
  while (best != start && !nav_line(k, b->x, b->y, cx(best), cy(best)))
    best = parent[best];
  b->wx = cx(best);
  b->wy = cy(best);
}
static const float shelf[2][4][3] = {
    {{-88, 164, 72}, {-48, 216, 64}, {148, 204, 95}, {104, 180, 79}},
    {{28, 92, 0}, {-20, 104, 0}, {-24, 140, 0}, {0, 84, 0}}};
static const float graveyard[2][4][3] = {
    {{40, 198, 147}, {112, 153, 149}, {135, 148, 143}, {-29, 210, 151}},
    {{-36, 139, 0}, {-60, 74, 0}, {-99, 50, 0}, {-65, 162, 0}}};
static const float horizon_routes[2][4][3] = {
    {{120, 215, 178}, {95, 132, 174}, {120, 72, 168}, {113, 165, 179}},
    {{-135, 65, 0}, {-50, 106, 0}, {-50, 82, 0}, {-121, 136, 0}}};
static const float (*patrol)[4][3] = shelf;
void enemies_init(Game *g) {
  int ch = g->mission.chapter;
  patrol = ch == GRAVEYARD ? graveyard : ch == HORIZON ? horizon_routes : shelf;
  if (patrol != shelf) {
    for (int k = 0; k < COUNT_BEASTS; k++) {
      const float *p = patrol[k][3];
      g->enemy[k] = (Beast){.x = p[0],
                            .y = p[1],
                            .z = k ? floor_depth(p[0], p[1]) : p[2],
                            .yaw = k ? .9f : -1,
                            .range = 999};
    }
    return;
  }
  g->enemy[HUNTER] =
      (Beast){.x = 104, .y = 180, .z = 79, .yaw = -1.65f, .range = 999};
  g->enemy[WALKER] = (Beast){
      .x = -16, .y = 84, .z = floor_depth(-16, 84), .yaw = 1.3f, .range = 999};
}
static int safe_depth(float x, float y) { return navmap[idx(x, y)] & 511; }
static void move(Game *g, int k, float tx, float ty, float tz, float dt,
                 float speed) {
  Beast *b = g->enemy + k;
  b->replan -= dt;
  float dist = len(tx - b->x, ty - b->y);
  if (b->alert && dist < 24 && nav_line(k, b->x, b->y, tx, ty)) {
    b->wx = tx;
    b->wy = ty;
    b->replan = 0;
  } else if (b->replan <= 0 || sq(tx - b->goalX) + sq(ty - b->goalY) > 36 ||
             (sq(b->x - b->wx) + sq(b->y - b->wy) < .09f && dist > 1 &&
              nav_free(k, tx, ty)))
    plan(b, k, tx, ty);
  float dx = b->wx - b->x, dy = b->wy - b->y, d = len(dx, dy);
  float angle = d > .1f ? atan2f(dx, dy) : atan2f(tx - b->x, ty - b->y);
  float turn = limit(wrap(angle - b->yaw), -dt * (k ? 1.35f : 2.6f),
                     dt * (k ? 1.35f : 2.6f));
  b->yaw = wrap(b->yaw + turn);
  float step = limit(speed * dt, 0, d);
  if (fabsf(wrap(angle - b->yaw)) > 1.25f || d < .01f)
    step = 0;
  if (b->alert > 0 && dist < (k ? 9 : 9.5f) &&
      (k == WALKER || fabsf(tz - b->z) < 2.8f))
    step = 0;
  float ux = d > .01f ? dx / d : 0, uy = d > .01f ? dy / d : 0;
  float x = b->x + ux * step, y = b->y + uy * step;
  if (k == HUNTER) {
    // Rise before a shoal. Never clamp or teleport across a wall.
    float ahead = limit(d, 0, 8);
    float cap = safe_depth(x, y);
    for (float t = 1; t <= ahead; t += 1) {
      int a = safe_depth(b->x + ux * t, b->y + uy * t);
      if (a && a < cap)
        cap = a;
    }
    cap = limit(cap, 7, safe_depth(b->x, b->y));
    b->z = ramp(b->z, limit(tz, 7, cap), dt * 6.8f);
    if (b->z > safe_depth(x, y))
      step = 0;
  }
  if (step > 0 && nav_line(k, b->x, b->y, x, y)) {
    b->x = x;
    b->y = y;
    if (k == WALKER) {
      b->z = floor_depth(b->x, b->y);
      b->phase += step * .46f;
      if (b->phase >= PI) {
        b->phase -= PI;
        g->foot_event++;
      }
    }
  } else
    step = 0;
  b->pace = ramp(b->pace, step > 0 ? 1 : 0, dt * 3);
  if (k == HUNTER)
    b->phase += dt * (2.5f + speed * .42f);
}
// Negative travel backs out along the same axis. Lunges obey the same map.
static void axial_move(Beast *b, float step) {
  float x = b->x + step * sinf(b->yaw), y = b->y + step * cosf(b->yaw);
  if (nav_line(HUNTER, b->x, b->y, x, y) && b->z <= safe_depth(x, y)) {
    b->x = x;
    b->y = y;
  }
}
static int contact(Game *g, int k, float dist, float dz) {
  Beast *b = &g->enemy[k];
  if (g->z <= 1)
    return 0;
  if (k == HUNTER)
    return dist * dist + dz * dz < 100 &&
           sight_clear(b->x, b->y, b->z, g->x, g->y, g->z);
  // A 21 m arm; avoid swinging through wreckage even during a sidestep.
  float shoulder = b->z - 25 + b->crouch;
  return dist < 15 && g->z > b->z - 35 &&
         sq(shoulder - g->z) + sq(dist) < 21 * 21 &&
         sight_clear(b->x + 4.8f * cosf(b->yaw), b->y - 4.8f * sinf(b->yaw),
                     shoulder, g->x, g->y, g->z) &&
         sight_clear(b->x, b->y, shoulder, g->x, g->y, g->z);
}
void enemies_step(Game *g, float dt, int pulse) {
  for (int k = 0; k < COUNT_BEASTS; k++) {
    Beast *b = g->enemy + k;
    float dx = g->x - b->x, dy = g->y - b->y, d = len(dx, dy),
          dz = g->z - (b->z - (k ? 17 : 0));
    float range = len(d, dz);
    b->range = range;
    b->alert = limit(b->alert - dt, 0, 8);
    b->cool = limit(b->cool - dt, 0, 9);
    int clear = range < 110 &&
                sight_clear(b->x, b->y, b->z - (k ? 20 : 0), g->x, g->y, g->z);
    if (g->z > 2) {
      if (pulse && range < (k ? 94 : 140))
        b->alert = 6;
      if ((g->lights && clear && range < (k ? 52 : 78)) ||
          (fabsf(g->speed) > .5f && range < (k ? 30 : 38)) ||
          range < (k ? 19 : 13))
        b->alert = k ? 4 : 2.5f;
    } else
      b->alert = 0;
    float volume = limit(1 - range / (k ? 108 : 94), 0, 1);
    volume = volume * volume * (3 - 2 * volume) * (clear ? 1 : .46f);
    b->noise = ramp(b->noise, volume, dt * 1.3f);
    b->pan =
        limit((dy * sinf(g->heading) - dx * cosf(g->heading)) / (d + 4), -1, 1);
    float bearing = atan2f(dx, dy);
    if (k == WALKER) {
      float fold =
          limit((32 - d) * .37f, 0, 6) * limit((g->z - b->z + 28) / 12, 0, 1);
      if (!b->attack)
        b->crouch = ramp(b->crouch, b->alert ? fold : 0, dt * 4);
      // A soft upward glance while the giant is in front. Manual tilt wins.
      float ahead = -dx * sinf(g->heading) - dy * cosf(g->heading);
      float focus = limit((ahead / (d + .01f) - .68f) * 5, 0, 1);
      float rise = limit(
          (g->z - b->z + 31 - b->crouch) * 220 / limit(d - 3, 6, 120) + 10, 0,
          180);
      float assist = clear && g->lights && g->z > 10 && !g->pitch
                         ? rise * focus * limit((95 - range) * .06f, 0, 1)
                         : 0;
      g->gaze = g->pitch ? 0 : ramp(g->gaze, assist, dt * 146);
    }
    if (b->attack > 0) {
      if (k == HUNTER && fabsf(wrap(bearing - b->yaw)) < .7f) {
        // Commit to the original heading. The player can dodge sideways.
        float travel =
            limit(d - 9.5f, -9 * dt, b->attack < .36f ? 11.4f * dt : 0);
        if (travel)
          axial_move(b, travel);
        dx = g->x - b->x;
        dy = g->y - b->y;
        d = len(dx, dy);
        bearing = atan2f(dx, dy);
      }
      b->attack -= dt;
      if (b->attack <= 0) {
        b->attack = 0;
        b->cool = k ? 5.8f : 4.2f;
        b->replan = 0;
        float angle = atan2f(d, b->z - 25 + b->crouch - g->z);
        if (!g->hit &&
            (d < .5f || fabsf(wrap(bearing - b->yaw)) < (k ? .65f : 1.2f)) &&
            (!k || fabsf(angle - b->aim) < .48f) && contact(g, k, d, dz)) {
          g->hull = limit(g->hull - (k ? 34 : 26), 0, 100);
          g->flash = .8f;
          g->hit = 3.0f;
          g->attacker = k;
          g->damage_event++;
        }
      }
      continue;
    }
    int chase = b->alert > 0;
    int lunge =
        k == HUNTER && clear && d < 12.8f && fabsf(dz) < 2.8f && g->z > 1;
    if (chase && !b->cool && !g->hit && (lunge || contact(g, k, d, dz)) &&
        (d < .3f || fabsf(wrap(bearing - b->yaw)) < .75f)) {
      b->attack = k ? 1.55f : .58f;
      b->aim = atan2f(d, b->z - 25 + b->crouch - g->z);
      b->yaw = bearing;
      continue;
    }
    const float *p = patrol[k][b->patrol];
    if (!chase && len(p[0] - b->x, p[1] - b->y) < 3) {
      b->patrol = (b->patrol + 1) % 4;
      p = patrol[k][b->patrol];
      b->replan = 0;
    }
    float tx = chase ? g->x : p[0], ty = chase ? g->y : p[1],
          tz = chase ? g->z : p[2];
    float speed = k ? (chase ? 4.6f : 2.7f) : (chase ? 11.4f : 4);
    if (k == HUNTER && chase && clear && b->cool > .7f && d < 20)
      speed = 0;
    if (k == HUNTER && b->cool > 2.65f) {
      // Back away along the attack axis without warping through cover.
      axial_move(b, -(chase ? 11.4f : 4) * dt);
      b->phase += dt * 6;
      b->replan = 0;
    } else
      move(g, k, tx, ty, tz, dt, k && b->cool > 4.8f ? 0 : speed);
  }
}
