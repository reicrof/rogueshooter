#include "station.h"
#include <string.h>

// The normal Relay pause action still owns capture, simulation and restart.
// Pages and pointer focus live in the host so visiting the shed is reversible.
typedef enum
{
   PLAY,
   ROUTE,
   NEW_RUN,
   DEV,
   HELP,
   LEAVE,
   GO_BACK,
   EXIT_GAME,
   SLIDE,
   DEFAULTS,
   CANCEL,
   APPLY
} Command;
typedef struct
{
   fw_ui_rect_t panel, boxes[6];
   Command action[6];
   int count;
} Layout;
static const uint32_t ink = 0x221e2cff, cream = 0xffefd8ff, amber = 0xffbd72ff, mint = 0x90dfccff, pale = 0xd8cbd5ff;

static bool title(const Station *s)
{
   return s->menu.title && !s->lab.active;
}

bool menu_title(fw_game_t *g)
{
   if (!station_module().init(g))
      return false;
   Station *s = g->state;
   s->menu.title = s->shift.relay.menu = true;
   menu_home(&s->menu);
   fw_game_set_paused(g, true);
   return fw_window_capture(g->window, false);
}

static void page(GameMenu *m, MenuPage next, int focus)
{
   m->page = next;
   m->nav = (fw_ui_nav_t){.pressed = -1, .focus = focus};
   memset(m->buttons, 0, sizeof m->buttons);
}

void menu_home(GameMenu *m)
{
   page(m, HOME, 0);
   m->reveal = (fw_ui_tween_t){0};
}

static Layout layout(const Station *s, const fw_ui_canvas_t *ui)
{
   Layout l = {0};
   MenuPage p = s->menu.page;
   if (p == DEVELOPER)
   {
      float x = 26, y = roundf((ui->height - 502) / 2);
      l.panel = (fw_ui_rect_t){x, y, 402, 502};
      for (int i = 0; i < GRAIN_COUNT; i++)
      {
         l.boxes[i] = (fw_ui_rect_t){x + 27, y + 194 + 70 * i, 348, 28};
         l.action[l.count++] = SLIDE;
      }
      for (int i = 0; i < 3; i++)
      {
         l.boxes[l.count] = (fw_ui_rect_t){x + 24 + i * 120, y + 407, 114, 44};
         l.action[l.count++] = (Command[]){DEFAULTS, CANCEL, APPLY}[i];
      }
      return l;
   }
   if (p == HOME)
   {
      l.action[l.count++] = PLAY;
      if (!s->lab.active)
         l.action[l.count++] = ROUTE;
      if (!title(s))
         l.action[l.count++] = NEW_RUN;
      l.action[l.count++] = DEV;
      l.action[l.count++] = HELP;
      l.action[l.count++] = LEAVE;
   }
   else
   {
      l.action[l.count++] = GO_BACK;
      if (p == QUIT_PROMPT)
         l.action[l.count++] = EXIT_GAME;
   }
   float top = p == CONTROLS ? 437 : p == QUIT_PROMPT ? 185 : 128;
   float h = top + l.count * 55 + 44;
   float x = roundf((ui->width - 450) / 2), y = roundf((ui->height - h) / 2);
   l.panel = (fw_ui_rect_t){x, y, 450, h};
   for (int i = 0; i < l.count; i++)
      l.boxes[i] = (fw_ui_rect_t){x + 22, y + top + 55 * i, 406, 47};
   return l;
}

static void return_home(Station *s, const fw_ui_canvas_t *ui, bool apply)
{
   GameMenu *m = &s->menu;
   if (m->page == DEVELOPER && !apply)
      s->shift.grain = m->before;
   Command from = m->page == DEVELOPER ? DEV : m->page == CONTROLS ? HELP : LEAVE;
   page(m, HOME, 0);
   Layout home = layout(s, ui);
   for (int i = 0; i < home.count; i++)
      if (home.action[i] == from)
         m->nav.focus = i;
}

bool menu_event(fw_game_t *g, fw_game_event_t *ev)
{
   Station *s = g->state;
   GameMenu *m = &s->menu;
   fw_ui_nav_t *nav = &m->nav;
   if (ev->type == FW_GAME_CLOSE)
      return false;
   if (ev->type == FW_GAME_FOCUS_LOST)
   {
      nav->pressed = -1;
      return true;
   }
   fw_viewport_t vp = fw_game_viewport(g);
   fw_ui_canvas_t ui;
   fw_ui_viewport(&ui, vp.width, vp.height);
   Layout l = layout(s, &ui);
   Command cmd = l.action[nav->focus];
   int step = 0;
   if (ev->type == FW_GAME_KEY_DOWN)
   {
      nav->pressed = -1;
      if (ev->key == TEST_KEY && !ev->repeat)
      {
         if (m->page != HOME)
            return_home(s, &ui, false);
         menu_home(m);
         return false;
      }
      if (ev->key == FW_KEY_TAB || ev->key == FW_KEY_UP || ev->key == FW_KEY_DOWN)
      {
         bool prev = ev->key == FW_KEY_UP || (ev->shift && ev->key == FW_KEY_TAB);
         fw_ui_focus_step(nav, l.count, prev ? -1 : 1);
         return true;
      }
      if (ev->action == PAUSE || ev->key == FW_KEY_ESCAPE)
      {
         if (ev->repeat)
            return true;
         if (m->page != HOME)
            cmd = GO_BACK;
         else if (title(s))
            cmd = LEAVE;
         else
            cmd = PLAY;
      }
      else if (ev->action == POWER || ev->action == CYCLE || ev->key == FW_KEY_LEFT || ev->key == FW_KEY_RIGHT)
      {
         step = ev->action == POWER || ev->key == FW_KEY_LEFT ? -1 : 1;
         if (m->page == HOME && !s->lab.active)
            cmd = ROUTE;
         else if (cmd != SLIDE)
         {
            fw_ui_focus_step(nav, l.count, step);
            return true;
         }
      }
      else if (ev->repeat)
         return true;
      else if (ev->action == RESTART && m->page == HOME)
         cmd = NEW_RUN;
      else if (ev->key == FW_KEY_BACKSPACE && m->page == DEVELOPER)
         cmd = DEFAULTS;
      else if (ev->key != FW_KEY_RETURN && ev->key != FW_KEY_KP_ENTER && ev->key != FW_KEY_SPACE)
         return true;
   }
   else
   {
      bool down = ev->type == FW_GAME_POINTER_DOWN && ev->button == 1;
      bool up = ev->type == FW_GAME_POINTER_UP && ev->button == 1;
      if (!down && !up && ev->type != FW_GAME_POINTER_MOVE)
         return true;
      float x = ev->x / ui.scale;
      int hit = fw_ui_hit(l.boxes, l.count, x, ev->y / ui.scale);
      if (down)
         fw_ui_pointer_down(nav, hit);
      if (nav->pressed >= 0 && l.action[nav->pressed] == SLIDE)
         grain_drag(&s->shift.grain, nav->pressed, l.boxes[nav->pressed], x);
      if (!down && !up && nav->pressed < 0 && hit >= 0)
         nav->focus = hit;
      if (!up || !fw_ui_pointer_up(nav, hit))
         return true;
      cmd = l.action[hit];
      if (cmd == ROUTE)
         step = x < l.boxes[hit].x + (l.boxes[hit].w + 111) / 2 ? -1 : 1;
   }
   switch (cmd)
   {
      case PLAY:
      case NEW_RUN:
      {
         bool fresh = cmd == NEW_RUN || (title(s) && s->selection != s->shift.scenery.district);
         if (!s->lab.active)
            m->title = false;
         *ev = (fw_game_event_t){.type = FW_GAME_KEY_DOWN, .action = fresh ? RESTART : PAUSE};
         return false;
      }
      case ROUTE:
         s->selection = (s->selection + (step < 0 ? DISTRICTS - 1 : 1)) % DISTRICTS;
         break;
      case DEV:
         m->before = s->shift.grain;
         page(m, DEVELOPER, 0);
         break;
      case HELP:
         page(m, CONTROLS, 0);
         break;
      case LEAVE:
         page(m, QUIT_PROMPT, 0);
         break;
      case EXIT_GAME:
         fw_game_exit(g, 0);
         break;
      case GO_BACK:
      case CANCEL:
      case APPLY:
         return_home(s, &ui, cmd == APPLY);
         break;
      case SLIDE:
         if (step)
            grain_step(&s->shift.grain, nav->focus, step * (ev->shift ? 10 : 1));
         break;
      case DEFAULTS:
         s->shift.grain = grain_defaults;
         break;
   }
   return true;
}

// Screen-printed station skyline, drawn at canvas resolution.
static void header(fw_ui_canvas_t *ui, fw_ui_rect_t p, const char *label)
{
   float x = p.x + p.w, y = p.y;
   fw_ui_rect(ui, (fw_ui_rect_t){p.x, y, p.w, 108}, amber);
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){x - 102, y + 13, 66, 66}, 33, cream);
   for (int i = 0; i < 7; i++)
   {
      float h = (float[]){12, 25, 18, 38, 19, 36, 22}[i];
      fw_ui_rect(ui, (fw_ui_rect_t){x - 147 + i * 21, y + 108 - h, 21, h}, 0xb8604aff);
   }
   for (int i = 0; i < 2; i++)
   {
      float a = x - 56 + 16 * i, top = y + 25 + 13 * i;
      fw_ui_rect(ui, (fw_ui_rect_t){a, top, 8, y + 90 - top}, ink);
      fw_ui_rect(ui, (fw_ui_rect_t){a - 2, top, 12, 4}, ink);
      fw_ui_rect(ui, (fw_ui_rect_t){a, top + 8, 8, 4}, amber);
   }
   fw_ui_rect(ui, (fw_ui_rect_t){x - 72, y + 64, 55, 44}, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){x - 77, y + 62, 64, 5}, ink);
   for (int i = 0; i < 6; i++)
      fw_ui_rect(ui, (fw_ui_rect_t){x - 67 + i * 8, y + 71, 4, 8}, i == 4 ? amber : cream);
   fw_ui_rect(ui, (fw_ui_rect_t){x - 122, y + 88, 122, 20}, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){x - 120, y + 46, 4, 50}, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){x - 129, y + 49, 22, 3}, ink);
   for (int i = 0; i < 2; i++)
   {
      fw_ui_line(ui, x - 197, y + 86 + i * 4, x - 157, y + 77 + i * 4, 1.5f, ink);
      fw_ui_line(ui, x - 157, y + 77 + i * 4, x - 118, y + 50 + i * 4, 1.5f, ink);
      fw_ui_line(ui, x - 118, y + 50 + i * 4, x - 74, y + 61 + i * 4, 1.5f, ink);
   }
   fw_ui_rect(ui, (fw_ui_rect_t){p.x, y + 99, p.w, 9}, ink);
   for (int i = 0; i < 3; i++)
      fw_ui_line(ui, p.x + 25 + i * 7, y + 30, p.x + 30 + i * 7, y + 19, 4, ink);
   fw_ui_text(ui, p.x + 55, y + 15, FW_UI_MONO, 15, 2, ink, "ROGUE SHOOTER");
   fw_ui_text(ui, p.x + 21, y + 37, FW_UI_HEADING, 35, 0, ink, label);
}

static void button(Station *s, fw_ui_canvas_t *ui, const Layout *l, int i)
{
   GameMenu *m = &s->menu;
   bool focus = m->nav.focus == i, pressed = m->nav.pressed == i;
   Command cmd = l->action[i];
   bool small = m->page == DEVELOPER;
   fw_ui_rect_t box = l->boxes[i];
   uint32_t bg = pressed ? cream : focus ? amber : cmd == APPLY ? mint : 0x383344ff;
   uint32_t fg = pressed || focus || cmd == APPLY ? ink : cream;
   fw_ui_rounded_rect(ui, box, 4, bg);
   fw_ui_rect_t b = fw_ui_button_content(ui, &m->buttons[i], box, focus, pressed);
   const char *name = NULL;
   fw_ui_icon_t icon = FW_UI_ICON_PLAY;
   switch (cmd)
   {
      case PLAY:
         name = title(s) ? "Start run" : "Resume";
         break;
      case ROUTE:
         fw_ui_label(ui, (fw_ui_rect_t){b.x + 16, b.y, 104, b.h}, FW_UI_MONO, 15, fg, "DISTRICT");
         for (int side = 0; side < 2; side++)
         {
            float a = b.x + (side ? b.w - 17 : 128), d = side ? -6 : 6, cy = b.y + b.h * .5f;
            fw_ui_line(ui, a, cy, a + d, cy - 6, 2, fg);
            fw_ui_line(ui, a, cy, a + d, cy + 6, 2, fg);
         }
         name = destinations[s->selection].name;
         b.x += 111;
         b.w -= 111;
         break;
      case NEW_RUN:
         name = s->selection == s->shift.scenery.district ? "Restart" : "Start selected district";
         icon = FW_UI_ICON_RELOAD;
         break;
      case DEV:
         name = "Developer";
         icon = FW_UI_ICON_SETTINGS;
         break;
      case HELP:
         name = "Controls";
         icon = FW_UI_ICON_GRID;
         break;
      case LEAVE:
         name = "Quit game";
         icon = FW_UI_ICON_EXIT;
         break;
      case GO_BACK:
         name = "Back";
         icon = FW_UI_ICON_UNDO;
         break;
      case EXIT_GAME:
         name = "Quit to desktop";
         icon = FW_UI_ICON_EXIT;
         break;
      case DEFAULTS:
         name = "Reset";
         break;
      case CANCEL:
         name = "Cancel";
         break;
      case APPLY:
         name = "Apply";
         break;
      case SLIDE:
         return;
   }
   if (small || cmd == ROUTE)
   {
      float size = small ? 17 : 18;
      b.x += roundf((b.w - fw_ui_text_width(FW_UI_HEADING, size, 0, name)) / 2);
      fw_ui_label(ui, b, FW_UI_HEADING, size, fg, name);
      return;
   }
   fw_ui_icon(ui, icon, b.x + 15, b.y + 13, 21, focus || pressed ? ink : mint);
   fw_ui_label(ui, (fw_ui_rect_t){b.x + 51, b.y, b.w - 110, b.h}, FW_UI_HEADING, 19, fg, name);
   if (cmd == DEV || cmd == HELP)
      fw_ui_icon(ui, FW_UI_ICON_RIGHT, b.x + b.w - 34, b.y + 14, 18, fg);
   if (cmd == NEW_RUN)
      fw_ui_label(ui, (fw_ui_rect_t){b.x + b.w - 32, b.y, 22, b.h}, FW_UI_MONO, 16, fg, "R");
}

void menu_draw(fw_game_t *g, fw_frame_overlay_t *out)
{
   Station *s = g->state;
   GameMenu *m = &s->menu;
   fw_ui_canvas_t *ui = &s->shift.relay.hud;
   ui->count = 0;
   ui->theme.motion =
       (fw_ui_motion_t){.open_ms = 170, .focus_ms = 85, .press_ms = 45, .focus_shift = 3, .press_depth = 2};
   ui->theme.ridges = true;
   ui->theme.grip = ink;
   float progress = fw_ui_menu_progress(ui, &m->reveal, true);
   Layout l = layout(s, ui);
   fw_ui_rect_t p = l.panel;
   float x = p.x + 24, y = p.y;
   // Keep the live preview pixel-for-pixel identical to gameplay.
   if (m->page != DEVELOPER && progress > 0)
   {
      fw_post_chain_t blur = backdrop_update(&m->backdrop, g->frame, progress);
      unsigned total = out->post.count + blur.count;
      fw_post_pass_t *passes = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, total);
      memcpy(passes, out->post.passes, out->post.count * sizeof *passes);
      memcpy(passes + out->post.count, blur.passes, blur.count * sizeof *passes);
      out->post = (fw_post_chain_t){passes, total};
   }
   fw_ui_rect(ui, (fw_ui_rect_t){p.x + 6, y + 8, p.w, p.h}, 0x120d1e83);
   fw_ui_rect(ui, p, ink);
   const char *head = m->page == DEVELOPER     ? "DEVELOPER"
                      : m->page == CONTROLS    ? "CONTROLS"
                      : m->page == QUIT_PROMPT ? "QUIT GAME?"
                      : title(s)               ? "ROGUE SHOOTER"
                                               : "PAUSED";
   header(ui, p, head);
   const char *footer = s->lab.active ? "F1   Return to run" : "F1   Test shed";
   if (m->page == DEVELOPER)
   {
      fw_ui_text(ui, x, y + 122, FW_UI_HEADING, 19, 1, cream, "PRINT GRAIN");
      fw_ui_text(ui, x + 232, y + 126, FW_UI_MONO, 14, 0, mint, "LIVE PREVIEW");
      for (int i = 0; i < GRAIN_COUNT; i++)
      {
         fw_ui_rect_t r = l.boxes[i];
         if (i == m->nav.focus)
            fw_ui_rounded_rect(ui, (fw_ui_rect_t){r.x - 11, r.y - 28, r.w + 22, 65}, 5, 0x383344ff);
         for (int j = 0; j <= 10; j++)
            fw_ui_rect(ui, (fw_ui_rect_t){r.x + 7 + j * (r.w - 14) / 10, r.y + 23, 1, 4}, 0xb5a2baff);
      }
      grain_draw(ui, s->shift.grain, m->nav.focus, l.boxes);
      fw_ui_text(ui, x, y + 373, FW_UI_BODY, 14, 0, pale, "Depth falloff sets where the grain finishes fading.");
      footer = "Drag or use arrows     Shift for 10x     Esc cancels";
   }
   else if (m->page == CONTROLS)
   {
      static const char *const keys[][2] = {
          {"WASD / Mouse", "Move and look"},
          {"Space", "Jump"},
          {"Left click", "Fire or strike"},
          {"1 - 9", "Select weapon"},
          {"R", "Reload / evolve"},
          {"T / Y", "Choose / fit upgrade"},
          {"E", "Use station or phone"},
          {"F1 / G", "Test shed / grain controls in shed"},
          {"B", "Show fragment colliders"}};
      for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
      {
         fw_ui_text(ui, x, y + 122 + 34 * i, FW_UI_MONO, 16, 0, mint, keys[i][0]);
         fw_ui_text(ui, x + 142, y + 122 + 34 * i, FW_UI_BODY, 16, 0, cream, keys[i][1]);
      }
      footer = "I   Inspect slots 5 and 9       Esc   Back";
   }
   else if (m->page == QUIT_PROMPT)
   {
      fw_ui_text(
          ui, x, y + 131, FW_UI_BODY, 18, 0, cream, title(s) ? "Leave Rogue Shooter?" : "Your current run will end.");
      footer = "Esc   Back";
   }
   else
      fw_ui_text(ui, p.x + p.w - 193, y + p.h - 34, FW_UI_BODY, 15, 0, pale, "Arrows / Enter   Select");
   for (int i = 0; i < l.count; i++)
      if (l.action[i] != SLIDE)
         button(s, ui, &l, i);
   fw_ui_text(ui, x, y + p.h - 34, FW_UI_BODY, 15, 0, pale, footer);
   fw_ui_unroll(ui, 0, p, progress);
}
