#include "forge.h"
#include "comic/scene.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef fw_ui_rect_t Rect;
typedef struct
{
   float x, y;
} Point;
static const uint32_t ink = 0x171825ff, paper = 0xfff6e3ff, gold = 0xffc447ff, mint = 0x66e0d0ff, coral = 0xff836aff,
                      muted = 0xb4b8c9ff, rule = 0x383b4cff, button = 0x272939ff;
static const char *const styles[] = {"Cel", "Comic", "Noir", "Kiln", "Drypoint", "Night", "Frost", "Fault", "Storybook", "Astral"};

Layout forge_layout(fw_viewport_t v)
{
   Layout l = {0};
   l.scale = fmaxf(.001f, fminf(v.width / 1200.f, v.height / 720.f));
   l.w = v.width / l.scale;
   l.h = v.height / l.scale;
   l.cx = PANEL * .5f;
   l.cy = (l.h - 150) * .5f;
   l.radius = 125;
   for (int i = 0; i < LANDMARKS; i++)
      l.presets[i] = (Rect){22 + 133 * (i % 3), l.h - 172 + 50 * (i / 3), 126, 42};
   float left = PANEL + 36, right = l.w - 36;
   l.save[0] = (Rect){left + 175, l.h - 103, 78, 30};
   l.save[1] = (Rect){right - 253, l.h - 103, 78, 30};
   l.load[0] = (Rect){left, l.h - 105, 168, 34};
   l.load[1] = (Rect){right - 168, l.h - 105, 168, 34};
   l.bar = (Rect){left + 10, l.h - 60, right - left - 20, 36};
   l.play = (Rect){(right + left) * .5f - 63, l.h - 109, 126, 39};
   l.style = (Rect){right - 132, 30, 132, 36};
   l.reset = (Rect){PANEL - 64, 23, 40, 40};
   return l;
}
static bool hit(Rect r, float x, float y)
{
   return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}
int forge_hit(const Layout *l, float x, float y)
{
   if (hit(l->reset, x, y))
      return RESET;
   if (hit(l->style, x, y))
      return STYLE;
   if (hit(l->play, x, y))
      return PLAY;
   if (hit((Rect){l->bar.x - 16, l->bar.y, l->bar.w + 32, l->bar.h}, x, y))
      return BAR;
   for (int i = 0; i < 2; i++)
   {
      if (hit(l->save[i], x, y))
         return SAVE + i;
      if (hit(l->load[i], x, y))
         return LOAD + i;
   }
   for (int i = 0; i < LANDMARKS; i++)
      if (hit(l->presets[i], x, y))
         return PRESET + i;
   float dx = x - l->cx, dy = y - l->cy;
   if (fabsf(dx) < 19 && fabsf(dy) <= l->radius + 15 && fabsf(dy) > fabsf(dx))
      return AXIS + (dy > 0 ? 2 : 0);
   if (fabsf(dy) < 19 && fabsf(dx) <= l->radius + 15 && fabsf(dx) > fabsf(dy))
      return AXIS + (dx > 0 ? 1 : 3);
   return x > PANEL && y < l->h - FOOT ? ORBIT : NONE;
}
static void
text(fw_ui_canvas_t *ui, float x, float y, fw_ui_font_t face, float size, uint32_t col, const char *str, float align)
{
   float w = fw_ui_text_width(face, size, 0, str);
   fw_ui_text(ui, x - w * align, y - size * .64f, face, size, 0, col, str);
}
static void disc(fw_ui_canvas_t *ui, Point p, float r, uint32_t col)
{
   fw_ui_rounded_rect(ui, (Rect){p.x - r, p.y - r, 2 * r, 2 * r}, r, col);
}
static void edge(fw_ui_canvas_t *ui, Point a, Point b, float width, uint32_t col)
{
   fw_ui_line(ui, a.x, a.y, b.x, b.y, width, col);
}
static Point node(const Layout *l, int i, float rank)
{
   static const int dx[] = {0, 1, 0, -1}, dy[] = {-1, 0, 1, 0};
   float d = 20 + (l->radius - 20) * rank / WK_RANK;
   return (Point){l->cx + d * dx[i], l->cy + d * dy[i]};
}
static void web(fw_ui_canvas_t *ui, Point points[], float width, uint32_t col)
{
   for (int i = 0; i < 4; i++)
      edge(ui, points[i], points[(i + 1) % 4], width, col);
}
static void ghost(fw_ui_canvas_t *ui, const Layout *l, Build v, uint32_t col)
{
   for (int i = 0; i < 4; i++)
   {
      int j = (i + 1) % 4;
      Point a = node(l, i, v.ranks[i]), b = node(l, j, v.ranks[j]);
      disc(ui, a, 4, col);
      int n = (int)(hypotf(b.x - a.x, b.y - a.y) / 9);
      for (int k = 0; k < n; k++)
      {
         float u = (float)k / n, t = (k + .44f) / n;
         fw_ui_line(
             ui, a.x + u * (b.x - a.x), a.y + u * (b.y - a.y), a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), 1.4f, col);
      }
   }
}
static void radar(Forge *s, const Layout *l)
{
   fw_ui_canvas_t *ui = &s->ui;
   Point pts[4], live[4];
   for (int i = 0; i < 4; i++)
      live[i] = node(l, i, s->live.ranks[i]);
   // Scan lines fill the current polygon. The rim remains independently draggable.
   for (int i = (int)live[0].y; i < live[2].y; i++)
   {
      float edgeY = i < l->cy ? live[0].y : live[2].y;
      float t = fminf(1, (i + .5f - edgeY) / (l->cy - edgeY));
      fw_ui_rect(
          ui,
          (Rect){l->cx + (live[3].x - l->cx) * t, i, (live[1].x - live[3].x) * t, 1},
          (i % 5 == 0) ? 0xffbd3b46 : 0xffbd3b26);
   }
   for (int k = 0; k <= 5; k++)
   {
      for (int j = 0; j < 4; j++)
         pts[j] = node(l, j, k);
      web(ui, pts, 1, k == 5 ? 0x727588ff : 0x55586baf);
   }
   for (int i = 0; i < 4; i++)
   {
      bool hot = s->drag == AXIS + i || s->hover == AXIS + i;
      edge(ui, (Point){l->cx, l->cy}, pts[i], hot ? 2 : 1.2f, hot ? gold : 0x6f7183ff);
      for (int k = 0; k <= 5; k++)
         disc(ui, node(l, i, k), 2.5f, k == 5 ? paper : 0x999aabff);
   }
   ghost(ui, l, s->ends[0], mint);
   ghost(ui, l, s->ends[1], coral);
   web(ui, live, 6, ink);
   web(ui, live, 3, gold);
   disc(ui, (Point){l->cx, l->cy}, 3, muted);
   const char *names[] = {"DAMAGE", "FIRE RATE", "CAPACITY", "PRECISION"};
   const Point tags[] = {{l->cx, l->cy - 167}, {PANEL - 45, l->cy - 11}, {l->cx, l->cy + 148}, {45, l->cy - 11}};
   for (int i = 0; i < 4; i++)
   {
      bool hot = s->drag == AXIS + i || s->hover == AXIS + i;
      disc(ui, live[i], hot ? 18 : 14, 0xffc44732);
      disc(ui, live[i], hot ? 14 : 11, ink);
      disc(ui, live[i], hot ? 11 : 8, hot ? paper : gold);
      disc(ui, live[i], 3, ink);
      text(ui, tags[i].x, tags[i].y, FW_UI_HEADING, 13, hot ? gold : paper, names[i], .5f);
      char n[24];
      snprintf(n, sizeof n, "%.2f", s->live.ranks[i]);
      text(ui, tags[i].x, tags[i].y + 22, FW_UI_MONO, 18, gold, n, .5f);
   }
}
static int landmark(Build v)
{
   for (int j = 0; j < LANDMARKS; j++)
   {
      unsigned i = 0;
      for (; i < WK_INPUTS; i++)
         if (fabsf(v.ranks[i] - landmarks[j].build.ranks[i]) > .0001f)
            break;
      if (i == WK_INPUTS)
         return j;
   }
   return -1;
}
static void left_panel(Forge *s, const Layout *l)
{
   fw_ui_canvas_t *ui = &s->ui;
   fw_ui_rect(ui, (Rect){0, 0, PANEL, l->h}, ink);
   for (int i = 0; i < 3; i++)
      fw_ui_line(ui, 25 + 10 * i, 54, 35 + 10 * i, 33, 6, gold);
   text(ui, 73, 43, FW_UI_HEADING, 25, paper, "WEAPON FORGE", 0);
   fw_ui_rounded_rect(ui, l->reset, 5, s->hover == RESET ? rule : button);
   fw_ui_icon(ui, FW_UI_ICON_RELOAD, l->reset.x + 9, l->reset.y + 9, 22, paper);
   const char *hint = "Drag a node or click along its axis.";
   const char *tips[] = {
       "Damage widens the bore and reinforces the frame.",
       "Fire rate adds a vented jacket and faster cycling.",
       "Capacity extends the feed and adds a stock.",
       "Precision extends the barrel and raises the optic."};
   int focus = s->drag ? s->drag : s->hover;
   if (focus >= AXIS && focus < PRESET)
      hint = tips[focus - AXIS];
   if (focus == RESET)
      hint = "Restore the original pump and sniper blend.";
   if (focus == SAVE || focus == SAVE + 1)
      hint = "Replace this endpoint with the current build.";
   if (focus == BAR)
      hint = "Slide between the two saved stat shapes.";
   text(ui, 24, 83, FW_UI_BODY, 15, muted, hint, 0);
   radar(s, l);
   float y = l->h - 199;
   const char *labels[] = {"Live", "Build A", "Build B"};
   uint32_t colors[] = {gold, mint, coral};
   float legend = l->cy + 203;
   for (int i = 0; i < 3; i++)
   {
      float x = 77 + 96 * i;
      if (i == 0)
         fw_ui_line(ui, x, legend, x + 17, legend, 2.7f, colors[i]);
      else
         for (int j = 0; j < 3; j++)
            fw_ui_line(ui, x + 7 * j, legend, x + 7 * j + 3, legend, 1.7f, colors[i]);
      text(ui, x + 26, legend, FW_UI_BODY, 13, muted, labels[i], 0);
   }
   text(ui, 24, y, FW_UI_HEADING, 14, muted, "STARTING POINTS", 0);
   fw_ui_rect(ui, (Rect){168, y, PANEL - 192, 1}, rule);
   int current = landmark(s->live);
   for (int i = 0; i < LANDMARKS; i++)
   {
      Rect r = l->presets[i];
      bool active = i == current, hot = s->hover == PRESET + i;
      fw_ui_rounded_rect(ui, r, 5, active ? gold : hot ? rule : button);
      Point mini[4];
      for (int j = 0; j < 4; j++)
      {
         mini[j] = node(l, j, landmarks[i].build.ranks[j]);
         mini[j].x = r.x + 18 + (mini[j].x - l->cx) * .08f;
         mini[j].y = r.y + 21 + (mini[j].y - l->cy) * .08f;
      }
      web(ui, mini, 1.8f, active ? ink : gold);
      text(ui, r.x + 34, r.y + 21, FW_UI_BODY, 14, active ? ink : paper, landmarks[i].name, 0);
   }
}
static void mix_panel(Forge *s, const Layout *l)
{
   fw_ui_canvas_t *ui = &s->ui;
   fw_ui_rect(ui, (Rect){PANEL, l->h - FOOT, l->w - PANEL, FOOT}, 0x1d1f2dff);
   float left = PANEL + 36, right = l->w - 36, y = l->h - FOOT + 36;
   text(ui, left, y, FW_UI_HEADING, 17, paper, "MERGE", 0);
   text(ui, left + 85, y, FW_UI_BODY, 15, muted, "Set two builds, then drag the slider.", 0);
   char str[64];
   if (s->linked)
      snprintf(str, sizeof str, "%.0f%% A   /   %.0f%% B", 100 - roundf(s->mix * 100), roundf(s->mix * 100));
   else
      snprintf(str, sizeof str, "FREE EDIT");
   text(ui, right, y, FW_UI_MONO, 16, gold, str, 1);
   for (int i = 0; i < 2; i++)
   {
      uint32_t accent = i ? coral : mint;
      Rect r = l->load[i];
      int known = landmark(s->ends[i]);
      bool hot = s->hover == LOAD + i;
      if (hot)
         fw_ui_rounded_rect(ui, r, 4, rule);
      float x = i ? r.x + r.w - 31 : r.x;
      fw_ui_rounded_rect(ui, (Rect){x, r.y + 2, 31, 30}, 4, accent);
      text(ui, x + 15.5f, r.y + 17, FW_UI_HEADING, 18, ink, i ? "B" : "A", .5f);
      text(
          ui, i ? x - 10 : x + 41, r.y + 17, FW_UI_HEADING, 18, paper, known < 0 ? "Custom" : landmarks[known].name, i);
      r = l->save[i];
      fw_ui_rounded_rect(ui, r, 4, s->hover == SAVE + i ? accent : rule);
      text(
          ui,
          r.x + r.w * .5f,
          r.y + r.h * .5f,
          FW_UI_HEADING,
          14,
          s->hover == SAVE + i ? ink : paper,
          i ? "Set B" : "Set A",
          .5f);
   }
   Rect r = l->play;
   fw_ui_rounded_rect(ui, r, 5, s->hover == PLAY ? paper : gold);
   if (s->playing)
   {
      for (int i = 0; i < 2; i++)
         fw_ui_rect(ui, (Rect){r.x + 23 + 6 * i, r.y + 12, 4, 15}, ink);
   }
   else
      fw_ui_icon(ui, FW_UI_ICON_PLAY, r.x + 19, r.y + 9, 21, ink);
   text(ui, r.x + 74, r.y + 19, FW_UI_HEADING, 16, ink, s->playing ? "Pause" : "Play", .5f);
   float cy = l->bar.y + 18;
   for (int i = 0; i < 100; i++)
   {
      float t = i / 99.f;
      uint32_t col = ((uint32_t)(102 + 153 * t) << 24u) | ((uint32_t)(224 - 93 * t) << 16u) |
                     ((uint32_t)(208 - 102 * t) << 8u) | 255u;
      fw_ui_rect(ui, (Rect){l->bar.x + i * l->bar.w / 100, cy - 3, l->bar.w / 100 + 1, 6}, s->linked ? col : rule);
   }
   for (int i = 0; i <= 10; i++)
      fw_ui_rect(ui, (Rect){l->bar.x + l->bar.w * i * .1f - 1, cy + 8, 2, i % 5 ? 4 : 8}, muted);
   if (s->linked || s->hover == BAR)
   {
      Point thumb = {l->bar.x + l->bar.w * s->mix, cy};
      disc(ui, thumb, 14, ink);
      disc(ui, thumb, 11, s->hover == BAR ? gold : paper);
      disc(ui, thumb, 4, ink);
   }
}

static void display_name(char *dst, const char *id)
{
   for (; *id; id++)
      *dst++ = *id == '_' ? ' ' : toupper((unsigned char)*id);
   *dst = 0;
}

void forge_panel(Forge *s, fw_alloc_t *frame, const Layout *l)
{
   fw_ui_canvas_t *ui = &s->ui;
   fw_ui_begin_workspace(ui, frame);
   ui->width = l->w;
   ui->height = l->h;
   ui->scale = l->scale;
   left_panel(s, l);
   mix_panel(s, l);
   wk_result_t build;
   if (!wk_resolve(&s->gun, &build))
      return;
   char name[64];
   display_name(name, wk_form(&build));
   float left = PANEL + 36, right = l->w - 36;
   bool astral = s->mode == ASTRAL;
   text(ui, left, 36, FW_UI_HEADING, 14, astral ? 0xffc2a8ff : 0x803329ff, "LIVE BUILD", 0);
   text(ui, left, 76, FW_UI_HEADING, 42, astral ? paper : ink, name, 0);
   Rect r = l->style;
   fw_ui_rounded_rect(ui, r, 4, s->hover == STYLE ? rule : ink);
   fw_ui_icon(ui, FW_UI_ICON_LAYERS, r.x + 10, r.y + 8, 20, gold);
   const char *style = styles[s->mode];
   bool wide = fw_ui_text_width(FW_UI_HEADING, 15, 0, style) > 69;
   text(ui, r.x + (wide ? 34 : 38), r.y + 18, FW_UI_HEADING, wide ? 13 : 15, paper, style, 0);
   fw_ui_icon(ui, FW_UI_ICON_RIGHT, r.x + 108, r.y + 10, 16, paper);
   float bottom = l->h - FOOT;
   if (astral)
      fw_ui_rounded_rect(ui, (Rect){(left + right) * .5f - 264, bottom - 126, 528, 30}, 4, 0x22172baf);
   text(
       ui,
       (left + right) * .5f,
       bottom - 111,
       FW_UI_MONO,
       14,
       astral ? paper : 0x423537ff,
       "DRAG  Orbit     WHEEL  Zoom     SPACE  Fire     H  Hide UI",
       .5f);
   fw_ui_rect(ui, (Rect){PANEL, bottom - 84, l->w - PANEL, 84}, 0xfff7e7ef);
   fw_ui_rect(ui, (Rect){PANEL, bottom - 84, l->w - PANEL, 2}, ink);
   const char *titles[] = {"DAMAGE", "FIRE RATE", "CAPACITY", "SPREAD"};
   const char *stats[] = {"damage", "use_ticks", "rounds", "spread"};
   const char *formats[] = {"%.1f", "%.1f /s", "%.0f rds", "%.2f deg"};
   for (int i = 0; i < 4; i++)
   {
      float x = PANEL + (i + .5f) * (l->w - PANEL) / 4;
      char str[36];
      float value;
      if (!wk_stat(&build, stats[i], &value))
         continue;
      if (i == 1)
         value = FW_TICK_RATE / value;
      snprintf(str, sizeof str, formats[i], value);
      text(ui, x, bottom - 60, FW_UI_HEADING, 13, 0x604733ff, titles[i], .5f);
      text(ui, x, bottom - 30, FW_UI_HEADING, 23, ink, str, .5f);
      if (i > 0)
         fw_ui_rect(ui, (Rect){PANEL + i * (l->w - PANEL) / 4, bottom - 64, 1, 44}, 0x261a2a44);
   }
}
