#include "cpl_ui.h"

#include "corvus_board.h"

#if CORVUS_HAS_TFT

#include <stdio.h>
#include <string.h>

#include "cpl_gfx.h"
#include "cpl_keyboard.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

// The T-Deck's interface: a status page, a chat page and a settings page.
//
// The palette is the dashboard's design tokens, kept as the stylesheet's hex
// and converted by RGB() so each can be checked against it. The type is the
// Tamzen bitmap family.
//
// Threading (cpl_ui.h): this file runs in its own task. Everything static
// below is that task's alone, except the published model and the action
// queue, which are the only two things the main loop touches.

static const char* TAG = "ui";

#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

#define C_BG       RGB(0x0c, 0x0e, 0x10)  // --bg
#define C_SURFACE  RGB(0x15, 0x18, 0x1c)  // --surface
#define C_RAISED   RGB(0x1c, 0x20, 0x26)  // --surface-raised
#define C_TRACK    RGB(0x26, 0x2b, 0x31)  // --track
#define C_BORDER   RGB(0x27, 0x2c, 0x33)  // --border
#define C_EDGE     RGB(0x3a, 0x42, 0x4b)  // --border-strong
#define C_TEXT     RGB(0xe8, 0xeb, 0xee)  // --text
#define C_MUTED    RGB(0x93, 0x9d, 0xa7)  // --text-muted
#define C_DIM      RGB(0x62, 0x6c, 0x76)  // --text-dim
#define C_GOOD     RGB(0x00, 0xcc, 0x44)  // --good
#define C_WARN     RGB(0xff, 0xb0, 0x20)  // --warn
#define C_BAD      RGB(0xff, 0x4d, 0x4d)  // --bad
#define C_ACCENT   RGB(0x3a, 0x72, 0xb0)  // --unknown, the resting accent

#define W GFX_W
#define H GFX_H
#define PAD 5
#define BODY_TOP 50
#define FOOT_H 18
#define BODY_BOTTOM (H - FOOT_H - 2)

// The body font is Tamzen 6x12: monospaced, so wrapping is by character.
#define CHAR_W 6
#define LINE_H 12

// ------------------------------------------------------------ shared state

static ui_model_t* s_pub;   // what main published last (guarded by s_lock)
static ui_model_t* s_view;  // this task's copy, drawn from
static SemaphoreHandle_t s_lock;
static uint32_t s_pub_gen;  // bumped by every publish (guarded by s_lock)
static QueueHandle_t s_actions;
static TaskHandle_t s_task;

static volatile uint32_t s_last_ms, s_max_ms, s_frames;

// ------------------------------------------------------------- task state

static ui_page_t s_page = UI_PAGE_STATUS;

typedef enum { CHAT_LIST = 0, CHAT_CONV } chat_view_t;
static chat_view_t s_chat = CHAT_LIST;
static int s_sel;           // highlighted contact in the list
static int s_list_top;      // first contact row shown
static uint64_t s_open;     // the conversation shown, in CHAT_CONV
static int s_scroll;        // conversation lines scrolled up from the newest

#define COMPOSE_MAX 160
static char s_compose[COMPOSE_MAX + 1];
static size_t s_compose_len;

// ------------------------------------------------------------------- icons

// Delivery marks: a clock while the message has not left this node, one tick
// once sent, two once the destination's RECEIPT came back, a cross if it
// failed.
static const char* const kTick[] = {"......x", ".....xx", "x...xx.", "xx.xx..", ".xxx...", "..x...."};
static const char* const kCross[] = {"xx...xx", ".xx.xx.", "..xxx..", ".xx.xx.", "xx...xx"};
static const char* const kClock[] = {".xxxxx.", "x..x..x", "x..x..x", "x..xx.x", "x.....x", ".xxxxx."};

static const char* const kSat[] = {"..x..", ".x.x.", "x.x.x", "..x..", "..x..", ".xxx."};

// Signal strength as four rising bars.
static void bars(int x, int y, int level, uint16_t on, uint16_t off) {
  for (int i = 0; i < 4; ++i) {
    const int h = 2 + i * 2;
    gfx_rect(x + i * 3, y + 8 - h, 2, h, i < level ? on : off);
  }
}

static int rssi_level(int16_t v) {
  if (v >= -60) return 4;
  if (v >= -80) return 3;
  if (v >= -100) return 2;
  if (v >= -115) return 1;
  return 0;
}

static uint16_t rssi_color(int16_t v, bool have) {
  if (!have) return C_DIM;
  if (v >= -70) return C_GOOD;
  if (v >= -105) return C_WARN;
  return C_BAD;
}

// Against the g3 10% rolling-hour budget: comfortable, close, or over.
static uint16_t duty_color(uint32_t tenths) {
  if (tenths < 50) return C_GOOD;
  if (tenths < 90) return C_WARN;
  return C_BAD;
}

// ------------------------------------------------------------------ chrome

static const char* const kTabs[UI_PAGE_COUNT] = {"STATUS", "CHAT", "CONFIG"};

static uint32_t total_unread(const ui_model_t* m) {
  uint32_t n = 0;
  for (uint8_t i = 0; i < m->contact_count; ++i) n += m->contacts[i].unread;
  return n;
}

static void chrome(const ui_model_t* m) {
  const ui_status_t* st = &m->st;
  gfx_clear(C_BG);

  gfx_rect(0, 0, W, 22, C_RAISED);
  gfx_hline(0, 22, W, C_ACCENT);
  const int x = gfx_text(&gfx_font_big, 6, 1, "CORVUS", C_TEXT);
  gfx_text(&gfx_font_big, x + 6, 1, "LORA", C_ACCENT);

  const int pw = gfx_text_w(&gfx_font_small, st->role) + 10;
  gfx_card(W - pw - PAD, 5, pw, 12, C_ACCENT, C_ACCENT);
  gfx_text(&gfx_font_small, W - pw - PAD + 5, 7, st->role, C_TEXT);

  gfx_rect(0, 23, W, 21, C_SURFACE);
  const int seg = W / 3;
  const uint32_t unread = total_unread(m);
  for (int i = 0; i < UI_PAGE_COUNT; ++i) {
    const int tx = i * seg;
    const int tw = (i < UI_PAGE_COUNT - 1) ? seg : W - seg * (UI_PAGE_COUNT - 1);
    uint16_t c = C_DIM;
    if (i == (int)s_page) {
      gfx_rect(tx, 23, tw, 21, C_BG);
      gfx_rect(tx, 41, tw, 3, C_ACCENT);
      c = C_TEXT;
    }
    char label[16];
    if (i == UI_PAGE_MESSAGES && unread) {
      snprintf(label, sizeof label, "%s %lu", kTabs[i], (unsigned long)unread);
      c = C_GOOD;
    } else {
      snprintf(label, sizeof label, "%s", kTabs[i]);
    }
    gfx_text_center(&gfx_font_body, tx, tw, 28, label, c);
    if (i) gfx_vline(tx, 25, 16, C_BORDER);
  }
  gfx_hline(0, 44, W, C_BORDER);

  gfx_rect(0, H - FOOT_H, W, FOOT_H, C_SURFACE);
  gfx_hline(0, H - FOOT_H - 1, W, C_BORDER);
  gfx_text(&gfx_font_body, 6, H - 15, st->time_text, st->time_valid ? C_MUTED : C_WARN);
  char duty[16];
  snprintf(duty, sizeof duty, "%lu.%lu%%", (unsigned long)(st->duty_tenths / 10),
           (unsigned long)(st->duty_tenths % 10));
  gfx_text_right(&gfx_font_body, W - 6, H - 15, duty, duty_color(st->duty_tenths));
}

// A section heading: a small dim label with a rule running out to the margin,
// and optionally a note tucked against the right edge.
static void section(int x, int y, int w, const char* label, const char* note) {
  gfx_text(&gfx_font_small, x, y, label, C_DIM);
  int right = x + w;
  if (note) {
    gfx_text_right(&gfx_font_small, x + w, y, note, C_DIM);
    right = x + w - gfx_text_w(&gfx_font_small, note) - 6;
  }
  const int lx = x + gfx_text_w(&gfx_font_small, label) + 6;
  gfx_hline(lx, y + 4, right - lx, C_BORDER);
}

static void stat(int x, int y, int w, const char* label, const char* value, uint16_t color) {
  gfx_text_center(&gfx_font_small, x, w, y, label, C_DIM);
  gfx_text_center(&gfx_font_big, x, w, y + 12, value, color);
}

static void kv(int y, const char* k, const char* v, uint16_t color) {
  gfx_text(&gfx_font_small, 12, y + 2, k, C_DIM);
  gfx_text_right(&gfx_font_body, 308, y, v, color);
}

// ------------------------------------------------------------ status page

static void format_uptime(char* out, size_t cap, uint32_t s) {
  if (s < 60) {
    snprintf(out, cap, "up %lus", (unsigned long)s);
  } else if (s < 3600) {
    snprintf(out, cap, "up %lum%02lus", (unsigned long)(s / 60), (unsigned long)(s % 60));
  } else {
    snprintf(out, cap, "up %luh%02lum", (unsigned long)(s / 3600),
             (unsigned long)((s / 60) % 60));
  }
}

static void page_status(const ui_status_t* st) {
  char v[32];

  gfx_card(PAD, BODY_TOP, W - 2 * PAD, 46, C_SURFACE, C_BORDER);
  snprintf(v, sizeof v, "%u/%u", st->adj_full, st->adj_total);
  stat(7, 55, 100, "LINKS", v, st->adj_full ? C_GOOD : (st->adj_total ? C_WARN : C_BAD));
  snprintf(v, sizeof v, "%u", st->net_nodes);
  stat(110, 55, 100, "NODES", v, C_TEXT);
  if (st->have_rssi) {
    snprintf(v, sizeof v, "%d", st->rssi);
  } else {
    snprintf(v, sizeof v, "--");
  }
  stat(213, 55, 100, "SIGNAL", v, rssi_color(st->rssi, st->have_rssi));
  gfx_vline(108, 58, 30, C_BORDER);
  gfx_vline(211, 58, 30, C_BORDER);

  section(6, 102, W - 12, "PEERS", NULL);
  int y = 113;
  if (st->peer_count == 0) {
    gfx_card(PAD, y, W - 2 * PAD, 22, C_SURFACE, C_BORDER);
    gfx_text_center(&gfx_font_body, PAD, W - 2 * PAD, y + 5, "no peers in range", C_DIM);
  }
  for (uint8_t i = 0; i < st->peer_count && i < 3; ++i) {
    const ui_peer_t* p = &st->peers[i];
    const bool full = strcmp(p->state, "FULL") == 0;
    gfx_card(PAD, y, W - 2 * PAD, 22, C_SURFACE, C_BORDER);
    gfx_rect(11, y + 9, 4, 4, full ? C_GOOD : C_WARN);
    snprintf(v, sizeof v, "%.14s", p->name[0] ? p->name : "?");
    gfx_text(&gfx_font_body, 22, y + 5, v, C_TEXT);
    gfx_text(&gfx_font_body, 108, y + 5, p->state, full ? C_GOOD : C_WARN);
    if (p->have_rssi) {
      bars(256, y + 7, rssi_level(p->rssi), rssi_color(p->rssi, true), C_TRACK);
      snprintf(v, sizeof v, "%d", p->rssi);
      gfx_text_right(&gfx_font_body, 309, y + 5, v, C_MUTED);
    }
    y += 25;
  }

  // Which board this is, and whether its timestamps can be trusted.
  gfx_card(PAD, 188, W - 2 * PAD, 30, C_SURFACE, C_BORDER);
  gfx_text(&gfx_font_small, 12, 193, "ID", C_DIM);
  if (st->node_name[0]) {
    snprintf(v, sizeof v, "%.24s", st->node_name);
  } else {
    snprintf(v, sizeof v, "%010llX", (unsigned long long)st->node_id);
  }
  gfx_text(&gfx_font_body, 30, 191, v, C_TEXT);
  // v5 3: the identity is who, the locator is where; a Host without a lease
  // has nowhere to be reached.
  if (st->locator) {
    snprintf(v, sizeof v, "%012llX", (unsigned long long)st->locator);
    gfx_text_right(&gfx_font_small, 309, 193, v, C_MUTED);
  } else {
    gfx_text_right(&gfx_font_small, 309, 193, "no locator", C_WARN);
  }

  const uint16_t cc = st->time_valid ? C_GOOD : C_WARN;
  gfx_art(12, 206, kSat, 6, cc);
  gfx_text(&gfx_font_small, 23, 206, st->clock_source, cc);
  char up[16];
  format_uptime(up, sizeof up, st->uptime_s);
  snprintf(v, sizeof v, "rx %lu tx %lu  %s", (unsigned long)st->rx_payloads,
           (unsigned long)st->tx_payloads, up);
  gfx_text_right(&gfx_font_small, 309, 206, v, C_MUTED);
}

// -------------------------------------------------------------- chat page

static const ui_contact_t* contact_by_id(const ui_model_t* m, uint64_t id) {
  for (uint8_t i = 0; i < m->contact_count; ++i) {
    if (m->contacts[i].id == id) return &m->contacts[i];
  }
  return NULL;
}

static const ui_msg_t* last_msg_with(const ui_model_t* m, uint64_t id) {
  for (int i = (int)m->msg_count - 1; i >= 0; --i) {
    if (m->msgs[i].peer == id) return &m->msgs[i];
  }
  return NULL;
}

// How a contact is reached, in a word the operator can act on.
static void reach_text(const ui_contact_t* c, char* out, size_t cap, uint16_t* color) {
  if (c->flags & UI_CONTACT_ADJACENT) {
    snprintf(out, cap, "direct");
    *color = C_GOOD;
  } else if (c->flags & UI_CONTACT_ROUTED) {
    snprintf(out, cap, "%u hops", (unsigned)c->hops);
    *color = C_GOOD;
  } else if (c->flags & UI_CONTACT_HEARD) {
    snprintf(out, cap, "heard");
    *color = C_MUTED;
  } else {
    snprintf(out, cap, "no route");
    *color = C_DIM;
  }
}

// The compose field along the bottom of the chat page, with its caret. The
// tail scrolls into view once the line is wider than the field.
static void compose_field(int y, const char* hint) {
  gfx_card(PAD, y, W - 2 * PAD, 22, C_RAISED, C_EDGE);
  gfx_text(&gfx_font_body, 11, y + 5, ">", C_ACCENT);
  if (s_compose_len == 0 && hint) {
    gfx_text(&gfx_font_small, 24, y + 7, hint, C_DIM);
    gfx_rect(22, y + 4, 2, 13, C_ACCENT);
    return;
  }
  const int avail = W - 2 * PAD - 26;
  const char* from = s_compose;
  while (gfx_text_w(&gfx_font_body, from) > avail && *from) ++from;
  const int cx = gfx_text(&gfx_font_body, 22, y + 5, from, C_TEXT);
  gfx_rect(cx + 1, y + 4, 2, 13, C_ACCENT);
}

#define ROW_H 24
#define LIST_TOP BODY_TOP
#define COMPOSE_Y (BODY_BOTTOM - 22)
#define LIST_ROWS ((COMPOSE_Y - 4 - LIST_TOP) / ROW_H)

static void page_contacts(const ui_model_t* m) {
  if (m->contact_count == 0) {
    gfx_text_center(&gfx_font_body, 0, W, 100, "no nodes known yet", C_DIM);
    gfx_text_center(&gfx_font_small, 0, W, 116, "type @<node> <text> to send", C_DIM);
  }
  if (s_sel >= m->contact_count) s_sel = m->contact_count ? m->contact_count - 1 : 0;
  if (s_sel < s_list_top) s_list_top = s_sel;
  if (s_sel >= s_list_top + LIST_ROWS) s_list_top = s_sel - LIST_ROWS + 1;

  char v[40];
  int y = LIST_TOP;
  for (int i = s_list_top; i < m->contact_count && i < s_list_top + LIST_ROWS; ++i) {
    const ui_contact_t* c = &m->contacts[i];
    const bool sel = (i == s_sel);
    gfx_card(PAD, y, W - 2 * PAD, ROW_H - 2, sel ? C_RAISED : C_SURFACE, sel ? C_ACCENT : C_BORDER);
    uint16_t rc;
    reach_text(c, v, sizeof v, &rc);
    gfx_rect(11, y + 9, 4, 4, rc);
    char id[40];
    if (c->name[0]) {
      snprintf(id, sizeof id, "%.30s", c->name);
    } else {
      snprintf(id, sizeof id, "%010llX", (unsigned long long)c->id);
    }
    gfx_text(&gfx_font_body, 20, y + 1, id, C_TEXT);
    const int unread_w = c->unread ? 30 : 0;
    gfx_text_right(&gfx_font_small, W - PAD - 8 - unread_w, y + 3, v, rc);
    // The last word exchanged, so the list says what each conversation is.
    const ui_msg_t* lm = last_msg_with(m, c->id);
    if (lm) {
      char pv[44];
      snprintf(pv, sizeof pv, "%s%.34s", lm->state == UI_MSG_RECEIVED ? "" : "me: ", lm->text);
      gfx_text(&gfx_font_small, 20, y + 12, pv, c->unread ? C_TEXT : C_DIM);
    }
    if (c->unread) {
      snprintf(v, sizeof v, "%u", (unsigned)c->unread);
      const int pw = gfx_text_w(&gfx_font_small, v) + 10;
      gfx_card(W - PAD - 6 - pw, y + 5, pw, 12, C_GOOD, C_GOOD);
      gfx_text(&gfx_font_small, W - PAD - 1 - pw, y + 7, v, C_BG);
    }
    y += ROW_H;
  }
  if (m->contact_count > LIST_ROWS) {
    snprintf(v, sizeof v, "%d/%u", s_sel + 1, (unsigned)m->contact_count);
    gfx_text_right(&gfx_font_small, W - PAD, COMPOSE_Y - 10, v, C_DIM);
  }
  compose_field(COMPOSE_Y, m->contact_count ? "type to message the highlighted node" : NULL);
}

// Word-wrap text into at most max_lines lines of at most cols characters.
// Each line is a (start, length) pair into text.
typedef struct {
  uint8_t start, len;
} span_t;

static int wrap(const char* text, int cols, span_t* out, int max_lines) {
  const int n = (int)strlen(text);
  int i = 0, lines = 0;
  while (i < n && lines < max_lines) {
    while (i < n && text[i] == ' ') ++i;  // no line starts with a space
    if (i >= n) break;
    int end = i + cols;
    if (end >= n) {
      end = n;
    } else {
      int brk = end;
      while (brk > i && text[brk] != ' ') --brk;
      if (brk > i) end = brk;  // else a word longer than the line is cut
    }
    out[lines].start = (uint8_t)i;
    out[lines].len = (uint8_t)(end - i);
    ++lines;
    i = end;
  }
  return lines;
}

#define BUBBLE_COLS 38
#define BUBBLE_MAX_LINES 6

static void page_conversation(const ui_model_t* m) {
  const ui_contact_t* c = contact_by_id(m, s_open);
  char v[40];

  // Messages, newest at the bottom, laid out upwards from just above the
  // compose field; s_scroll lines up from the newest.
  const int top = BODY_TOP + 16;
  const int bottom = COMPOSE_Y - 3;
  int y = bottom + s_scroll * LINE_H;
  int shown = 0;
  for (int i = (int)m->msg_count - 1; i >= 0; --i) {
    const ui_msg_t* msg = &m->msgs[i];
    if (msg->peer != s_open) continue;
    span_t lines[BUBBLE_MAX_LINES];
    const int nl = wrap(msg->text, BUBBLE_COLS, lines, BUBBLE_MAX_LINES);
    if (nl == 0) continue;
    int widest = 0;
    for (int k = 0; k < nl; ++k) {
      if (lines[k].len > widest) widest = lines[k].len;
    }
    const int bh = nl * LINE_H + 6;
    const int bw = widest * CHAR_W + 12;
    y -= bh + 3;
    if (y + bh < top) break;
    ++shown;
    if (y > bottom) continue;  // scrolled below the fold
    const bool out = msg->state != UI_MSG_RECEIVED;
    const int x = out ? W - PAD - bw : PAD;
    gfx_card(x, y, bw, bh, out ? C_ACCENT : C_RAISED, out ? C_ACCENT : C_BORDER);
    for (int k = 0; k < nl; ++k) {
      char line[BUBBLE_COLS + 1];
      memcpy(line, msg->text + lines[k].start, lines[k].len);
      line[lines[k].len] = 0;
      gfx_text(&gfx_font_body, x + 6, y + 3 + k * LINE_H, line, C_TEXT);
    }
    // Delivery, beside the bubble: held here, sent, delivered end to end, or
    // given up.
    if (out) {
      const int my = y + bh - 9;
      if (msg->state == UI_MSG_DELIVERED) {
        gfx_art(x - 15, my, kTick, 6, C_GOOD);
        gfx_art(x - 11, my, kTick, 6, C_GOOD);
      } else if (msg->state == UI_MSG_FAILED) {
        gfx_art(x - 10, my, kCross, 5, C_BAD);
      } else if (msg->state == UI_MSG_WAITING) {
        gfx_art(x - 10, my, kClock, 6, C_DIM);
      } else {
        gfx_art(x - 10, my, kTick, 6, C_MUTED);
      }
    } else if (msg->hops > 1) {
      snprintf(v, sizeof v, "%uh", (unsigned)msg->hops);
      gfx_text(&gfx_font_small, x + bw + 3, y + bh - 10, v, C_DIM);
    }
  }
  // The header last, so a bubble scrolled up under it is covered.
  gfx_rect(0, BODY_TOP - 5, W, 18, C_SURFACE);
  gfx_hline(0, BODY_TOP + 13, W, C_BORDER);
  gfx_text(&gfx_font_small, 6, BODY_TOP - 1, "<", C_ACCENT);
  if (c && c->name[0]) {
    snprintf(v, sizeof v, "%.28s", c->name);
  } else {
    snprintf(v, sizeof v, "%010llX", (unsigned long long)s_open);
  }
  gfx_text(&gfx_font_bold, 16, BODY_TOP - 3, v, C_TEXT);
  if (c) {
    uint16_t rc;
    reach_text(c, v, sizeof v, &rc);
    gfx_text_right(&gfx_font_small, W - 6, BODY_TOP - 1, v, rc);
  } else {
    gfx_text_right(&gfx_font_small, W - 6, BODY_TOP - 1, "unknown", C_DIM);
  }
  if (shown == 0) {
    gfx_text_center(&gfx_font_body, 0, W, 110, "no messages yet", C_DIM);
  }
  compose_field(COMPOSE_Y, "message, enter to send");
}

// ------------------------------------------------------------ config page

static void page_config(const ui_status_t* st) {
  char v[32];

  // The radio profile is fixed g3 (spec 7.1): every node must share it to hear
  // the others, so it is shown, not offered.
  section(6, 50, W - 12, "RADIO", "read only");
  gfx_card(PAD, 60, W - 2 * PAD, 56, C_SURFACE, C_BORDER);
  kv(64, "BAND", "869.525 MHz", C_TEXT);
  kv(77, "MODE", "SF9 BW125 4/5", C_TEXT);
  snprintf(v, sizeof v, "%d dBm", st->tx_dbm);
  kv(90, "POWER", v, C_TEXT);
  kv(103, "DUTY", "10% budget", C_TEXT);

  section(6, 121, W - 12, "NETWORK", NULL);
  gfx_card(PAD, 131, W - 2 * PAD, 43, C_SURFACE, C_BORDER);
  snprintf(v, sizeof v, "%04X", st->network_id);
  kv(135, "NET ID", v, C_TEXT);
  kv(148, "ROLE", st->role, C_ACCENT);
  kv(161, "ADMIT", st->admission, strcmp(st->admission, "TOFU") == 0 ? C_WARN : C_GOOD);

  section(6, 179, W - 12, "DEVICE", NULL);
  gfx_card(PAD, 189, W - 2 * PAD, 30, C_SURFACE, C_BORDER);
  kv(193, "BOARD", CORVUS_BOARD_NAME, C_TEXT);
  kv(206, "FIRMWARE", st->version, C_TEXT);
}

// ------------------------------------------------------------------ input

static void page_step(int delta) {
  int p = (int)s_page + delta;
  while (p < 0) p += UI_PAGE_COUNT;
  s_page = (ui_page_t)(p % UI_PAGE_COUNT);
}

static void post(const ui_action_t* a) {
  if (s_actions) xQueueSend(s_actions, a, 0);  // full: dropped, nothing waits
}

static void open_conversation(uint64_t id) {
  s_chat = CHAT_CONV;
  s_open = id;
  s_scroll = 0;
  ui_action_t a = {.kind = UI_ACT_READ, .dest = id};
  post(&a);
}

// Enter on the compose line. "@target text" goes to target from anywhere; a
// plain line goes to the open conversation, or from the list to the
// highlighted contact, whose conversation then opens.
static void send_compose(const ui_model_t* m) {
  if (s_compose_len == 0) return;
  ui_action_t a;
  memset(&a, 0, sizeof a);
  a.kind = UI_ACT_SEND;
  const char* text = s_compose;
  if (s_compose[0] == '@') {
    int used = 0;
    sscanf(s_compose + 1, "%63s%n", a.target, &used);
    text = s_compose + 1 + used;
    while (*text == ' ') ++text;
    if (!a.target[0] || !*text) return;
  } else if (s_chat == CHAT_CONV) {
    a.dest = s_open;
  } else if (s_sel < m->contact_count) {
    a.dest = m->contacts[s_sel].id;
    open_conversation(a.dest);
  } else {
    return;  // nobody to send it to; leave the line for the operator
  }
  snprintf(a.text, sizeof a.text, "%s", text);
  post(&a);
  s_compose_len = 0;
  s_compose[0] = 0;
  s_scroll = 0;
}

// One keypress or trackball event. True if anything on screen may change.
static bool handle_key(char k, const ui_model_t* m) {
  const unsigned char u = (unsigned char)k;
  switch (u) {
    case KEY_LEFT:  page_step(-1); return true;
    case KEY_RIGHT: page_step(+1); return true;
    case '\t':      page_step(+1); return true;
    default: break;
  }

  if (s_page != UI_PAGE_MESSAGES) {
    if (u == 0x1B) {
      page_step(+1);  // esc, where tab is missing
      return true;
    }
    // Off the chat page, digits jump straight to a page.
    if (k >= '1' && k <= '0' + UI_PAGE_COUNT) {
      s_page = (ui_page_t)(k - '1');
      return true;
    }
    return false;
  }

  // The chat page.
  if (u == KEY_UP) {
    if (s_chat == CHAT_LIST) {
      if (s_sel > 0) --s_sel;
    } else {
      ++s_scroll;
    }
    return true;
  }
  if (u == KEY_DOWN) {
    if (s_chat == CHAT_LIST) {
      if (s_sel + 1 < m->contact_count) ++s_sel;
    } else if (s_scroll > 0) {
      --s_scroll;
    }
    return true;
  }
  if (u == KEY_SELECT) {
    if (s_chat == CHAT_LIST) {
      if (s_compose_len) {
        send_compose(m);
      } else if (s_sel < m->contact_count) {
        open_conversation(m->contacts[s_sel].id);
      }
    } else if (s_compose_len) {
      send_compose(m);
    } else {
      s_chat = CHAT_LIST;
    }
    return true;
  }
  if (u == 0x1B) {  // esc: back out one level, then off the page
    if (s_compose_len) {
      s_compose_len = 0;
      s_compose[0] = 0;
    } else if (s_chat == CHAT_CONV) {
      s_chat = CHAT_LIST;
    } else {
      page_step(+1);
    }
    return true;
  }
  if (u == 0x0D || u == '\n') {
    if (s_compose_len) {
      send_compose(m);
    } else if (s_chat == CHAT_LIST && s_sel < m->contact_count) {
      open_conversation(m->contacts[s_sel].id);
    }
    return true;
  }
  if (u == 0x08 || u == 0x7F) {
    if (s_compose_len) {
      s_compose[--s_compose_len] = 0;
    } else if (s_chat == CHAT_CONV) {
      s_chat = CHAT_LIST;  // backspace on an empty line backs out
    }
    return true;
  }
  if (u >= 0x20 && u < 0x7F && s_compose_len < COMPOSE_MAX) {
    s_compose[s_compose_len++] = k;
    s_compose[s_compose_len] = 0;
    return true;
  }
  return false;
}

// A tap on the touchscreen, at screen pixel (x, y). True if anything may
// change. The tab bar switches pages; on the chat page a contact row opens
// its conversation, and the conversation's header goes back to the list.
static bool handle_tap(int x, int y, const ui_model_t* m) {
  if (m->st.pairing) return false;  // the passkey stays put until it is done
  if (y < 44) {
    const int seg = W / 3;
    int p = x / seg;
    if (p >= UI_PAGE_COUNT) p = UI_PAGE_COUNT - 1;
    s_page = (ui_page_t)p;
    return true;
  }
  if (s_page != UI_PAGE_MESSAGES) return false;
  if (s_chat == CHAT_CONV) {
    if (y < BODY_TOP + 14) {
      s_chat = CHAT_LIST;
      return true;
    }
    return false;
  }
  if (y >= LIST_TOP && y < LIST_TOP + LIST_ROWS * ROW_H) {
    const int i = s_list_top + (y - LIST_TOP) / ROW_H;
    if (i < m->contact_count) {
      s_sel = i;
      open_conversation(m->contacts[i].id);
      return true;
    }
  }
  return false;
}

// -------------------------------------------------------------- drawing

// Seven-segment figures, for the pairing passkey: segments a..g as bits.
static const uint8_t kSeg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

static void seven_seg(int x, int y, int w, int h, int t, char d, uint16_t c) {
  if (d < '0' || d > '9') return;
  const uint8_t s = kSeg[d - '0'];
  const int half = h / 2;
  if (s & 0x01) gfx_rect(x, y, w, t, c);
  if (s & 0x02) gfx_rect(x + w - t, y, t, half + t / 2, c);
  if (s & 0x04) gfx_rect(x + w - t, y + half - t / 2, t, h - half + t / 2, c);
  if (s & 0x08) gfx_rect(x, y + h - t, w, t, c);
  if (s & 0x10) gfx_rect(x, y + half - t / 2, t, h - half + t / 2, c);
  if (s & 0x20) gfx_rect(x, y, t, half + t / 2, c);
  if (s & 0x40) gfx_rect(x, y + half - t / 2, w, t, c);
}

// The pairing passkey, over everything, half the screen high: shown only
// while a client is pairing, in figures readable at arm's length.
static void pairing_overlay(const ui_status_t* st) {
  gfx_clear(C_BG);
  char v[24];
  snprintf(v, sizeof v, "BLUETOOTH PAIRING  %us", (unsigned)st->pair_seconds);
  gfx_text_center(&gfx_font_body, 0, W, 8, v, st->pair_seconds > 15 ? C_MUTED : C_WARN);
  char digits[16];
  snprintf(digits, sizeof digits, "%03lu%03lu", (unsigned long)((st->passkey % 1000000) / 1000),
           (unsigned long)(st->passkey % 1000));
  // Two groups of three figures, centred.
  const int w = 30, h = 120, t = 8, gap = 8, mid = 20;
  int x = (W - (6 * w + 4 * gap + mid)) / 2;
  for (int i = 0; i < 6; ++i) {
    seven_seg(x, (H - h) / 2, w, h, t, digits[i], C_TEXT);
    x += w + (i == 2 ? mid : gap);
  }
  gfx_text_center(&gfx_font_body, 0, W, H - 20, "enter this on the device", C_MUTED);
}

static void draw(const ui_model_t* m) {
  const int64_t t0 = esp_timer_get_time();
  chrome(m);
  switch (s_page) {
    case UI_PAGE_MESSAGES:
      if (s_chat == CHAT_CONV) {
        page_conversation(m);
      } else {
        page_contacts(m);
      }
      break;
    case UI_PAGE_SETTINGS: page_config(&m->st); break;
    case UI_PAGE_STATUS:
    default:               page_status(&m->st); break;
  }
  if (m->st.notice[0] && !m->st.pairing) {
    gfx_card(PAD, 96, W - 2 * PAD, 40, C_RAISED, C_WARN);
    gfx_text_center(&gfx_font_body, PAD, W - 2 * PAD, 110, m->st.notice, C_TEXT);
  }
  if (m->st.pairing) pairing_overlay(&m->st);
  gfx_flush();
  const uint32_t ms = (uint32_t)((esp_timer_get_time() - t0) / 1000);
  s_last_ms = ms;
  if (ms > s_max_ms) s_max_ms = ms;
  ++s_frames;
}

// A conversation that is open and on screen is read: tell main whenever the
// model says it has unread messages, so the count clears as they arrive.
static void keep_open_conversation_read(const ui_model_t* m) {
  if (s_page != UI_PAGE_MESSAGES || s_chat != CHAT_CONV) return;
  const ui_contact_t* c = contact_by_id(m, s_open);
  if (c && c->unread) {
    ui_action_t a = {.kind = UI_ACT_READ, .dest = s_open};
    post(&a);
  }
}

static void ui_task(void* arg) {
  (void)arg;
  uint32_t seen_gen = 0;
  bool touch_was_down = false;
  int64_t last_draw_us = 0;
  bool dirty = true;
  for (;;) {
    // Input first: every key waiting, so a fast typist is never behind.
    for (int i = 0; i < 16; ++i) {
      const char k = keyboard_read();
      if (!k) break;
      if (handle_key(k, s_view)) dirty = true;
    }
    // Then the touchscreen: a tap is the moment a finger lands.
    {
      int tx = 0, ty = 0;
      const bool down = touch_read(&tx, &ty);
      if (down && !touch_was_down) {
        if (handle_tap(tx, ty, s_view)) dirty = true;
      }
      touch_was_down = down;
    }
    // Then whatever main has published since the last pass.
    if (xSemaphoreTake(s_lock, 0) == pdTRUE) {
      if (s_pub_gen != seen_gen) {
        memcpy(s_view, s_pub, sizeof *s_view);
        seen_gen = s_pub_gen;
        dirty = true;
      }
      xSemaphoreGive(s_lock);
    }
    if (dirty) keep_open_conversation_read(s_view);
    const int64_t now = esp_timer_get_time();
    // Redraw on any change, and once a second regardless for the clock.
    if (dirty || now - last_draw_us >= 1000000) {
      draw(s_view);
      last_draw_us = now;
      dirty = false;
    }
    // Woken early by a publish; otherwise poll the keyboard every 10 ms.
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(10));
  }
}

// -------------------------------------------------------------- interface

bool ui_start(void) {
  if (s_task) return true;
  if (!gfx_ready()) return false;
  s_pub = heap_caps_calloc(1, sizeof(ui_model_t), MALLOC_CAP_SPIRAM);
  s_view = heap_caps_calloc(1, sizeof(ui_model_t), MALLOC_CAP_SPIRAM);
  s_lock = xSemaphoreCreateMutex();
  s_actions = xQueueCreate(8, sizeof(ui_action_t));
  if (!s_pub || !s_view || !s_lock || !s_actions) {
    ESP_LOGE(TAG, "no memory for the interface");
    return false;
  }
  snprintf(s_view->st.role, sizeof s_view->st.role, "...");
  snprintf(s_view->st.time_text, sizeof s_view->st.time_text, "starting");
  // Core 1: the protocol, the radio and NimBLE live on core 0. Priority one
  // above idle, like the main task, so neither can starve the other.
  if (xTaskCreatePinnedToCore(ui_task, "ui", 6144, NULL, 2, &s_task, 1) != pdPASS) {
    ESP_LOGE(TAG, "interface task not created");
    return false;
  }
  ESP_LOGI(TAG, "interface task up on core 1");
  return true;
}

void ui_publish(const ui_model_t* m) {
  if (!s_task || !m) return;
  if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(5)) != pdTRUE) return;  // the next publish carries it
  memcpy(s_pub, m, sizeof *s_pub);
  ++s_pub_gen;
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

bool ui_poll_action(ui_action_t* out) {
  if (!s_actions || !out) return false;
  return xQueueReceive(s_actions, out, 0) == pdTRUE;
}

void ui_frame_stats(uint32_t* last_ms, uint32_t* max_ms, uint32_t* frames) {
  if (last_ms) *last_ms = s_last_ms;
  if (max_ms) *max_ms = s_max_ms;
  if (frames) *frames = s_frames;
  s_max_ms = 0;
  s_frames = 0;
}

#else  // no TFT on this board: stubs; main draws the Heltec display itself

bool ui_start(void) { return false; }
void ui_publish(const ui_model_t* m) { (void)m; }
bool ui_poll_action(ui_action_t* out) {
  (void)out;
  return false;
}
void ui_frame_stats(uint32_t* last_ms, uint32_t* max_ms, uint32_t* frames) {
  if (last_ms) *last_ms = 0;
  if (max_ms) *max_ms = 0;
  if (frames) *frames = 0;
}

#endif  // CORVUS_HAS_TFT
