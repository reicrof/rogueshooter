#include "station.h"
#include <stdio.h>
#include <string.h>

// Fieldwork key codes follow USB HID usage IDs. Only F5 and F6 currently
// have named constants in the framework. F1 belongs to the game here.
enum
{
   TEST_KEY = 58,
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
   *k = (Loadout){.slot = old.slot, .axis = old.axis, .core = old.core, .grounded = true};
   for (unsigned i = 0; i < SLOTS; i++)
   {
      wk_equip(&k->weapons[i].gun, weapon_names[i], old.weapons[i].gun.levels);
      k->weapons[i].ammo = weapon_capacity(&k->weapons[i].gun);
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
               k->weapons[i].ammo = weapon_capacity(&k->weapons[i].gun);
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

bool workshop_event(fw_game_t *g, const fw_game_event_t *ev)
{
   if (ev->type != FW_GAME_KEY_DOWN || ev->repeat)
      return false;
   Station *s = g->state;
   Workshop *lab = &s->lab;
   if (ev->key == TEST_KEY)
   {
      if (!lab->active)
      {
         *lab = (Workshop){0};
         remember(g);
         lab->choice[GUN] = s->arsenal.kit.slot;
         if (!visit(g, 0))
         {
            s->shift.notice = "Test shed unavailable";
            s->shift.notice_until = s->shift.relay.encounter->run.time.game_ticks + 180;
         }
      }
      else if (fw_game_load_map(g, destinations[lab->saved.district].path))
         restore(g);
      else
         lab->notice = "Return failed   /   F1 to retry";
      return true;
   }
   if (!lab->active || fw_game_paused(g))
      return false;
   if (ev->key == FW_KEY_TAB)
   {
      lab->hidden = !lab->hidden;
      return true;
   }
   if (ev->key >= FW_KEY_1 && ev->key <= FW_KEY_8 && ev->action < 0)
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
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){x, y, 301, 312}, 5, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){x, y, 4, 312}, mint);
   fw_ui_text(ui, x + 15, y + 9, FW_UI_HEADING, 19, 1, amber, "TEST SHED");
   fw_ui_text(ui, x + 151, y + 12, FW_UI_BODY, 15, 0, cream, "F1   Return to run");
   for (unsigned i = 0; i < ROWS; i++)
   {
      float top = y + 44 + i * 29;
      bool hot = i == lab->row;
      if (hot)
         fw_ui_rounded_rect(ui, (fw_ui_rect_t){x + 10, top - 3, 280, 26}, 3, 0x426269ff);
      fw_ui_text(ui, x + 17, top, FW_UI_BODY, 16, 0, hot ? cream : mint, labels[i]);
      fw_ui_text(ui, x + 124, top, FW_UI_HEADING, 15, 0, hot ? amber : cream, choices[i][lab->choice[i]]);
   }
   const Loadout *k = &s->arsenal.kit;
   const wk_state_t *w = &k->weapons[k->slot].gun;
   char value[88];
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
   fw_ui_text(ui, x + 17, y + 268, FW_UI_BODY, 15, 0, cream, "Tab   Hide       1 - 8   Equip");
   fw_ui_text(ui, x + 17, y + 288, FW_UI_BODY, 14, 0, amber, lab->notice ? lab->notice : "Ready");
}
