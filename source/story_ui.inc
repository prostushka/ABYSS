// Story console uses the cockpit font and the same clipped drawing primitives.
#define CYAN 0xffe6d887
#define TEAL 0xff585026
#define INK 0xff17120a
static const char *chapter_name(Game *g, int ch) {
  switch (ch) {
  case SHELF:
    return T("ЧУЖОЙ СИГНАЛ", "A STRANGE SIGNAL");
  case GRAVEYARD:
    return T("КЛАДБИЩЕ СУДОВ", "SHIP GRAVEYARD");
  default:
    return T("СТАНЦИЯ ГОРИЗОНТ", "HORIZON STATION");
  }
}
static void rim(int x, int y, int w, int h, uint32_t c) {
  rect(x, y, w, h, c);
  rect(x + 1, y + 1, w - 2, h - 2, INK);
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      int a = x + i * (w - 1), b = y + j * (h - 1);
      rect(a - 1, b - 1, 3, 3, DIM);
      pixel(a, b, BLACK);
    }
}
static void title_draw(Game *g) {
  rim(32, 19, 208, 156, TEAL);
  label(48, 27, "A B Y S S", 2, GREEN);
  label(48, 53, T("НОЧНАЯ ВАХТА   0.5", "NIGHT WATCH    0.5"), 1, DIM);
  rect(48, 69, 174, 1, TEAL);
  const char *items[] = {T("ЭКСПЕДИЦИЯ", "EXPEDITION"),
                         T("ТРИ АРТЕФАКТА", "THREE ARTIFACTS"),
                         T("НАСТРОЙКИ", "SETTINGS"),
                         T("УПРАВЛЕНИЕ", "CONTROLS"), T("ВЫХОД", "QUIT")};
  for (int i = 0; i < 5; i++) {
    int y = 77 + i * 18;
    if (i == g->menu) {
      rect(42, y - 2, 188, 16, RGB(25, 49, 44));
      rect(42, y - 2, 2, 16, GOLD);
      label(50, y, ">", 1, GOLD);
    }
    label(64, y, items[i], 1, i == g->menu ? GOLD : GREEN);
  }
  if (g->io_error)
    msg(150, T("ОШИБКА ДАННЫХ", "DATA ERROR"), RED);
}
static void console(const char *caption, const char *id) {
  rim(24, 16, 432, 161, TEAL);
  rect(31, 21, 418, 21, RGB(18, 44, 44));
  label(43, 25, caption, 1, CYAN);
  label(371, 25, id, 1, DIM);
  rect(40, 146, 400, 1, TEAL);
}
static void selection(int x, int y, int w, const char *name, int active,
                      int enabled) {
  if (active) {
    rect(x, y - 3, w, 19, RGB(29, 53, 47));
    rect(x, y - 3, 3, 19, GOLD);
  }
  label(x + 9, y, name, 1,
        !enabled ? RGB(105, 121, 114)
        : active ? GOLD
                 : GREEN);
}
static void chapters_draw(Game *g) {
  int ch = g->menu + 1, open = ch <= g->cleared + 1;
  console(T("ПОСЛЕДНЯЯ ЭКСПЕДИЦИЯ", "THE LAST EXPEDITION"), "10.1987");
  for (int i = 0; i < 3; i++) {
    char b[72];
    snprintf(b, sizeof b, "%c%d  %s", g->cleared > i ? '+' : '0', i + 1,
             chapter_name(g, i + 1));
    selection(38, 57 + i * 29, 185, b, i == g->menu, i <= g->cleared);
  }
  rect(227, 48, 1, 91, TEAL);
  label(240, 51,
        ch == 1   ? T("ШЕЛЬФ    /  064 М", "SHELF     /  064 M")
        : ch == 2 ? T("ОБЛОМКИ  /  152 М", "WRECKS    /  152 M")
                  : T("КОМПЛЕКС /  180 М", "STATION   /  180 M"),
        1, GOLD);
  const char *lines[3][4] = {
      {T("СЕВЕР ПРОПАЛ 8 ДНЕЙ", "SEVER WENT MISSING"),
       T("НАЗАД. ЕГО БУЙ СНОВА", "8 DAYS AGO. ITS BUOY"),
       T("ПЕРЕДАЁТ SOS.", "IS SENDING AN SOS."),
       T("ЗАПИШИ СИГНАЛ.", "RECORD THE SIGNAL.")},
      {T("СОНАР ВИДИТ КОРПУСА.", "SEVERAL WRECKS BELOW."),
       T("НАЙДИ БОРТ НОМЕР 17", "LOCATE HULL NO. 17"),
       T("И ПОДНИМИ С НЕГО", "AND BRING BACK ITS"),
       T("САМОПИСЕЦ.", "BLACK BOX.")},
      {T("ВКЛЮЧИ СТАНЦИЮ.", "POWER UP HORIZON."),
       T("ОТЗЫВ С МОСТИКА", "THE BRIDGE CALL SIGN"),
       T("ДВА КОРОТКИХ ГУДКА.", "IS TWO SHORT BEEPS."),
       T("ПРОВЕРЬ СВЯЗЬ.", "CHECK THE LINK.")}};
  if (open)
    for (int j = 0; j < 4; j++)
      label(240, 71 + j * 17, lines[ch - 1][j], 1, j == 3 ? CYAN : GREEN);
  else {
    label(240, 85, T("ДОСТУП ЗАКРЫТ", "LOCKED"), 1, RED);
    label(240, 107, T("ЗАВЕРШИ ПРОШЛУЮ ГЛАВУ", "FINISH PREVIOUS CHAPTER"), 1,
          DIM);
  }
  mid(154,
      open ? T("ВВЕРХ / ВНИЗ   ГЛАВА    X  НАЧАТЬ    O  НАЗАД",
               "UP / DOWN  CHAPTER    X  START    O  BACK")
           : T("ВВЕРХ / ВНИЗ   ГЛАВА    O  НАЗАД",
               "UP / DOWN  CHAPTER    O  BACK"),
      1, DIM);
}
static void panel_draw(Game *g) {
  Mission *m = &g->mission;
  char b[96];
  if (g->mode == MODE_CHAPTERS) {
    chapters_draw(g);
    return;
  }
  if (g->mode == MODE_LOG) {
    snprintf(b, sizeof b, "%02d / %02d", m->cursor + 1, m->count);
    console(T("БОРТОВОЙ ЖУРНАЛ", "DIVE LOG"), b);
    const Transmission *t = &messages[m->log[m->cursor]];
    label(46, 49, chapter_name(g, m->chapter), 1, DIM);
    label(46, 67, objective(g), 1, GOLD);
    rect(46, 87, 388, 1, TEAL);
    label(46, 93, t->from[g->en], 1, CYAN);
    for (int j = 0; j < 2; j++)
      label(46, 109 + j * 15, t->line[g->en][j], 1, GREEN);
    mid(154, T("< / >  ЗАПИСИ    O  ВЕРНУТЬСЯ", "< / >  MESSAGES    O  RETURN"),
        1, DIM);
    return;
  }
  if (g->mode == MODE_REPLY) {
    console(T("ГОРИЗОНТ  /  СИГНАЛ", "HORIZON  /  SIGNAL"), "03 / 03");
    mid(54,
        T("МОСТИК ВИДИТ ДВА БАТИСКАФА.", "THE BRIDGE SEES TWO SUBMERSIBLES."),
        1, CYAN);
    selection(61, 82, 360,
              T("ОТКЛЮЧИТЬ МАЯК СТАНЦИИ", "SHUT DOWN THE STATION BEACON"),
              m->selection == 0, 1);
    selection(61, 111, 360,
              T("ПЕРЕДАТЬ СВОЙ КОД ЧЕРЕЗ МАЯК",
                "TRANSMIT YOUR ID THROUGH THE BEACON"),
              m->selection == 1, 1);
    mid(154,
        T("ВВЕРХ / ВНИЗ   ВЫБОР    X  ОТВЕТ    O  НАЗАД",
          "UP / DOWN  CHOOSE   X  ANSWER   O  BACK"),
        1, DIM);
    return;
  }
  int relay = g->mode == MODE_RELAYS;
  console(relay
              ? T("ШЛЮЗ  /  АВАРИЙНОЕ ПИТАНИЕ", "AIRLOCK  /  BACKUP POWER")
              : T("ПРИЁМНИК  /  ВЫБОР ЧАСТОТЫ", "RECEIVER  /  SELECT CHANNEL"),
          relay ? "01 / 03" : "02 / 03");
  mid(49,
      relay ? T("ЗАЖГИ ВСЕ ТРИ ЛАМПЫ", "LIGHT ALL THREE LAMPS")
            : T("КОМАНДА ОТВЕЧАЕТ ДВУМЯ ИМПУЛЬСАМИ",
                "THE CREW REPLIES WITH TWO PULSES"),
      1, GREEN);
  for (int i = 0; i < 3; i++) {
    int x = 105 + i * 135;
    int selected = m->selection == i;
    rim(x - 51, 70, 102, 46, selected ? GOLD : TEAL);
    if (relay) {
      int on = m->switches & (1 << i);
      disk(x, 84, 8, 8, on ? RGB(36, 81, 48) : RGB(68, 34, 21));
      disk(x, 84, 5, 5, on ? GREEN : RGB(146, 56, 24));
      snprintf(b, sizeof b, "K-%d", i + 1);
    } else {
      int count = channel_pulses(i);
      line(x - 39, 90, x + 39, 90, DIM);
      for (int k = 0; k < count; k++) {
        int dx = x + (2 * k - count + 1) * 11;
        line(dx - 4, 90, dx, 76, CYAN);
        line(dx, 76, dx + 3, 95, CYAN);
        line(dx + 3, 95, dx + 6, 90, CYAN);
      }
      snprintf(b, sizeof b, "%d.%d", 76 + 3 * i, 2 + i);
    }
    label(x - (relay ? 12 : 16), 99, b, 1, selected ? GOLD : DIM);
  }
  if (relay)
    mid(126,
        T("РЕЛЕ ПЕРЕКЛЮЧАЕТ СВОЮ И СОСЕДНИЕ ЛАМПЫ",
          "A RELAY FLIPS ITS LAMP AND ITS NEIGHBORS"),
        1, DIM);
  else if (m->feedback > 0)
    mid(126,
        T("ЧУЖОЙ СИГНАЛ. ПРОВЕРЬ ДРУГОЙ КАНАЛ.",
          "FALSE SIGNAL. CHECK ANOTHER CHANNEL."),
        1, RED);
  else
    mid(126, T("ПЕРЕКЛЮЧАЙ КАНАЛЫ И СЛУШАЙ", "CHANGE CHANNELS AND LISTEN"), 1,
        DIM);
  mid(154,
      relay ? T("< / >  РЕЛЕ    X  ПЕРЕКЛЮЧИТЬ    O  НАЗАД",
                "< / >  RELAY    X  SWITCH    O  BACK")
            : T("< / >  КАНАЛ    X  ПРИНЯТЬ    O  НАЗАД",
                "< / >  CHANNEL    X  RECEIVE    O  BACK"),
      1, DIM);
}
static void report_draw(Game *g) {
  int ch = g->mission.chapter, win = g->mode == MODE_WIN;
  char b[64];
  snprintf(b, sizeof b, "0%d / 03", ch);
  console(chapter_name(g, ch), b);
  if (!win) {
    mid(58, T("СИГНАЛ ПОТЕРЯН", "SIGNAL LOST"), 2, RED);
    mid(103,
        g->reason ? T("КОРПУС РАЗРУШЕН", "HULL BREACHED")
                  : T("КИСЛОРОД ИСЧЕРПАН", "OXYGEN DEPLETED"),
        1, DIM);
    mid(154, T("X  ПОВТОРИТЬ     O  В МЕНЮ", "X  RETRY     O  MAIN MENU"), 1,
        GOLD);
    return;
  }
  mid(53,
      ch == 3 ? T("КОНЕЦ ВАХТЫ", "END OF WATCH")
              : T("ВЫ НА БОРТУ", "BACK ON BOARD"),
      2, GREEN);
  if (ch == 1) {
    mid(89,
        T("ЗАПИСЬ УКАЗЫВАЕТ НА КЛАДБИЩЕ СУДОВ.",
          "THE RECORDING POINTS TO THE SHIP GRAVEYARD."),
        1, CYAN);
    mid(109,
        T("НУЖЕН САМОПИСЕЦ СЕВЕРА. БОРТ 17.",
          "FIND THE RECORDER ON SEVER. HULL 17."),
        1, DIM);
  } else if (ch == 2) {
    mid(89,
        T("ПОСЛЕДНИЙ ВЫЗОВ ШЁЛ СО СТАНЦИИ ГОРИЗОНТ.",
          "THE LAST CALL CAME FROM HORIZON STATION."),
        1, CYAN);
    mid(109,
        T("ЗАПОМНИ ОТЗЫВ. ДВА КОРОТКИХ ГУДКА.",
          "REMEMBER THE REPLY. TWO SHORT BEEPS."),
        1, DIM);
  } else if (g->mission.answer == MUTES_BEACON) {
    mid(89,
        T("НА ПАЛУБЕ ТИШИНА. МАЯК ОТКЛЮЧЁН.",
          "THE DECK IS QUIET. THE BEACON IS OFF."),
        1, CYAN);
    mid(109,
        T("ИЗНУТРИ ПУСТОГО БУЯ СЛЫШНЫ ДВА СТУКА.",
          "TWO KNOCKS COME FROM INSIDE THE EMPTY BUOY."),
        1, GOLD);
  } else {
    mid(89,
        T("ТВОЙ КОД ПРИНЯТ. ЛЮК УЖЕ ОТКРЫТ.",
          "YOUR CODE WAS ACCEPTED. THE HATCH IS OPEN."),
        1, CYAN);
    mid(109,
        T("НА ПАЛУБЕ ТЕБЯ ЖДЁТ ЧЕЛОВЕК С ТВОИМ ЛИЦОМ.",
          "THE PERSON WAITING ON DECK IS YOU."),
        1, GOLD);
  }
  if (g->io_error)
    mid(129, T("ОШИБКА СОХРАНЕНИЯ", "SAVE FAILED"), 1, RED);
  mid(154, T("X  К ГЛАВАМ     O  В МЕНЮ", "X  CHAPTERS     O  MAIN MENU"), 1,
      DIM);
}
static void story_overlay(Game *g) {
  Mission *m = &g->mission;
  if (m->remaining > 0 && m->playing > 0) {
    const Transmission *t = messages + m->log[m->playing - 1];
    // Leave room for the bearing and for the giant's gaze indicator.
    if (g->gaze <= 4) {
      rect(23, 17, 81, 18, BLACK);
      for (int i = 0; i < 3; i++) {
        int h = 3 + 2 * ((i + (int)(g->clock * 6)) % 3);
        rect(30 + 3 * i, 29 - h, 2, h, CYAN);
      }
      label(43, 20, t->from[g->en], 1, CYAN);
    }
    rect(23, 39, 340, 34, BLACK);
    rect(23, 39, 2, 34, CYAN);
    label(30, 42, t->line[g->en][0], 1, CYAN);
    label(30, 56, t->line[g->en][1], 1, CYAN);
  }
  if (m->progress > 0) {
    rect(158, 133, 164, 7, BLACK);
    rect(160, 135, (int)(160 * m->progress), 3, GOLD);
  }
}
static void story_hint(Game *g, float d) {
  Mission *m = &g->mission;
  const char *hint = objective(g);
  char b[96];
  if (m->chapter == SHELF) {
    if (m->phase == 0)
      hint =
          T("ПОВОРОТ НА SOS   /   ДЕРЖИ 1.5 С", "TURN TO SOS   /   HOLD 1.5 S");
    if (m->phase == 1 && d < 32)
      hint = T("ТРЕУГОЛЬНИК   /   ДАЙ ИМПУЛЬС", "TRIANGLE   /   PING THE BUOY");
    if (m->phase == 2 && d < 17) {
      hint = g->lights
                 ? T("КВАДРАТ   /   ВЫКЛЮЧИ СВЕТ", "SQUARE   /   LAMP OFF")
             : g->ping > 0 ? T("ДОЖДИСЬ ТИШИНЫ", "WAIT FOR SILENCE")
                           : T("СБРОСЬ ХОД   /   ЗАПИСЬ 3 С",
                               "STOP ENGINES   /   RECORD 3 S");
    }
  } else if (m->chapter == GRAVEYARD && m->phase == 1) {
    if (m->feedback > 0) {
      snprintf(b, sizeof b,
               T("БОРТ %02d   /   НЕ СЕВЕР", "HULL %02d   /   NO MATCH"),
               m->selection);
      hint = b;
    } else if (!g->lights)
      hint = T("КВАДРАТ   /   ВКЛЮЧИ ПРОЖЕКТОР", "SQUARE   /   LAMP ON");
    else if (d < 35)
      hint = T("НАВЕДИ СВЕТ НА БОРТ   /   1.6 С", "LIGHT THE HULL   /   1.6 S");
  } else if (m->chapter == HORIZON && d < 15)
    hint = !m->phase       ? T("X  ОТКРЫТЬ ЩИТ", "X  OPEN RELAY PANEL")
           : m->phase == 1 ? T("X  НАСТРОИТЬ ПРИЁМНИК", "X  TUNE RECEIVER")
                           : T("X  ОТВЕТИТЬ", "X  ANSWER");
  msg(146, hint, m->progress > 0 ? GREEN : GOLD);
}
