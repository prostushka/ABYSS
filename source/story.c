#include "game.h"
#include <math.h>
#include <string.h>
#include <zlib.h>

const Transmission messages[TX_COUNT] = {
#define LINE(id, ru, en, a, b, c, d) [TX_##id] = {{ru, en}, {{a, b}, {c, d}}},
#include "transmissions.def"
#undef LINE
};

// Navigation, rasterization, line of sight and collision all share the active
// terrain. Only one 2.12 MiB scratch region is needed for either new sector.
extern const unsigned short shelf_terrain[], shelf_nav[];
extern const struct {
  uint32_t length[2];
  unsigned char data[];
} sectors;
const unsigned short *terrain = shelf_terrain, *navmap = shelf_nav;
static unsigned short region[1024 * 1024 + 251 * 251];
int select_sector(int ch) {
  terrain = shelf_terrain;
  navmap = shelf_nav;
  if (ch == CLASSIC || ch == SHELF)
    return 1;
  if (ch != GRAVEYARD && ch != HORIZON)
    return 0;
  unsigned index = ch - GRAVEYARD;
  uLongf len = sizeof region;
  const unsigned char *src = sectors.data + (index ? sectors.length[0] : 0);
  if (uncompress((Bytef *)region, &len, src, sectors.length[index]) != Z_OK ||
      len != sizeof region)
    return 0;
  terrain = region;
  navmap = region + 1024 * 1024;
  return 1;
}
static void transmit(Mission *m, int id) {
  if (m->count < LOG_SIZE)
    m->log[m->count++] = id;
}
int story_start(Game *g, int chapter) {
  if (chapter < SHELF || chapter > HORIZON || chapter > g->cleared + 1)
    return 0;
  game_start(g);
  if (!select_sector(chapter)) {
    g->io_error = 2;
    g->mode = MODE_TITLE;
    return 0;
  }
  Mission *m = &g->mission;
  m->chapter = chapter;
  m->switches = 2;
  for (int i = 0; i < ART; i++)
    g->obj[i] = (Object){.taken = 1};
  if (chapter == SHELF) {
    g->obj[0] = (Object){-54, 102, 64, 1, 0};
    transmit(m, TX_SEARCH);
  } else if (chapter == GRAVEYARD) {
    g->obj[0] = (Object){-89, 93, 135, 71, 0};
    g->obj[1] = (Object){0, 147, 146, 17, 0};
    g->obj[2] = (Object){94, 81, 138, 13, 0};
    transmit(m, TX_GRAVE);
  } else {
    g->obj[0] = (Object){0, 123, 180, 1, 0};
    g->obj[1] = (Object){57, 123, 180, 2, 1};
    transmit(m, TX_BASE);
  }
  enemies_init(g);
  return 1;
}
static float sq(float x) { return x * x; }
static float range(const Game *g, int i) {
  const Object *o = g->obj + i;
  return sqrtf(sq(o->x - g->x) + sq(o->y - g->y) + sq(o->z - g->z));
}
float station_range(const Game *g) { return range(g, g->mission.target); }
static int exposed(const Game *g, int i) {
  const Object *o = g->obj + i;
  return sight_clear(g->x, g->y, g->z, o->x, o->y, o->z);
}
static float bearing(const Game *g, int i) {
  float a = atan2f(g->obj[i].x - g->x, g->obj[i].y - g->y) - g->heading;
  while (a > PI)
    a -= 2 * PI;
  while (a < -PI)
    a += 2 * PI;
  return a;
}
int story_complete(const Game *g) {
  return g->mission.chapter ? g->mission.phase == 3 : g->cargo == ART;
}
static void advance(Game *g, int id) {
  Mission *m = &g->mission;
  m->phase++;
  m->progress = 0;
  m->feedback = 0;
  transmit(m, id);
  if (m->phase == 3) {
    for (int j = 0; j < ART; j++)
      g->obj[j].taken = 1;
    m->target = 3;
  }
}
static int hold(Mission *m, int condition, float dt, float seconds) {
  m->progress = condition ? m->progress + dt / seconds : 0;
  return m->progress >= 1 - .0001f;
}
static void buoy(Game *g, float dt, int pulse) {
  Mission *m = &g->mission;
  float angle = bearing(g, 0), d = range(g, 0);
  m->pan = sinf(angle);
  m->signal = fmaxf(0, 1 - fabsf(angle) / 1.6f);
  if (!m->phase) {
    if (hold(m, fabsf(angle) < .14f, dt, 1.5f))
      advance(g, TX_BEARING);
  } else if (m->phase == 1) {
    if (d < 32 && pulse && exposed(g, 0))
      advance(g, TX_LISTEN);
  } else {
    int quiet = !g->lights && fabsf(g->speed) < .12f &&
                fabsf(g->heave) < .12f && g->ping <= 0;
    if (hold(m, d < 17 && quiet && exposed(g, 0), dt, 3))
      advance(g, TX_WHISPER);
  }
}
static void survey(Game *g, unsigned pressed, float dt, int pulse) {
  Mission *m = &g->mission;
  if (!m->phase) {
    if (!pulse)
      return;
    advance(g, TX_SONOGRAM);
  }
  if (m->phase == 1) {
    // All contacts can be scanned regardless of the suggested approach.
    int best = -1;
    for (int i = 0; i < ART; i++) {
      if (m->scanned & (1 << i))
        continue;
      if (best < 0 || range(g, i) < range(g, best))
        best = i;
    }
    if (m->target != best)
      m->progress = 0;
    m->target = best;
    Object *o = g->obj + best;
    float d = range(g, best);
    int aimed = d < 10 || fabsf(bearing(g, best)) < .72f;
    if (hold(m, g->lights && d < 35 && aimed && exposed(g, best), dt, 1.6f)) {
      m->scanned |= 1 << best;
      m->progress = 0;
      if (o->type == 17) {
        for (int i = 0; i < ART; i++)
          g->obj[i].taken = 1;
        g->obj[0] = (Object){35, 149, 152, 1, 0};
        m->target = 0;
        advance(g, TX_MATCH);
      } else {
        m->feedback = 3;
        m->selection = o->type;
        o->taken = 1;
        transmit(m, TX_OTHER);
      }
    }
  } else if ((pressed & COLLECT) && range(g, 0) < 13 && exposed(g, 0)) {
    advance(g, TX_BOX);
  }
}

int channel_pulses(int channel) {
  const int count[3] = {3, 1, 2};
  return count[channel];
}

void story_panel(Game *g, unsigned p) {
  Mission *m = &g->mission;
  if (g->mode == MODE_LOG) {
    if (p & (LEFT | UP))
      m->cursor = m->cursor ? m->cursor - 1 : m->count - 1;
    if (p & (RIGHT | DOWN))
      m->cursor = (m->cursor + 1) % m->count;
    if (p & (CANCEL | START | COLLECT))
      g->mode = MODE_PLAY;
    return;
  }
  if (p & (CANCEL | START)) {
    g->mode = MODE_PLAY;
    return;
  }
  int n = g->mode == MODE_REPLY ? 2 : 3;
  if (p & (LEFT | UP))
    m->selection = (m->selection + n - 1) % n;
  if (p & (RIGHT | DOWN))
    m->selection = (m->selection + 1) % n;
  if (!(p & COLLECT))
    return;
  if (g->mode == MODE_RELAYS) {
    const int mask[3] = {3, 7, 6};
    m->switches ^= mask[m->selection];
    if (m->switches != 7)
      return;
    g->obj[0].taken = 1;
    g->obj[1].taken = 0;
    m->target = 1;
    advance(g, TX_ONLINE);
  } else if (g->mode == MODE_TUNE) {
    if (channel_pulses(m->selection) != 2) {
      m->feedback = 2;
      return;
    }
    advance(g, TX_TWIN);
  } else if (g->mode == MODE_REPLY) {
    m->answer = m->selection ? SENDS_CODE : MUTES_BEACON;
    advance(g, m->answer == MUTES_BEACON ? TX_DARK : TX_SEND);
  }
  g->mode = MODE_PLAY;
}
void story_step(Game *g, unsigned held, unsigned pressed, float dt, int pulse) {
  Mission *m = &g->mission;
  (void)held;
  m->remaining = fmaxf(0, m->remaining - dt);
  m->feedback = fmaxf(0, m->feedback - dt);
  if (!m->remaining && m->playing < m->count) {
    m->playing++;
    m->remaining = 5.6f;
  }
  if (m->phase == 3)
    return;
  if (m->chapter == SHELF)
    buoy(g, dt, pulse);
  if (m->chapter == GRAVEYARD)
    survey(g, pressed, dt, pulse);
  if (m->chapter == HORIZON && (pressed & COLLECT) && station_range(g) < 15 &&
      exposed(g, m->target)) {
    m->selection = 0;
    m->feedback = 0;
    g->mode = m->phase == 0   ? MODE_RELAYS
              : m->phase == 1 ? MODE_TUNE
                              : MODE_REPLY;
  }
}
int contact_id(const Game *g, int i) {
  return g->mission.chapter == GRAVEYARD && g->mission.phase == 1
             ? g->obj[i].type
             : 0;
}
#define T(a, b) (g->en ? b : a)
const char *objective(const Game *g) {
  const Mission *m = &g->mission;
  if (m->phase == 3)
    return T("ВСПЛЫТЬ У СУДНА И ЗАМЕРЕТЬ НА 5 С",
             "SURFACE AT SHIP AND HOLD FOR 5 S");
  if (m->chapter == SHELF) {
    if (!m->phase)
      return T("ПОВЕРНИСЬ НА SOS И ДЕРЖИ КУРС 1.5 С",
               "FACE THE SOS AND HOLD COURSE 1.5 S");
    if (m->phase == 1)
      return T("ДАТЬ ИМПУЛЬС У БУЯ  /  ДО 32 М",
               "PING NEAR THE BUOY  /  WITHIN 32 M");
    return T("У БУЯ БЕЗ СВЕТА И ХОДА 3 С  /  ДО 17 М",
             "DARK AND STILL FOR 3 S  /  WITHIN 17 M");
  }
  if (m->chapter == GRAVEYARD) {
    if (!m->phase)
      return T("ТРЕУГОЛЬНИК  /  ОБЗОР СЕКТОРА", "TRIANGLE  /  SURVEY SECTOR");
    if (m->phase == 1)
      return T("ОСВЕТИ БОРТ С 35 М  /  ИЩИ НОМЕР 17",
               "LIGHT HULL FROM 35 M  /  FIND NO. 17");
    return T("X  ЗАБРАТЬ САМОПИСЕЦ  /  ДО 13 М",
             "X  RECOVER RECORDER  /  WITHIN 13 M");
  }
  if (!m->phase)
    return T("X  ПОДАТЬ ТОК НА ШЛЮЗ  /  ДО 15 М",
             "X  POWER THE AIRLOCK  /  WITHIN 15 M");
  if (m->phase == 1)
    return T("X  ПРИЁМНИК  /  СЛУШАЙ ДВА КОРОТКИХ",
             "X  RECEIVER  /  FIND TWO SHORT PULSES");
  return T("X  РЕШИТЬ СУДЬБУ МАЯКА У ПРИЁМНИКА",
           "X  DECIDE THE BEACON'S FATE AT RECEIVER");
}
