#include "station.h"
#include <string.h>

const char *const weapon_names[SLOTS] =
    {"forge", "shotgun", "lever", "revolver", "Courier", "patrol", "melee", "throwable", "Frontier"};

static float stat(const wk_result_t *v, const char *name, float fallback)
{
   float value;
   return wk_stat(v, name, &value) ? value : fallback;
}

static unsigned capacity(const wk_state_t *gun)
{
   wk_result_t v;
   if (!wk_resolve(gun, &v))
      return 0;
   return stat(&v, "rounds", stat(&v, "shells", !strcmp(wk_action(&v), "throw") ? 3 : 0));
}

unsigned weapon_capacity(const Loadout *k, Slot slot)
{
   return stepped(slot) ? frame_spec(slot, weapon_build(k, slot)).rounds : capacity(&k->weapons[slot].gun);
}

static void cycle_fitting(Loadout *k)
{
   for (unsigned i = 0; i < 3; i++)
   {
      k->axis = (k->axis + 1) % 3;
      if (frame_next(k->slot, weapon_build(k, k->slot), k->axis))
         break;
   }
}

bool frame_set(Loadout *k, unsigned stage, unsigned fitted)
{
   Slot slot = k->slot;
   if (!stepped(slot) || k->impact || k->reload_ticks || stage >= frame_count(slot) ||
       (fitted & ~frame_max(slot, stage)))
      return false;
   // Capacity upgrades must form a prefix so one rank always names one mesh.
   if ((fitted & CYLINDER_BITS) != cylinder_fittings(cylinder_rank((WeaponBuild){stage, fitted})))
      return false;
   unsigned before = weapon_capacity(k, slot);
   WeaponBuild *c = slot == FRONTIER ? &k->frontier : &k->courier;
   bool swap = c->stage != stage;
   *c = (WeaponBuild){stage, fitted};
   Weapon *w = &k->weapons[slot];
   unsigned after = weapon_capacity(k, slot);
   if (swap)
   {
      w->gun.action_ticks = 0;
      w->ammo = after;
      k->axis = 0;
   }
   else if (after > before)
      w->ammo += after - before;
   else if (w->ammo > after)
      w->ammo = after;
   if (!frame_next(slot, *c, k->axis))
      cycle_fitting(k);
   return true;
}

bool arsenal_reset(Arsenal *a)
{
   Loadout *k = &a->kit;
   *k = (Loadout){.grounded = true};
   for (unsigned i = 0; i < SLOTS; i++)
   {
      wk_levels_t ranks = i == FORGE ? (wk_levels_t){{2, 2, 3, 2}} : (wk_levels_t){0};
      Weapon *w = &k->weapons[i];
      if (!stepped(i) && !wk_equip(&w->gun, weapon_names[i], ranks))
         return false;
      w->ammo = weapon_capacity(k, i);
   }
   return true;
}

bool arsenal_init(fw_game_t *g)
{
   Station *s = g->state;
   Arsenal *a = &s->arsenal;
   if (!arsenal_reset(a) || !courier_bind(a->courier, g->renderer) || !frontier_bind(a->frontier, g->renderer))
      return false;
   for (unsigned i = 0; i < SLOTS; i++)
   {
      if (stepped(i))
         continue;
      uint32_t id = a->kit.weapons[i].gun.recipe;
      const fw_part_library_t *lib = fw_renderer_load_parts(g->renderer, wk_library(id));
      if (!wk_bind(&a->art[i], id, lib))
         return false;
   }
   const fw_part_library_t *hands = fw_renderer_load_parts(g->renderer, "assets/gloves.glb");
   static const char *const names[HAND_PARTS] = {
       "Grip",
       "Cradle",
       "Sleeve",
       "Upper",
       "Load",
       "Carrier",
       "Flash",
       "CourierGrip",
       "CourierSupport",
       "CourierSleeve",
       "PilgrimGrip",
       "OutriderGrip"};
   if (!hands)
      return false;
   for (unsigned i = 0; i < HAND_PARTS; i++)
      if (!(a->hands[i] = fw_part_find(hands, names[i])))
         return false;
   a->open = fw_part_weight(a->hands[GRIP], "Open");
   a->pull = fw_part_weight(a->hands[GRIP], "Pull");
   a->fist = fw_part_weight(a->hands[GRIP], "Fist");
   a->release = fw_part_weight(a->hands[CRADLE], "Open");
   a->pinch = fw_part_weight(a->hands[CRADLE], "Pinch");
   a->squeeze = fw_part_weight(a->hands[COURIER_GRIP], "Pull");
   a->clear = fw_part_weight(a->hands[COURIER_GRIP], "Clear");
   a->lift = fw_part_weight(a->hands[COURIER_GRIP], "Lift");
   a->deep = fw_part_weight(a->hands[COURIER_GRIP], "Deep");
   a->brace = fw_part_weight(a->hands[COURIER_SUPPORT], "Brace");
   a->reach = fw_part_weight(a->hands[COURIER_SUPPORT], "Open");
   a->clasp = fw_part_weight(a->hands[COURIER_SUPPORT], "Pinch");
   a->cock = fw_part_weight(a->hands[PILGRIM_GRIP], "Cock");
   for (unsigned j = PILGRIM_GRIP; j <= OUTRIDER_GRIP; ++j)
      if (fw_part_weight(a->hands[j], "Pull") != a->squeeze || fw_part_weight(a->hands[j], "Clear") != a->clear ||
          fw_part_weight(a->hands[j], "Lift") != a->lift)
         return false;
   return a->cock >= 0 && a->squeeze >= 0 && a->clear >= 0 && a->lift >= 0 && a->deep >= 0 && a->brace >= 0 &&
          a->reach >= 0 && a->clasp >= 0 && a->open >= 0 && a->pull >= 0 && a->fist >= 0 && a->release >= 0 &&
          a->pinch >= 0;
}

void arsenal_select(Loadout *k, Slot slot, uint64_t tick)
{
   if (slot >= SLOTS || slot == k->slot || k->impact)
      return;
   // A quick scroll changes the incoming weapon without flashing intermediate models.
   if (!k->draw || tick >= k->draw + 6)
   {
      k->stowed = k->slot;
      k->stowed_reload = k->reload_ticks ? (float)(tick - k->reload) / k->reload_ticks : 0;
      if (k->reload_ticks && k->feed == GATE)
         k->stowed_reload = frontier_feed_phase(tick - k->reload, k->reload_ticks);
      k->draw = tick + 1;
   }
   k->inspecting = false;
   k->slot = slot;
   k->axis = 0;
   if (stepped(slot) && !frame_next(slot, weapon_build(k, slot), 0))
      cycle_fitting(k);
   k->reload_ticks = 0;
   k->ready = tick + 12;
}

static bool tune(Weapon *w, wk_levels_t levels, uint64_t tick)
{
   unsigned before = capacity(&w->gun);
   if (!wk_retarget(&w->gun, levels, tick))
      return false;
   unsigned cap = capacity(&w->gun);
   if (cap > before)
      w->ammo += cap - before;
   if (w->ammo > cap)
      w->ammo = cap;
   return true;
}

bool arsenal_tune(Loadout *k, wk_levels_t levels, uint64_t tick)
{
   return !stepped(k->slot) && !k->impact && !k->reload_ticks && tune(&k->weapons[k->slot], levels, tick);
}

static void reload(Loadout *k, uint64_t tick)
{
   Weapon *w = &k->weapons[k->slot];
   if (k->reload_ticks || k->impact)
      return;
   if (stepped(k->slot))
   {
      WeaponBuild build = weapon_build(k, k->slot);
      FrameSpec c = frame_spec(k->slot, build);
      if (w->ammo >= c.rounds && !frame_ready(k->slot, build))
         return;
      k->inspecting = false;
      k->feed = k->slot == SIDEARM ? BOX : build.stage == OUTRIDER ? GATE : CYLINDER;
      k->reload = tick;
      k->reload_ticks = c.reload;
      if (k->feed == GATE)
         k->reload_ticks += GATE_FEED * (c.rounds - w->ammo);
      k->ready = tick + k->reload_ticks;
      return;
   }
   if (w->ammo >= capacity(&w->gun))
      return;
   wk_pose_t pose;
   wk_result_t result;
   if (!wk_sample(&w->gun, tick, 1, &pose) || !wk_resolve(&w->gun, &result))
      return;
   k->feed = weapon_feed(k->slot, &pose, wk_action(&result), NULL);
   k->reload = tick;
   k->reload_ticks = (unsigned[]){71, 82, 76, 78, 61, 82, 0, 49}[k->slot];
   k->ready = tick + k->reload_ticks;
}

void arsenal_event(fw_game_t *g, const fw_game_event_t *ev)
{
   if (fw_game_paused(g) || ev->type != FW_GAME_KEY_DOWN || ev->repeat)
      return;
   Station *s = g->state;
   Loadout *k = &s->arsenal.kit;
   Weapon *w = &k->weapons[k->slot];
   uint64_t tick = s->shift.relay.encounter->run.time.game_ticks;
   if (ev->action == RESTART)
      reload(k, tick);
   else if (ev->action >= 0)
      return;
   else if (ev->key >= FW_KEY_1 && ev->key <= FW_KEY_9)
      arsenal_select(k, ev->key - FW_KEY_1, tick);
   else if (stepped(k->slot))
   {
      WeaponBuild build = weapon_build(k, k->slot);
      if (ev->key == FW_KEY_I && !k->reload_ticks)
      {
         k->inspecting = !k->inspecting;
         if (k->inspecting)
            k->inspection_start = tick;
      }
      if (ev->key == FW_KEY_T)
         cycle_fitting(k);
      if (ev->key == FW_KEY_Y)
      {
         unsigned bit = frame_next(k->slot, build, k->axis);
         if (bit && (s->lab.active || k->salvage || s->shift.tickets) && frame_set(k, build.stage, build.fitted | bit))
         {
            s->sounds.equip_pending = true;
            if (s->lab.active)
               return;
            if (k->salvage)
               --k->salvage;
            else
               --s->shift.tickets;
         }
      }
   }
   else if (ev->key == FW_KEY_T)
      k->axis = wk_axis(w->gun.recipe, k->axis + 1) ? k->axis + 1 : 0;
   else if (ev->key == FW_KEY_Y && s->shift.tickets)
   {
      wk_levels_t next = w->gun.levels;
      if (next.rank[k->axis] < WK_RANK)
      {
         next.rank[k->axis]++;
         if (arsenal_tune(k, next, tick))
            s->shift.tickets--;
      }
   }
}

// Return one accuracy credit per use, even for several pellets or blast victims.
static bool hit(Station *s, fw_entity_id_t id, int damage, fw_vec3_t direction, uint64_t tick)
{
   RelayEncounter *e = s->shift.relay.encounter;
   fw_entity_ref_t ref = fw_entity_lookup(e->entities, id);
   if (ref.kind == STATION_MINION && ref.object)
   {
      Minion *b = ref.object;
      if (b->struck || b->released)
         return false;
      b->struck = tick;
      // Salvage is specific to this line. Inspector tickets retain their other uses.
      if (!s->lab.active)
         ++s->arsenal.kit.salvage;
      b->impact = fw_scale(direction, e->run.upgrade == OVERCHARGE ? 2.2f : 1.23f);
      b->impact.y = fmaxf(-.35f, b->impact.y) + .72f;
      fw_entity_request_destroy(e->entities, id);
      return true;
   }
   if (ref.kind != RELAY_WARDEN || !ref.object)
      return false;
   Warden *w = ref.object;
   if (w->health <= 0 || w->room != e->run.room)
      return false;
   w->flash_until = tick + FW_TICKS_MS(100);
   if (e->run.upgrade == OVERCHARGE)
      damage *= 2;
   if (damage >= w->health)
   {
      if (!relay_defeat(e, w))
         return false;
      ++s->shift.tickets;
   }
   else
      w->health -= damage;
   return true;
}

static void confirm(Relay *relay)
{
   relay->encounter->run.hits++;
}

static void step_charge(fw_game_t *g, uint64_t tick)
{
   Station *s = g->state;
   Charge *c = &s->arsenal.kit.charge;
   if (!c->active)
      return;
   RelayEncounter *e = s->shift.relay.encounter;
   wk_result_t v;
   wk_resolve(&c->model, &v);
   if (!c->detonate)
   {
      c->velocity = fw_add(c->velocity, fw_scale(fw_physics_gravity(e->world), FW_TICK_DT));
      float speed = sqrtf(fw_dot(c->velocity, c->velocity));
      fw_vec3_t dir = fw_scale(c->velocity, 1 / fmaxf(.001f, speed));
      fw_ray_hit_t wall = fw_physics_ray_fixed(e->world, c->position, dir, speed * FW_TICK_DT + .07f);
      if (wall.body || tick - c->born >= 38)
         c->detonate = tick;
      else
      {
         c->position = fw_add(c->position, fw_scale(c->velocity, FW_TICK_DT));
         // Detonate on contact even if the target is well in front of the wall.
         for (unsigned i = 0; i < ROOSTS; i++)
         {
            Minion *b = &s->habitat->animals[i];
            fw_vec3_t d = fw_sub(minion_center(b), c->position);
            float radius = .145f * minion_scale(b->breed) + .07f;
            if (!b->struck && !b->released && fw_dot(d, d) < radius * radius)
               c->detonate = tick;
         }
         for (unsigned i = 0; i < e->level.warden_count; i++)
         {
            Warden *w = e->level.wardens + i;
            if (w->health <= 0)
               continue;
            fw_vec3_t d = fw_sub(fw_entity_position(e->entities, w->id), c->position);
            if (hypotf(d.x, d.z) < .6f && fabsf(d.y) < .91f)
               c->detonate = tick;
         }
      }
   }
   if (!c->detonate)
      return;
   unsigned age = tick - c->detonate;
   if (age >= 6 * stat(&v, "pulses", 1))
   {
      c->active = false;
      return;
   }
   if (age % 6)
      return;
   freight_blast(g, c->position, stat(&v, "radius", 1.5f) + 1);
   sound_explosion(&s->sounds, c->position, fmaxf(.5f, stat(&v, "radius", 1.5f) / 1.5f), age != 0);
   bool struck = false;
   for (unsigned i = 0; i < ROOSTS + e->level.warden_count; i++)
   {
      fw_entity_id_t id;
      fw_vec3_t p;
      if (i < ROOSTS)
      {
         Minion *b = &s->habitat->animals[i];
         if (b->struck || b->released || b->room != e->run.room)
            continue;
         id = b->id;
         p = minion_center(b);
      }
      else
      {
         Warden *w = &e->level.wardens[i - ROOSTS];
         if (!w->health || w->room != e->run.room)
            continue;
         id = w->id;
         p = fw_entity_position(e->entities, id);
      }
      fw_vec3_t d = fw_sub(p, c->position);
      float dist = sqrtf(fw_dot(d, d));
      if (dist > stat(&v, "radius", 1.5f) + stat(&v, "pull", 0))
         continue;
      d = fw_scale(d, 1 / fmaxf(.001f, dist));
      if (dist > .01f && fw_physics_ray_fixed(e->world, c->position, d, dist).body)
         continue;
      struck |= hit(s, id, 1 + stat(&v, "damage", 20) / 28, fw_scale(d, 1 - 2 * stat(&v, "pull", 0)), tick);
   }
   if (struck && !c->hit)
   {
      c->hit = true;
      sound_play(&s->sounds, FX_FLESH, .31f);
      confirm(&s->shift.relay);
   }
}

static bool impact_surface(fw_game_t *g, const fw_view_t *view, fw_vec3_t direction, fw_scene_hit_t *hit)
{
   const Station *s = g->state;
   fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
   fw_scene_draw_t scene = fw_game_build_scene(g, view, 1);
   fw_pick_ray_t ray = {.origin = view->camera.eye, .direction = direction, .range = 45};
   fw_scene_ray_query_t query = {.scene = &scene, .world = s->shift.relay.encounter->world,
                                .scratch = g->frame, .ray = ray};
   bool found = fw_scene_ray_next(&query, NULL, hit, NULL);
   fw_alloc_tmp_end(&tmp);
   return found;
}

static bool discharge(fw_game_t *g, fw_view_t view, fw_entity_id_t center, const wk_result_t *v, uint64_t tick)
{
   Station *s = g->state;
   Loadout *k = &s->arsenal.kit;
   RelayEncounter *e = s->shift.relay.encounter;
   bool discrete = stepped(k->slot);
   FrameSpec spec = frame_spec(k->slot, weapon_build(k, k->slot));
   float power = discrete ? 22 * spec.damage : stat(v, "damage", 22);
   if (k->slot == MELEE)
   {
      fw_entity_ref_t ref = fw_entity_lookup(g->entities, center);
      fw_vec3_t p;
      if (ref.kind == STATION_MINION && ref.object)
         p = minion_center(ref.object);
      else if (ref.kind == RELAY_WARDEN || ref.kind == STATION_FREIGHT)
         p = fw_entity_position(g->entities, center);
      else
         return false;
      fw_vec3_t d = fw_sub(p, fw_entity_position(g->entities, s->shift.relay.encounter->run.player));
      if (hypotf(d.x, d.z) > stat(v, "reach", .64f) + .53f || fabsf(d.y) > 1.55f)
         return false;
      if (ref.kind == STATION_FREIGHT)
      {
         const Cargo *c = ref.object;
         freight_push(e, c, view.forward, 4.2f);
         sound_play_at(&s->sounds, c->type == CRATE || c->type == REEL ? FX_WOOD : FX_STEEL, .45f, p);
         return false;
      }
      bool contact = hit(s, center, 1 + (int)((power + stat(v, "poise", 0)) / 24), view.forward, tick);
      if (contact)
         sound_play_at(&s->sounds, FX_FLESH, .59f, p);
      return contact;
   }
   unsigned pellets =
       discrete ? 1 : stat(v, "pellets", strstr(wk_form(v), "shotgun") || !strcmp(wk_form(v), "double_barrel") ? 6 : 1);
   bool struck = false;
   bool target_plate = false;
   const Cargo *stock = NULL;
   fw_vec3_t contact = fw_add(view.camera.eye, fw_scale(view.forward, 6));
   bool scenery_hit = false;
   for (unsigned i = 0; i < pellets; i++)
   {
      fw_entity_id_t target = center;
      float spread = discrete ? spec.spread : stat(v, "spread", 3);
      fw_vec3_t dir = view.forward;
      fw_view_t ray = view;
      bool resample = i || (pellets == 1 && spread > .12f);
      if (resample)
      {
         // Centre pellet and a deterministic cone. Precision still matters at range.
         float angle = i * 2.4f + tick * 1.37f, radius = (i ? .015f * sqrtf(i / (float)pellets) : .0031f) * spread;
         fw_camera_t cam = view.camera;
         cam.yaw += cosf(angle) * radius;
         cam.pitch += sinf(angle) * radius;
         ray = fw_game_view(g, cam);
         dir = ray.forward;
      }
      fw_scene_hit_t surface;
      bool found = impact_surface(g, &ray, dir, &surface);
      if (resample)
         target = found && surface.kind != FW_SCENE_FIXED ? surface.entity : (fw_entity_id_t){0};
      fw_entity_ref_t ref = fw_entity_lookup(g->entities, target);
      if (found)
      {
         contact = surface.surface.point;
         if (!target.value || ref.kind == STATION_FREIGHT || ref.kind == RELAY_BULKHEAD)
         {
            const Cargo *cargo = ref.kind == STATION_FREIGHT ? ref.object : NULL;
            unsigned sprite = cargo ? (cargo->type == CRATE || cargo->type == REEL ? 3 : 2) : 1;
            impact_mark(g, &surface, sprite, pellets > 1 ? .055f : .085f);
            scenery_hit = true;
         }
      }
      if (ref.kind == STATION_FREIGHT)
      {
         const Cargo *c = ref.object;
         if (c != stock)
            freight_push(e, c, dir, pellets > 1 ? 5.5f : fminf(6, 2.4f + power * .038f));
         stock = c;
         continue;
      }
      if (!target.value)
         target_plate |= workshop_score(g, view.camera.eye, dir);
      struck |= hit(s, target, discrete ? (int)spec.damage : pellets > 1 ? 1 : 1 + (int)(power / 42), dir, tick);
   }
   // One impact for the whole volley. A miss into open sky makes no ricochet.
   if (struck)
      sound_play_at(&s->sounds, FX_FLESH, .31f, contact);
   else if (stock)
      sound_play_at(&s->sounds, stock->type == CRATE || stock->type == REEL ? FX_WOOD : FX_STEEL, .41f, contact);
   else if (target_plate)
      sound_play_at(&s->sounds, FX_STEEL, .41f, contact);
   else if (scenery_hit)
      sound_play_at(&s->sounds, FX_STONE, .29f, contact);
   return struck || target_plate;
}

void arsenal_tick(fw_game_t *g)
{
   Station *s = g->state;
   Relay *relay = &s->shift.relay;
   RelayRun *r = &relay->encounter->run;
   Loadout *k = &s->arsenal.kit;
   Weapon *w = &k->weapons[k->slot];
   uint64_t tick = r->time.game_ticks + 1;
   // Relay still runs movement and objectives. Claim the trigger for this tick.
   r->next_shot = tick + 1;
   if (k->core != r->upgrade)
   {
      k->core = r->upgrade;
      Weapon *forge = &k->weapons[FORGE];
      wk_levels_t ranks = forge->gun.levels;
      unsigned i = r->upgrade == OVERCHARGE ? 0 : 1;
      ranks.rank[i] = 5;
      tune(forge, ranks, tick);
   }
   if (k->reload_ticks && k->feed == GATE)
   {
      // A cartridge already pushed through the gate survives a weapon switch.
      unsigned elapsed = tick - k->reload;
      if (elapsed >= GATE_IN + GATE_SEAT && (elapsed - GATE_IN) % GATE_FEED == GATE_SEAT &&
          w->ammo < weapon_capacity(k, FRONTIER))
         ++w->ammo;
   }
   if (k->reload_ticks && tick >= k->reload + k->reload_ticks)
   {
      k->reload_ticks = 0;
      WeaponBuild build = weapon_build(k, k->slot);
      if (stepped(k->slot) && frame_ready(k->slot, build))
      {
         // The old gun has cleared the view. Draw the next rigid assembly.
         frame_set(k, build.stage + 1, 0);
         k->draw = tick - 6;
         k->ready = tick + 8;
      }
      else
         w->ammo = weapon_capacity(k, k->slot);
   }
   if (s->sounds.equip_pending)
   {
      s->sounds.equip_pending = false;
      sound_play(&s->sounds, FX_CATCH, .32f);
   }
   mechanism_tick(&s->sounds, k, tick);
   step_charge(g, tick);
   if (k->impact && tick >= k->impact)
   {
      k->impact = 0;
      wk_result_t v;
      wk_resolve(&w->gun, &v);
      fw_view_t view = fw_game_play_view(g, 1);
      if (k->slot == THROWABLE)
      {
         fw_view_t launch = view;
         fw_vec3_t origin = release_point(k, &launch, tick);
         k->charge = (Charge){
             .active = true,
             .born = tick,
             .model = w->gun,
             .launch = launch,
             .position = origin,
             .velocity = fw_add(fw_scale(view.forward, 15), fw_vec3(0, 1.65f, 0))};
         // Keep release on the near side of walls at point-blank range.
         fw_vec3_t delta = fw_sub(k->charge.position, view.camera.eye);
         float dist = sqrtf(fw_dot(delta, delta));
         fw_vec3_t dir = fw_scale(delta, 1 / fmaxf(dist, .001f));
         fw_ray_hit_t wall = fw_physics_ray_fixed(relay->encounter->world, view.camera.eye, dir, dist + .08f);
         if (wall.body)
            k->charge.position = fw_add(view.camera.eye, fw_scale(dir, fmaxf(0, wall.distance - .08f)));
         k->charge.model.action_ticks = 0;
      }
      else if (discharge(g, view, relay_sample_target(g, 1), &v, tick))
         confirm(relay);
   }
   if (k->reload_ticks || tick < k->ready || k->impact || !fw_window_captured(g->window))
      return;
   if (k->slot != MELEE && !w->ammo)
   {
      reload(k, tick);
      return;
   }
   if (!r->pending_shot && !fw_game_action_down(g, FIRE))
      return;
   if (k->slot == THROWABLE && k->charge.active)
      return;
   wk_result_t v = {0};
   if (stepped(k->slot))
   {
      k->inspecting = false;
      // Reuse the shot clock for the trigger and mechanical foley only.
      w->gun.action_ticks = frame_spec(k->slot, weapon_build(k, k->slot)).cycle;
      w->gun.action_start = tick;
   }
   else if (!wk_begin(&w->gun, tick, &v))
      return;
   if (k->slot != MELEE)
      --w->ammo;
   if (r->upgrade == QUICK_CYCLE)
      w->gun.action_ticks = (w->gun.action_ticks + 1) / 2;
   k->ready = tick + w->gun.action_ticks;
   s->shift.quiet_use = hand_weapon(k->slot);
   r->last_shot = tick;
   ++r->shots;
   Cue report = shot_cue(k, &v);
   sound_play(&s->sounds, report, hand_weapon(k->slot) ? .42f : report == FX_AUTO ? .43f : .53f);
   if (!hand_weapon(k->slot))
   {
      fw_view_t muzzle = fw_game_play_view(g, 1);
      sound_muzzle(&s->sounds, fw_add(muzzle.camera.eye, fw_scale(muzzle.forward, .75f)));
   }
   if (hand_weapon(k->slot))
      k->impact = tick + w->gun.action_ticks * 2 / 5;
   else
   {
      fw_view_t view = r->pending_shot ? s->arsenal.tap : fw_game_play_view(g, 1);
      fw_entity_id_t id = r->pending_shot ? r->shot_target : relay_sample_target(g, 1);
      if (discharge(g, view, id, &v, tick))
         confirm(relay);
   }
}
