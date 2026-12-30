#include "station.h"
#include <stdio.h>
#include <string.h>

enum
{
   ENEMY = 0,
   MAP,
   GUN,
   UPGRADE,
   ITEM,
   BEHAVIOR,
   ROWS
};
enum
{
   PACK,
   BRIAR,
   RIPSAW,
   HOARFROST,
   NIGHTBLOOM,
   INSPECTOR,
   EMPTY,
   FLIER,
   FLIGHT
};
static const char *const labels[] = {"Enemy", "Map", "Weapon", "Upgrade", "Item", "Minion AI"};
static const char *const opponents[] = {
    "Mixed pack",
    "Briar",
    "Ripsaw",
    "Hoarfrost",
    "Nightbloom",
    "Inspector",
    "Empty lane",
    "Ragwing",
    "Ragwing flight"};
static const char *const maps[] =
    {"Test shed", "Platform 12", "Turbine Hall", "Freight Quay", "Saltworks", "Kiln Row", "Night Mail"};
static const char *const mods[] =
    {"+1 rank", "-1 rank", "All ranks 5", "Reset ranks", "Overcharge", "Quick cycle", "Stock core"};
static const char *const fittings[] =
    {"Fit / next frame", "Remove / previous", "Max Osprey", "Reset Wren", "Overcharge", "Quick cycle", "Stock core"};
static const char *const frontier_fittings[] = {
    "Fit / next frame",
    "Remove / previous",
    "Max Outrider",
    "Reset Pilgrim",
    "Overcharge",
    "Quick cycle",
    "Stock core"};
static const char *const items[] = {"Ticket +1", "Suit -40", "Repair +40", "Full ammo", "Night Call"};
static const char *const modes[] = {"Watch", "Chase"};
static const char *const *const choices[] = {opponents, maps, weapon_names, mods, items, modes};
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
enum
{
   STATION_ROOMS = 3
};
_Static_assert(COUNT(maps) == STATION_ROOMS + DISTRICTS, "add each district after the station rooms");
static const unsigned counts[] = {COUNT(opponents), COUNT(maps), SLOTS, COUNT(mods), COUNT(items), COUNT(modes)};
_Static_assert(ROWS == COUNT(((Workshop *)0)->choice), "add a selector per workshop row");

// Store gameplay values only. Reacquire every room, actor and registry handle
// from the fresh map on return. Short-lived physics debris is discarded.
static void remember(fw_game_t *g)
{
   fw_game_drain_entities(g);
   Station *s = g->state;
   RelayEncounter *e = s->shift.relay.encounter;
   ReturnPoint *p = &s->lab.saved;
   p->district = s->shift.scenery.district;
   p->run = e->run;
   p->room = e->run.room - e->level.rooms;
   p->run.room = NULL;
   p->run.player = (fw_entity_id_t){0};
   p->run.group = (fw_entity_group_id_t){0};
   p->run.pending_shot = p->run.jump = false;
   p->run.shot_target = (fw_entity_id_t){0};
   p->position = fw_entity_position(g->entities, e->run.player);
   p->velocity = fw_entity_velocity(g->entities, e->run.player);
   p->tickets = s->shift.tickets;
   p->phone = s->shift.phone;
   p->paused = fw_game_paused(g);
   p->menu = s->shift.relay.menu;
   p->colliders = s->show_colliders;
   p->quiet_use = s->shift.quiet_use;
   p->kit = s->arsenal.kit;
   p->cargo_count = s->habitat->freight.count;
   freight_save(&s->habitat->freight, g, p->cargo);
   p->rooms = e->level.room_count;
   p->wardens = e->level.warden_count;
   for (unsigned i = 0; i < p->rooms; i++)
   {
      RelayRoom *r = e->level.rooms + i;
      p->doors[i].visited = r->visited;
      p->doors[i].gate = fw_entity_lookup(g->entities, r->gate_id).object != NULL;
      p->doors[i].reward = fw_entity_lookup(g->entities, r->reward_id).object != NULL;
   }
   for (unsigned i = 0; i < p->wardens; i++)
   {
      Warden *w = e->level.wardens + i;
      p->guards[i].health = w->health;
      if (!w->health)
         continue;
      p->guards[i].at = fw_entity_position(g->entities, w->id);
      p->guards[i].velocity = fw_entity_velocity(g->entities, w->id);
      p->guards[i].flash = w->flash_until;
   }
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      p->pack[i] = s->habitat->animals[i];
      p->pack[i].room = NULL;
      p->pack[i].id = (fw_entity_id_t){0};
   }
}

static void retire(fw_game_t *g, Minion *b)
{
   fw_entity_request_destroy(g->entities, b->id);
   b->released = true;
   Habitat *h = ((Station *)g->state)->habitat;
   FragmentBurst *effect = &h->effects[b - h->animals];
   fw_debris_remove(h->physics, effect->id);
   *effect = (FragmentBurst){0};
}

static void restore(fw_game_t *g)
{
   Station *s = g->state;
   RelayEncounter *e = s->shift.relay.encounter;
   ReturnPoint *p = &s->lab.saved;
   s->lab.active = false;
   s->lab.tuning = false;
   s->pacified = false;
   s->shift.notice = NULL;
   if (p->rooms != e->level.room_count || p->wardens != e->level.warden_count)
   {
      // Development hot reload can replace the authored enemy layout.
      arsenal_reset(&s->arsenal);
      s->shift.tickets = 0;
      s->shift.phone = IDLE_PHONE;
      s->shift.notice = "Level changed   /   New run";
      s->shift.notice_until = 180;
      return;
   }
   p->run.group = e->run.group;
   p->run.player = e->run.player;
   p->run.time.session_ticks = e->run.time.session_ticks;
   e->run = p->run;
   e->run.room = e->level.rooms + p->room;
   s->arsenal.kit = p->kit;
   s->show_colliders = p->colliders;
   s->shift.quiet_use = p->quiet_use;
   s->shift.tickets = p->tickets;
   s->shift.phone = p->phone;
   s->shift.relay.menu = p->menu;
   fw_entity_teleport(g->entities, e->run.player, p->position, &p->velocity);
   for (unsigned i = 0; i < p->rooms; i++)
   {
      RelayRoom *r = e->level.rooms + i;
      r->visited = p->doors[i].visited;
      if (r->gate_id.value && !p->doors[i].gate)
         fw_entity_request_destroy(g->entities, r->gate_id);
      if (r->reward_id.value && !p->doors[i].reward)
         fw_entity_request_destroy(g->entities, r->reward_id);
   }
   for (unsigned i = 0; i < p->wardens; i++)
   {
      Warden *w = e->level.wardens + i;
      if (!p->guards[i].health)
      {
         relay_defeat(e, w);
         continue;
      }
      fw_entity_teleport(g->entities, w->id, p->guards[i].at, &p->guards[i].velocity);
      w->health = p->guards[i].health;
      w->flash_until = p->guards[i].flash;
   }
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      Minion *b = s->habitat->animals + i;
      if (p->pack[i].struck || p->pack[i].released)
      {
         retire(g, b);
         continue;
      }
      fw_entity_id_t id = b->id;
      const RelayRoom *room = b->room;
      *b = p->pack[i];
      b->id = id;
      b->room = room;
   }
   fw_game_drain_entities(g);
   fw_game_set_paused(g, p->paused);
   fw_window_capture(g->window, !p->paused);
}

void workshop_setup(fw_game_t *g)
{
   Station *s = g->state;
   RelayEncounter *e = s->shift.relay.encounter;
   unsigned pick = s->lab.formation;
   if (pick != INSPECTOR && e->level.warden_count)
      relay_defeat(e, e->level.wardens);
   const fw_vec3_t positions[MINION_TYPES] = {
       {-.76f, .01f, .86f}, {1.23f, .01f, -.42f}, {-3, .01f, -2.29f}, {2.03f, .01f, -4.68f}, {.72f, 1.67f, -2.24f}};
   const fw_vec3_t flight[] = {{0, 1.35f, 1.65f}, {-1.62f, 1.86f, -.83f}, {1.86f, 1.52f, -2.72f}};
   unsigned count = pick == PACK                         ? MINION_TYPES
                    : pick == FLIGHT                     ? COUNT(flight)
                    : pick == INSPECTOR || pick == EMPTY ? 0
                                                         : 1;
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      Minion *b = s->habitat->animals + i;
      if (i >= count)
      {
         retire(g, b);
         continue;
      }
      b->breed = pick == PACK ? i : pick >= FLIER ? RAGWING : pick - 1;
      b->feet = b->previous = pick == PACK ? positions[i] : pick >= FLIER ? flight[i] : fw_vec3(0, .01f, 1.65f);
      b->room = e->level.start;
      b->previous_yaw = b->yaw = atan2f(-b->feet.x, 5.95f - b->feet.z);
      b->ready = 20 + i * (b->breed == RAGWING ? 24 : 5);
   }
}

// Start an independent test run, preserving the selected weapons and ranks
// across test destinations but clearing all in-flight action clocks.
static bool visit(fw_game_t *g, unsigned map)
{
   Station *s = g->state;
   Workshop *lab = &s->lab;
   Loadout old = s->arsenal.kit;
   District district = map > STATION_ROOMS ? map - STATION_ROOMS : SECOND_SHIFT;
   bool resident = lab->active && (lab->map == 0) == (map == 0) && s->shift.scenery.district == district;
   if (!(resident ? fw_game_restart_map(g) : fw_game_load_map(g, map ? destinations[district].path : SHED_MAP)))
   {
      lab->notice = "Map load failed";
      return false;
   }
   lab->map = map;
   lab->rings = lab->bulls = 0;
   lab->distance = 0;
   lab->active = true;
   lab->choice[MAP] = map;
   lab->notice = maps[map];
   s->pacified = !lab->choice[BEHAVIOR];
   s->shift.tickets = 4;
   s->shift.notice = NULL;
   s->shift.phone = IDLE_PHONE;
   Loadout *k = &s->arsenal.kit;
   *k = (Loadout){
       .slot = old.slot,
       .courier = old.courier,
       .frontier = old.frontier,
       .salvage = old.salvage,
       .axis = old.axis,
       .core = old.core,
       .grounded = true};
   for (unsigned i = 0; i < SLOTS; i++)
   {
      if (!stepped(i))
         wk_equip(&k->weapons[i].gun, weapon_names[i], old.weapons[i].gun.levels);
      k->weapons[i].ammo = weapon_capacity(k, i);
   }
   RelayEncounter *e = s->shift.relay.encounter;
   e->run.upgrade = k->core;
   if (map > 1 && district == SECOND_SHIFT)
   {
      // Open prior gates without granting tickets or touching the saved run.
      for (unsigned i = 0; i < e->level.room_count; i++)
      {
         RelayRoom *room = e->level.rooms + i;
         if (!strcmp(room->name, maps[map]))
            e->run.room = room;
         else if (room == e->level.start || (map == 3 && room != e->level.exit))
         {
            if (room->gate_id.value)
               fw_entity_request_destroy(g->entities, room->gate_id);
            if (room->reward_id.value)
               fw_entity_request_destroy(g->entities, room->reward_id);
            room->visited = true;
            for (unsigned j = 0; j < e->level.warden_count; j++)
               if (e->level.wardens[j].room == room)
                  relay_defeat(e, e->level.wardens + j);
         }
      }
      e->run.room->visited = true;
      fw_vec3_t at = e->run.room->entry.center;
      at.y = .94f;
      fw_entity_teleport(g->entities, e->run.player, at, NULL);
   }
   fw_game_drain_entities(g);
   fw_window_capture(g->window, true);
   return true;
}

static void apply(fw_game_t *g)
{
   Station *s = g->state;
   Workshop *lab = &s->lab;
   Loadout *k = &s->arsenal.kit;
   RelayRun *r = &s->shift.relay.encounter->run;
   unsigned value = lab->choice[lab->row];
   lab->notice = choices[lab->row][value];
   switch (lab->row)
   {
      case ENEMY:
         lab->formation = value;
         if (visit(g, 0))
            lab->notice = opponents[value];
         return;
      case MAP:
         visit(g, value);
         return;
      case GUN:
         arsenal_select(k, value, r->time.game_ticks);
         if (k->slot != value)
            lab->notice = "Finish current action";
         return;
      case UPGRADE:
      {
         if (value >= 4)
         {
            r->upgrade = value == 4 ? OVERCHARGE : value == 5 ? QUICK_CYCLE : STOCK;
            // Test the perk separately from rank changes.
            k->core = r->upgrade;
            return;
         }
         if (stepped(k->slot))
         {
            WeaponBuild c = weapon_build(k, k->slot);
            if (value == 0 && frame_ready(k->slot, c))
            {
               c.stage++;
               c.fitted = 0;
            }
            else if (value == 0)
               c.fitted |= frame_next(k->slot, c, k->axis);
            else if (value == 1 && c.fitted)
            {
               unsigned remove = c.fitted & FITTING ? FITTING : c.fitted & LONG_BARREL ? LONG_BARREL : 0;
               if (remove)
                  c.fitted &= ~remove;
               else
                  c.fitted = cylinder_fittings(cylinder_rank(c) - 1);
            }
            else if (value == 1 && c.stage)
            {
               c.stage--;
               c.fitted = frame_max(k->slot, c.stage);
            }
            else if (value == 2)
            {
               c.stage = frame_count(k->slot) - 1;
               c.fitted = frame_max(k->slot, c.stage);
            }
            else if (value == 3)
            {
               c.stage = 0;
               c.fitted = 0;
            }
            if (!frame_set(k, c.stage, c.fitted))
               lab->notice = "Finish current action";
            else
               lab->notice = frame_spec(k->slot, c).name;
            return;
         }
         wk_state_t *gun = &k->weapons[k->slot].gun;
         wk_levels_t levels = gun->levels;
         if (value < 2)
         {
            int next = levels.rank[k->axis] + (value == 0 ? 1 : -1);
            if (next < 0 || next > WK_RANK)
            {
               lab->notice = "Rank limit";
               return;
            }
            levels.rank[k->axis] = next;
         }
         else
            for (unsigned i = 0; i < WK_INPUTS; i++)
               levels.rank[i] = value == 2 && wk_axis(gun->recipe, i) ? WK_RANK : 0;
         if (!arsenal_tune(k, levels, r->time.game_ticks))
            lab->notice = "Finish current action";
         return;
      }
      case ITEM:
         if (value == 0)
            ++s->shift.tickets;
         if (value == 1)
            r->health = r->health > 40 ? r->health - 40 : 1;
         if (value == 2)
            r->health = r->health > 60 ? 100 : r->health + 40;
         if (value == 3)
            for (unsigned i = 0; i < SLOTS; i++)
               k->weapons[i].ammo = weapon_capacity(k, i);
         if (value == 4)
            s->shift.phone = CALL_PLACED;
         return;
      case BEHAVIOR:
         s->pacified = !value;
         if (s->pacified)
            for (unsigned i = 0; i < ROOSTS; i++)
            {
               Minion *b = &s->habitat->animals[i];
               if (!b->struck && !b->released)
               {
                  b->previous = b->feet;
                  if (b->breed == RAGWING)
                  {
                     b->velocity = fw_vec3(0, 0, 0);
                     b->wing = b->previous_wing = (WingMotion){0};
                  }
                  b->previous_yaw = b->yaw;
                  b->from_behavior = b->behavior;
                  b->from_since = b->since;
                  b->behavior = WATCHING;
                  b->since = r->time.game_ticks;
               }
            }
         return;
   }
}

const GrainSlider sliders[GRAIN_COUNT] = {
    [GRAIN_SIZE] = {"Grain size", 40, 250},
    [GRAIN_INTENSITY] = {"Intensity", 0, 200},
    [GRAIN_FALLOFF] = {"Depth falloff", 3, 63}};

enum
{
   RESET_GRAIN = GRAIN_COUNT,
   CLOSE_GRAIN,
   GRAIN_WIDGETS
};

// Use the same canvas-space rectangles for drawing and hit testing.
static void grain_layout(const Workshop *lab, fw_ui_rect_t boxes[GRAIN_WIDGETS])
{
   float y = lab->map ? 122 : 20;
   for (int i = 0; i < GRAIN_COUNT; i++)
      boxes[i] = (fw_ui_rect_t){41, y + 78 + i * 64, 274, 28};
   boxes[RESET_GRAIN] = (fw_ui_rect_t){41, y + 271, 132, 34};
   boxes[CLOSE_GRAIN] = (fw_ui_rect_t){183, y + 271, 132, 34};
}

static void tune(fw_game_t *g, bool enabled)
{
   Station *s = g->state;
   if (!fw_window_capture(g->window, !enabled))
   {
      s->lab.notice = "Mouse capture failed";
      return;
   }
   s->lab.hidden = false;
   s->lab.tuning = enabled;
   s->lab.sliders.pressed = -1;
   s->shift.relay.encounter->run.pending_shot = false;
}

bool workshop_enter(fw_game_t *g, bool tuning)
{
   Station *s = g->state;
   s->lab = (Workshop){0};
   remember(g);
   s->lab.choice[GUN] = s->arsenal.kit.slot;
   if (!visit(g, 0))
      return false;
   if (tuning)
      tune(g, true);
   return !tuning || s->lab.tuning;
}

static void grain_event(fw_game_t *g, const fw_game_event_t *ev)
{
   Station *s = g->state;
   fw_ui_nav_t *nav = &s->lab.sliders;
   if (ev->type == FW_GAME_KEY_DOWN)
   {
      if (ev->key == FW_KEY_LEFT || ev->key == FW_KEY_RIGHT)
      {
         int i = nav->focus;
         int step = (ev->key == FW_KEY_RIGHT ? 1 : -1) * (ev->shift ? 10 : 1);
         grain_step(&s->shift.grain, i, step);
      }
      else if (ev->key == FW_KEY_UP || ev->key == FW_KEY_DOWN)
         fw_ui_focus_step(nav, GRAIN_COUNT, ev->key == FW_KEY_UP ? -1 : 1);
      else if (!ev->repeat && ev->key == FW_KEY_BACKSPACE)
         s->shift.grain = grain_defaults;
      else if (!ev->repeat && (ev->key == FW_KEY_ESCAPE || ev->key == FW_KEY_TAB || ev->key == FW_KEY_RETURN))
      {
         tune(g, false);
         s->lab.hidden = ev->key == FW_KEY_TAB;
      }
      return;
   }
   bool down = ev->type == FW_GAME_POINTER_DOWN && ev->button == 1;
   bool up = ev->type == FW_GAME_POINTER_UP && ev->button == 1;
   if (!down && !up && ev->type != FW_GAME_POINTER_MOVE)
      return;
   fw_ui_rect_t boxes[GRAIN_WIDGETS];
   grain_layout(&s->lab, boxes);
   fw_viewport_t viewport = fw_game_viewport(g);
   fw_ui_canvas_t ui;
   fw_ui_viewport(&ui, viewport.width, viewport.height);
   float x = ev->x / ui.scale;
   int hit = fw_ui_hit(boxes, GRAIN_WIDGETS, x, ev->y / ui.scale);
   if (down)
   {
      nav->pressed = hit;
      if (hit >= 0 && hit < GRAIN_COUNT)
         nav->focus = hit;
   }
   int i = nav->pressed;
   if (i >= 0 && i < GRAIN_COUNT)
      grain_drag(&s->shift.grain, i, boxes[i], x);
   if (up && fw_ui_pointer_up(nav, hit))
   {
      if (hit == RESET_GRAIN)
         s->shift.grain = grain_defaults;
      if (hit == CLOSE_GRAIN)
         tune(g, false);
   }
}

bool workshop_event(fw_game_t *g, const fw_game_event_t *ev)
{
   Station *s = g->state;
   Workshop *lab = &s->lab;
   bool pressed = ev->type == FW_GAME_KEY_DOWN && !ev->repeat;
   if (pressed && ev->key == TEST_KEY)
   {
      if (!lab->active)
      {
         if (!workshop_enter(g, false))
         {
            s->shift.notice = "Test shed unavailable";
            s->shift.notice_until = s->shift.relay.encounter->run.time.game_ticks + 180;
         }
      }
      else
      {
         lab->returning = true;
         if (fw_game_load_map(g, destinations[lab->saved.district].path))
            restore(g);
         else
            lab->notice = "Return failed   /   F1 to retry";
         lab->returning = false;
      }
      return true;
   }
   if (!lab->active || fw_game_paused(g))
      return false;
   if (pressed && ev->key == FW_KEY_G && ev->action < 0)
   {
      tune(g, !lab->tuning);
      return true;
   }
   if (lab->tuning)
   {
      if (ev->type == FW_GAME_FOCUS_LOST)
      {
         lab->sliders.pressed = -1;
         // The idle range can stay on screen while comparing settings
         // with another window. Keep Relay's auto-pause in live encounters.
         if (!lab->map && s->pacified && !s->shift.relay.encounter->run.room->living)
            return true;
         lab->tuning = false;
         return false;
      }
      grain_event(g, ev);
      return true;
   }
   if (!pressed)
      return false;
   if (ev->key == FW_KEY_TAB)
   {
      lab->hidden = !lab->hidden;
      return true;
   }
   if (ev->key >= FW_KEY_1 && ev->key <= FW_KEY_9 && ev->action < 0)
      lab->choice[GUN] = ev->key - FW_KEY_1;
   if (lab->hidden)
      return false;
   unsigned *choice = &lab->choice[lab->row];
   unsigned n = counts[lab->row];
   switch (ev->key)
   {
      case FW_KEY_UP:
         lab->row = (lab->row + ROWS - 1) % ROWS;
         break;
      case FW_KEY_DOWN:
         lab->row = (lab->row + 1) % ROWS;
         break;
      case FW_KEY_LEFT:
         *choice = (*choice + n - 1) % n;
         break;
      case FW_KEY_RIGHT:
         *choice = (*choice + 1) % n;
         break;
      case FW_KEY_RETURN:
      case FW_KEY_KP_ENTER:
         apply(g);
         break;
      default:
         return false;
   }
   return true;
}

bool workshop_score(fw_game_t *g, fw_vec3_t eye, fw_vec3_t dir)
{
   Station *s = g->state;
   Workshop *lab = &s->lab;
   if (!lab->active || lab->map || dir.z > -.001f)
      return false;
   // Match the three concentric targets in proving_room. The collision box
   // is behind their faces. Reject shots intercepted by a vault or prop.
   float t = (-12.60f - eye.z) / dir.z;
   if (t <= 0 || t > 65)
      return false;
   fw_vec3_t at = fw_add(eye, fw_scale(dir, t));
   float radius = hypotf(at.x - 3 * roundf(at.x / 3), at.y - 1.58f);
   if (fabsf(at.x) > 4.02f || radius > 1.02f || fw_physics_ray_fixed(s->shift.relay.encounter->world, eye, dir, t).body)
      return false;
   lab->distance = t;
   lab->rings++;
   lab->bulls += radius <= .31f;
   return true;
}

void grain_step(PrintGrain *grain, int i, int step)
{
   int v = (int)grain->value[i] + step;
   grain->value[i] = v < sliders[i].min ? sliders[i].min : v > sliders[i].max ? sliders[i].max : v;
}

void grain_drag(PrintGrain *grain, int i, fw_ui_rect_t box, float x)
{
   float t = fw_ui_slider_fraction(box, x);
   grain->value[i] = sliders[i].min + lroundf(t * (sliders[i].max - sliders[i].min));
}

void grain_draw(fw_ui_canvas_t *ui, PrintGrain grain, int focus, const fw_ui_rect_t boxes[])
{
   const uint32_t cream = 0xfbead4ff, amber = 0xffc273ff, mint = 0x8ee0ceff;
   ui->theme.track = 0x584e65ff;
   ui->theme.thumb = cream;
   for (int i = 0; i < GRAIN_COUNT; i++)
   {
      fw_ui_rect_t r = boxes[i];
      int value = grain.value[i];
      float fraction = (float)(value - sliders[i].min) / (sliders[i].max - sliders[i].min);
      char text[24];
      if (i == GRAIN_SIZE)
         snprintf(text, sizeof text, "%.2f px", value / 100.);
      else
         snprintf(text, sizeof text, i == GRAIN_INTENSITY ? "%d%%" : "%d m", value);
      ui->theme.accent = i == focus ? amber : mint;
      fw_ui_text(ui, r.x, r.y - 22, FW_UI_BODY, 17, 0, cream, sliders[i].label);
      fw_ui_text(
          ui,
          r.x + r.w - fw_ui_text_width(FW_UI_MONO, 16, 0, text),
          r.y - 22,
          FW_UI_MONO,
          16,
          0,
          ui->theme.accent,
          text);
      fw_ui_slider(ui, r, fraction);
   }
}

static void grain_overlay(Station *s)
{
   fw_ui_canvas_t *ui = &s->shift.relay.hud;
   const fw_ui_nav_t *nav = &s->lab.sliders;
   fw_ui_rect_t boxes[GRAIN_WIDGETS];
   grain_layout(&s->lab, boxes);
   const uint32_t ink = 0x231e30fb, cream = 0xfbead4ff, amber = 0xffc273ff, mint = 0x8ee0ceff;
   float y = boxes[0].y - 78;
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){22, y, 312, 349}, 6, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){22, y, 4, 349}, mint);
   fw_ui_text(ui, 42, y + 12, FW_UI_HEADING, 18, 1, amber, "PRINT GRAIN");
   fw_ui_text(ui, 190, y + 15, FW_UI_BODY, 14, 0, cream, "F1   Return to run");
   fw_ui_rect(ui, (fw_ui_rect_t){42, y + 43, 272, 1}, 0x55495eff);
   grain_draw(ui, s->shift.grain, nav->focus, boxes);
   fw_ui_text(ui, 42, y + 239, FW_UI_BODY, 14, 0, 0xcebed6ff, "The fade ends at this distance.");
   for (int i = RESET_GRAIN; i <= CLOSE_GRAIN; i++)
   {
      bool close = i == CLOSE_GRAIN;
      fw_ui_rect_t r = boxes[i];
      fw_ui_rounded_rect(ui, r, 4, nav->pressed == i ? amber : close ? mint : 0x493e56ff);
      const char *label = close ? "G    Done" : "Reset defaults";
      float pad = (r.w - fw_ui_text_width(FW_UI_HEADING, 15, 0, label)) * .5f;
      fw_ui_text(ui, r.x + pad, r.y + 7, FW_UI_HEADING, 15, 0, close || nav->pressed == i ? ink : cream, label);
   }
   fw_ui_text(ui, 42, y + 316, FW_UI_BODY, 14, 0, cream, "Drag or use arrows     Shift for 10x");
}

void workshop_overlay(fw_game_t *g)
{
   Station *s = g->state;
   Workshop *lab = &s->lab;
   fw_ui_canvas_t *ui = &s->shift.relay.hud;
   if (!lab->active)
   {
      if (!fw_game_paused(g))
         fw_ui_text(ui, ui->width - 148, 24, FW_UI_BODY, 15, 0, 0xffe9cfff, "F1   /   Test shed");
      return;
   }
   if (fw_game_paused(g))
   {
      fw_ui_text(ui, 24, 101, FW_UI_BODY, 17, 0, 0xffcd84ff, "F1    Return to run");
      return;
   }
   if (lab->tuning)
   {
      grain_overlay(s);
      return;
   }
   unsigned ink = 0x231e30fb, cream = 0xfbead4ff, amber = 0xffc273ff, mint = 0x8ee0ceff;
   float y = lab->map ? 122 : 20, x = 22;
   if (!lab->map && !lab->hidden)
   {
      char score[80];
      snprintf(score, sizeof score, "Hits  %u    Centre  %u    %.1f m", lab->rings, lab->bulls, lab->distance);
      fw_ui_rounded_rect(ui, (fw_ui_rect_t){ui->width - 279, 20, 257, 40}, 5, ink);
      fw_ui_text(ui, ui->width - 263, 28, FW_UI_BODY, 16, 0, mint, score);
   }
   if (lab->hidden)
   {
      fw_ui_rounded_rect(ui, (fw_ui_rect_t){22, y, 301, 34}, 4, ink);
      fw_ui_text(ui, 34, y + 7, FW_UI_HEADING, 15, 0, amber, "Tab   Controls      F1   Return to run");
      return;
   }
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){x, y, 301, 341}, 5, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){x, y, 4, 341}, mint);
   fw_ui_text(ui, x + 15, y + 9, FW_UI_HEADING, 19, 1, amber, "TEST SHED");
   fw_ui_text(ui, x + 151, y + 12, FW_UI_BODY, 15, 0, cream, "F1   Return to run");
   const Loadout *k = &s->arsenal.kit;
   for (unsigned i = 0; i < ROWS; i++)
   {
      float top = y + 44 + i * 29;
      bool hot = i == lab->row;
      if (hot)
         fw_ui_rounded_rect(ui, (fw_ui_rect_t){x + 10, top - 3, 280, 26}, 3, 0x426269ff);
      fw_ui_text(ui, x + 17, top, FW_UI_BODY, 16, 0, hot ? cream : mint, labels[i]);
      fw_ui_text(
          ui,
          x + 124,
          top,
          FW_UI_HEADING,
          15,
          0,
          hot ? amber : cream,
          (i == UPGRADE && stepped(k->slot) ? (k->slot == FRONTIER ? frontier_fittings : fittings)
                                            : choices[i])[lab->choice[i]]);
   }
   const wk_state_t *w = &k->weapons[k->slot].gun;
   char value[88];
   WeaponBuild c = weapon_build(k, k->slot);
   if (stepped(k->slot))
      snprintf(
          value,
          sizeof value,
          "%s   %u/%u   %s",
          frame_spec(k->slot, c).name,
          __builtin_popcount(c.fitted),
          __builtin_popcount(frame_max(k->slot, c.stage)),
          c.fitted == frame_max(k->slot, c.stage) ? (frame_ready(k->slot, c) ? "R  Evolve" : "Complete")
                                                  : "T  Choose    Y  Fit");
   else
      snprintf(
          value,
          sizeof value,
          "T    %s  %u / 5     %s",
          wk_axis(w->recipe, k->axis),
          w->levels.rank[k->axis],
          k->core == OVERCHARGE    ? "Overcharge"
          : k->core == QUICK_CYCLE ? "Quick cycle"
                                   : "Stock");
   fw_ui_text(ui, x + 17, y + 222, FW_UI_BODY, 15, 0, mint, value);
   fw_ui_text(ui, x + 17, y + 246, FW_UI_BODY, 15, 0, cream, "Arrows   Choose      Enter   Apply");
   fw_ui_text(ui, x + 17, y + 268, FW_UI_BODY, 15, 0, cream, "Tab   Hide       1 - 9   Equip");
   fw_ui_text(ui, x + 17, y + 288, FW_UI_BODY, 14, 0, amber, lab->notice ? lab->notice : "Ready");
   fw_ui_text(ui, x + 17, y + 312, FW_UI_HEADING, 15, 0, mint, "G    Grain sliders");
}
