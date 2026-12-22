#ifndef STORY_H
#define STORY_H
#include <stdint.h>
enum { CLASSIC, SHELF, GRAVEYARD, HORIZON };
enum { MODE_CHAPTERS = 7, MODE_LOG, MODE_RELAYS, MODE_TUNE, MODE_REPLY };
enum {
#define LINE(id, ...) TX_##id,
#include "transmissions.def"
#undef LINE
  TX_COUNT
};
typedef struct {
  const char *from[2];
  const char *line[2][2];
} Transmission;
extern const Transmission messages[TX_COUNT];
enum { LOG_SIZE = 8, MUTES_BEACON = 1, SENDS_CODE = 2 };
typedef struct {
  int chapter, phase, target, scanned, selection, switches, answer;
  float progress, feedback, signal, pan;
  int log[LOG_SIZE], count, cursor, playing;
  float remaining;
} Mission;
extern const unsigned short *terrain, *navmap;
#endif
