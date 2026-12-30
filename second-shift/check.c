#include "station.h"
#include <fieldwork/snapshot.h>
#include "readback.h"
#include <string.h>

typedef struct
{
   Station station;
   fw_nav_agent_t *walker;
   unsigned frame, step, detour;
   bool frontier, gallery, walking, shooting, tour, services, record, collider_overlay;
   uint64_t grain_default, grain_previous;
} Run;

typedef struct
{
   const char *name;
   fw_vec3_t eye;
   float yaw, pitch;
} View;
static const View views[] = {
    {"approach", {0, 1.51, 9.35}, 0, -.055f},
    {"towers", {-2.64, 1.54, -3.52}, 1.017f, .224f},
    {"canteen", {-5.11, 1.5, -9.59}, -.882f, -.152f},
    {"line", {-1.54, 1.58, -10.32}, -.12f, .241f},
    {"turbines", {-7.12, 1.53, -24.332}, .547f, -.175f},
    {"pit", {.52, -.51, -29.16}, .21f, .107f},
    {"quay", {0, 1.52, -47.85}, .12f, .248f},
    {"exit", {.86, 1.52, -62.17}, .077f, .031f},
    {"reverse", {.23, 1.52, -5.61}, 3.14159f, .038f},
    {"crossing", {-.77, 1.52, 4.56}, -.66f, .126f},
    {"dispatch", {9.31, 4.53, -10.49}, -2.499f, -.092f},
    {"inspection", {1.323, 1.554, -5.305}, -.854f, .056f},
};
enum
{
   SHOT = 84
};
typedef struct
{
   fw_vec3_t first, last;
   float yaw0, yaw1, pitch0, pitch1;
   unsigned tick;
} Shot;
static const Shot tour[] = {
    {{-.45f, 1.81f, 12.1f}, {.43f, 1.54f, 5.3f}, .041f, -.063f, .094f, .038f, 21},
    {{-1.1f, 1.44f, -2.89f}, {-.12f, 1.76f, -5.52f}, .91f, 1.22f, .18f, .245f, 174},
    {{9.36f, 4.47f, -10.39f}, {8.31f, 4.37f, -10.35f}, -2.29f, -2.654f, -.05f, -.16f, 346},
    {{-4.82f, 1.45f, -9.72f}, {-6.81f, 1.28f, -10.64f}, -.922f, -.34f, -.128f, -.171f, 520},
    {{-7.12f, 1.74f, -23.14f}, {-7.15f, 1.43f, -29.81f}, .48f, .967f, -.139f, -.168f, 690},
    {{-.65f, 1.58f, -48.02f}, {.526f, 1.93f, -53.92f}, .15f, -.051f, .234f, .303f, 858},
    {{-.362f, 1.61f, -61.51f}, {.92f, 1.941f, -66.113f}, .18f, -.228f, .132f, .124f, 1545}};
static bool init_tour(fw_game_t *g)
{
   Run *s = g->state;
   s->tour = true;
   const char *resume = SDL_getenv("SHIFT_FIRST_FRAME");
   if (resume)
   {
      unsigned first = (unsigned)atoi(resume);
      if (first >= SDL_arraysize(tour) * SHOT)
         return false;
      s->frame = first;
   }
   if (!station_module().init(g))
      return false;
   return fw_window_capture(g->window, false);
}
static void set_time(fw_game_t *g, bool paused)
{
   (void)paused;
   Run *s = g->state;
   // Keep combat on hold and advance the train and cloud clock at 30 fps.
   s->station.shift.relay.encounter->run.time.game_ticks = tour[s->frame / SHOT].tick + 2 * (s->frame % SHOT);
}

static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   Run *s = g->state;
   if (s->tour)
   {
      const Shot *shot = &tour[s->frame / SHOT];
      float t = (s->frame % SHOT) / (float)(SHOT - 1);
      t = t * (.55f + 1.35f * t - .9f * t * t);
      return (fw_camera_t){
          .eye = fw_lerp(shot->first, shot->last, t),
          .yaw = shot->yaw0 + (shot->yaw1 - shot->yaw0) * t,
          .pitch = shot->pitch0 + (shot->pitch1 - shot->pitch0) * t,
          .vertical_fov = 1.06f};
   }
   if (!s->frame)
      return relay_camera(g, alpha);
   View v = views[s->frame];
   return (fw_camera_t){.eye = v.eye, .yaw = v.yaw, .pitch = v.pitch};
}
static void overlay(fw_game_t *g, const fw_view_t *v, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   Run *s = g->state;
   station_module().overlay(g, v, scene, out);
   unsigned count = out->post.count;
   // Capsule outlines can span multiple passes.
   s->collider_overlay = count > 2 && !s->station.shift.relay.menu;
   CHECK(
       (count == 2 || (s->station.shift.relay.menu && count == 5) ||
        (s->station.show_colliders && s->collider_overlay)) &&
       out->parts.count > 0);
   if (s->tour)
   {
      out->ui = NULL;
      out->parts = (fw_parts_t){0};
   }
   fw_renderer_capture_next(g->renderer, false);
}
static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Run *s = g->state;
   char path[80];
   if (s->tour)
   {
      snprintf(path, sizeof path, "reel/%04u.png", s->frame);
      CHECK(readback(g->renderer, info, path));
      if (++s->frame == SDL_arraysize(tour) * SHOT)
         fw_game_exit(g, 0);
      return;
   }
   snprintf(path, sizeof path, "%s.png", views[s->frame].name);
   CHECK(info.width && info.height);
   printf("%s %u parts\n", path, info.parts_visible);
   CHECK(readback(g->renderer, info, path));
   if (++s->frame == SDL_arraysize(views))
   {
      puts("PASS 12 perspectives on Second Shift");
      fw_game_exit(g, 0);
   }
}
// Drive the actual Relay event handlers. No teleports, damage, unlocks or
// scripted contacts. Follow the route until a visible Inspector interrupts it.
static void key(SDL_Scancode code, bool down)
{
   SDL_Event e = {0};
   e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
   e.key.scancode = code;
   e.key.down = down;
   SDL_PushEvent(&e);
}

static void press(SDL_Scancode code)
{
   key(code, true);
   key(code, false);
}

static void check_network_available(fw_game_t *g)
{
   fw_alloc_tmp_t scratch = fw_alloc_tmp_begin(g->frame);
   fw_game_network_sample_t sample;
   CHECK(station_network_sample(g, &sample) && sample.bytes && sample.messages);
   fw_alloc_tmp_end(&scratch);
}

static void walk_and_shoot(fw_game_t *g, float dx, float dz, bool walk)
{
   Run *test = g->state;
   RelayEncounter *enc = test->station.shift.relay.encounter;
   RelayRun *r = &enc->run;
   float yaw = atan2f(dx, -dz), pitch = -.053f;
   float closest = 58;
   bool shoot = false;
   bool wait_for_hit = test->services && r->upgrade;
   if (test->services && r->room != enc->level.start)
      walk = false;
   for (unsigned i = 0; i < enc->level.warden_count + (test->station.habitat ? ROOSTS : 0); ++i)
   {
      if (wait_for_hit)
         break;
      fw_camera_t cam = relay_camera(g, 1);
      fw_entity_id_t id;
      fw_vec3_t pos;
      if (i >= enc->level.warden_count)
      {
         Minion *b = &test->station.habitat->animals[i - enc->level.warden_count];
         if (b->struck || b->released || b->room != r->room || b->behavior == WATCHING)
            continue;
         id = b->id;
         pos = minion_center(b);
      }
      else
      {
         // Clear the pack first. Leave one Inspector for the Stores damage check.
         if (test->services && test->detour < 2 && r->room->living == 1 && r->health == 100)
            continue;
         const Warden *w = &enc->level.wardens[i];
         if (w->room != r->room || w->health <= 0)
            continue;
         id = w->id;
         pos = fw_entity_position(g->entities, id);
      }
      fw_vec3_t d = fw_sub(pos, cam.eye);
      float dist = hypotf(d.x, d.z);
      if (dist >= closest)
         continue;
      cam.yaw = atan2f(d.x, -d.z);
      cam.pitch = atan2f(d.y, dist);
      fw_alloc_tmp_t temp = fw_alloc_tmp_begin(g->frame);
      fw_view_t v = fw_game_view(g, cam);
      fw_scene_draw_t scene = fw_game_build_scene(g, &v, 1);
      fw_entity_id_t hit = relay_aim(g, &v, &scene);
      fw_alloc_tmp_end(&temp);
      if (hit.value != id.value)
         continue;
      yaw = cam.yaw;
      pitch = cam.pitch;
      closest = dist;
      shoot = true;
      walk = false;
   }
   SDL_Event e = {0};
   e.type = SDL_EVENT_MOUSE_MOTION;
   e.motion.xrel = remainderf(yaw - r->yaw, 6.283185f) / .0023f;
   e.motion.yrel = (r->pitch - pitch) / .0023f;
   SDL_PushEvent(&e);
   if (test->walking != walk)
      key(SDL_SCANCODE_W, walk);
   if (test->shooting != shoot)
   {
      e = (SDL_Event){0};
      e.type = shoot ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
      e.button.button = SDL_BUTTON_LEFT;
      e.button.down = shoot;
      SDL_PushEvent(&e);
   }
   test->walking = walk;
   test->shooting = shoot;
}

static void drive(fw_game_t *g, fw_frame_info_t info)
{
   (void)info;
   Run *test = g->state;
   RelayEncounter *enc = test->station.shift.relay.encounter;
   RelayRun *r = &enc->run;
   fw_vec3_t p = fw_entity_position(g->entities, r->player);
   if (test->frame++ % 180 == 0 || test->frame > 2900)
   {
      printf(
          "%u  %s phase %d   %.2f %.2f %.2f  %u left hits %u/%u, HP %d, detour %u\n",
          test->frame,
          r->room->name,
          r->phase,
          p.x,
          p.y,
          p.z,
          r->room->living,
          r->hits,
          r->shots,
          r->health,
          test->detour);
      fflush(stdout);
   }
   CHECK(test->frame < 2900);
   if (test->services && r->phase == DOWN)
   {
      CHECK(test->station.shift.phone == CALL_PLACED && r->upgrade == OVERCHARGE);
      press(SDL_SCANCODE_E);
      return;
   }
   CHECK(r->phase != DOWN);
   if (test->services && test->station.shift.phone == CALL_USED)
   {
      CHECK(r->health == 100 && r->upgrade == OVERCHARGE);
      CHECK(hypotf(p.x - 3.21f, p.z + 2.1f) < .2f && !enc->level.start->living);
      puts("PASS  Night Call, ticket repair and return with the upgrade intact");
      fw_game_exit(g, 0);
      return;
   }
   if (r->phase == ESCAPED)
   {
      CHECK(r->room == enc->level.exit && r->upgrade && r->hits && enc->level.room_count == 3);
      for (unsigned j = 0; j < enc->level.room_count; ++j)
         CHECK(enc->level.rooms[j].visited && !enc->level.rooms[j].living);
      printf(
          "PASS  %u ticks, %u hits, %u shots. Escaped via %s.\n",
          test->frame,
          r->hits,
          r->shots,
          test->gallery ? "gallery" : "lower floor");
      fw_game_exit(g, 0);
      return;
   }
   if (r->phase == FIT_CORE)
   {
      SDL_Scancode k = test->gallery ? SDL_SCANCODE_RIGHT : SDL_SCANCODE_LEFT;
      key(k, true);
      key(k, false);
      return;
   }
   const float side = test->gallery ? -7.29f : 0;
   const float route[][2] = {
       {0, 3},
       {0, 11},
       {1.31, 14},
       {3.38, 14.22},
       {0, 15.06},
       {0, 20.13},
       {side, 20.18},
       {side, 30},
       {side, 43.76},
       {0, 43.997},
       {0, 51.1},
       {1.38, 58.55},
       {3, 64.48}};
   unsigned next = test->step;
   if (next >= SDL_arraysize(route))
      return;
   float dx = route[next][0] - p.x, dz = -route[next][1] - p.z;
   // Take a real hit before clearing the platform. Visit both counters,
   // then let the hall guards knock the player down to verify Night Call.
   bool errand = test->services && next == 1 && test->detour < 4;
   if (errand)
   {
      const float stops[][2] = {{3.21f, 2.32f}, {-5.12f, 4.06f}, {0, 4.1f}, {0, 5.7f}};
      dx = stops[test->detour][0] - p.x;
      dz = -stops[test->detour][1] - p.z;
      if (hypotf(dx, dz) < .15f)
      {
         if (test->detour == 0 && test->station.shift.phone == IDLE_PHONE)
            press(SDL_SCANCODE_E);
         else if (test->detour == 1 && r->health < 100)
         {
            if (test->station.shift.tickets)
               press(SDL_SCANCODE_E);
         }
         else
         {
            if (test->detour == 2)
               CHECK(r->health == 100 && test->station.shift.tickets < 2);
            ++test->detour;
         }
      }
   }
   const float stations[][2] = {
       {0, 5.26},
       {4.61, 5.25},
       {10.318, 5.25},
       {10.31, 8.691},
       {8.71, 9.534},
       {10.32, 8.007},
       {10.31, 5.2},
       {4.261, 5.262},
       {0, 5.26},
       {0, 10.838},
       {-6.73, 10.95},
       {0, 10.86}};
   if (test->gallery && next == 1 && test->detour < SDL_arraysize(stations))
   {
      dx = stations[test->detour][0] - p.x;
      dz = -stations[test->detour][1] - p.z;
      if (hypotf(dx, dz) < .138f)
      {
         if (test->detour == 4)
            CHECK(p.y > 3.7f);
         ++test->detour;
      }
   }
   bool walk = hypotf(dx, dz) > .12f;
   if (!walk && !errand && !(test->gallery && next == 1 && test->detour < SDL_arraysize(stations)) &&
       !(next == 2 && r->phase == FIGHT) && !(next == 3 && !r->upgrade) && !(next == 9 && r->phase == FIGHT))
      ++test->step;
   walk_and_shoot(g, dx, dz, walk);
}

// First shot uses the normal player view. Then restart during the burst
// and film all four hits through the same picking and simulation callbacks.
enum
{
   OPENING = 72,
   CLOSEUP = 105
};
static fw_camera_t impact_camera(const fw_game_t *g, float alpha)
{
   const Run *test = g->state;
   if (test->frame < OPENING)
      return relay_camera(g, alpha);
   static const struct
   {
      fw_vec3_t eye, at;
   } views[] = {
       {{-.88f, .68f, 8.23f}, {-.43f, .46f, 6.18f}},
       {{-5.35f, 1.68f, -11.47f}, {-6.25f, 1.32f, -13.81f}},
       {{-9.34f, .78f, -23.62f}, {-10.98f, .46f, -24.94f}},
       {{.95f, 1.06f, -51.68f}, {.31f, .46f, -53.8f}}};
   unsigned i = (test->frame - OPENING) / CLOSEUP;
   fw_vec3_t d = fw_sub(views[i].at, views[i].eye);
   return (fw_camera_t){
       .eye = views[i].eye, .yaw = atan2f(d.x, -d.z), .pitch = atan2f(d.y, hypotf(d.x, d.z)), .vertical_fov = .96f};
}

static bool record_impacts(fw_game_t *g)
{
   ((Run *)g->state)->record = true;
   return station_module().init(g);
}

static bool record_colliders(fw_game_t *g)
{
   if (!record_impacts(g))
      return false;
   station_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .key = FW_KEY_B, .action = -1});
   return ((Run *)g->state)->station.show_colliders;
}

static void impact_frame(fw_game_t *g, fw_frame_info_t info)
{
   check_network_available(g);
   Run *test = g->state;
   RelayRun *r = &test->station.shift.relay.encounter->run;
   bool opening = test->frame < OPENING;
   unsigned i = opening ? 0 : (test->frame - OPENING) / CLOSEUP;
   unsigned frame = opening ? test->frame : (test->frame - OPENING) % CLOSEUP;
   Minion *b = &test->station.habitat->animals[i];
   GibBurst *burst = &test->station.habitat->effects[i].visual;
   if (test->record)
   {
      char path[80];
      bool wires = test->station.show_colliders;
      snprintf(path, sizeof path, "%s/%04u.png", wires ? "colliders" : "impacts", test->frame);
      CHECK(readback(g->renderer, info, path));
   }
   if (!test->record && opening)
   {
      // Exercise the real keyboard binding before the shot and during flight.
      if (frame == 7 || frame == 52)
         press(SDL_SCANCODE_B);
      if (frame == 10 || frame == 55)
         CHECK(test->station.show_colliders == (frame == 10));
   }
   if (opening && frame < 26)
   {
      fw_vec3_t d = fw_sub(fw_vec3(-.43f, .46f, 6.18f), relay_camera(g, 1).eye);
      float t = frame / 25.f;
      t *= t * (3 - 2 * t);
      r->yaw = atan2f(d.x, -d.z) * t;
      r->pitch = atan2f(d.y, hypotf(d.x, d.z)) * t;
   }
   if (frame == (opening ? 31u : 17u))
   {
      CHECK(relay_sample_target(g, 1).value == b->id.value);
      SDL_Event press = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN};
      press.button.button = SDL_BUTTON_LEFT;
      press.button.down = true;
      SDL_PushEvent(&press);
      press.type = SDL_EVENT_MOUSE_BUTTON_UP;
      press.button.down = false;
      SDL_PushEvent(&press);
   }
   if (frame == (opening ? 32u : 18u))
   {
      FragmentBurst *effect = &test->station.habitat->effects[i];
      CHECK(b->struck == r->time.game_ticks && b->released && effect->active && effect->id.value);
      CHECK(burst->tick == GIB_HZ / FW_TICK_RATE && burst->count == GIB_CAPACITY);
      CHECK(burst->pieces[GIB_EYE].size == BURR_SCALE);
   }
   if (frame == 51)
   {
      CHECK(!test->station.show_colliders || test->collider_overlay);
      CHECK(b->released && burst->tick > 0 && r->hits == i + 1 && r->shots == r->hits);
      CHECK(r->room->living == 2 && test->station.shift.tickets == 0);
      CHECK(!fw_entity_lookup(g->entities, b->id).object);
      printf("Impact %u: %u physics steps, %u visible parts\n", i, burst->tick, info.parts_visible);
   }
   if (!opening && frame == CLOSEUP - 1)
   {
      unsigned below = 0, on_panel = 0;
      for (unsigned j = 0; j < burst->count; j++)
      {
         const Gib *p = burst->pieces + j;
         below += j < GIB_COUNT && p->pose.origin.y < .4f;
         on_panel += p->mesh == GIB_STAIN && p->pose.y.x > .99f && fabsf(p->pose.origin.x + 11.6515f) < .003f;
      }
      if (i == 1)
         CHECK(below > 0);
      if (i == 2)
         CHECK(on_panel > 0);
   }
   if (opening && frame == OPENING - 1)
   {
      station_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .action = PAUSE});
      unsigned frozen = burst->tick;
      station_module().fixed_update(g, fw_game_paused(g));
      CHECK(burst->tick == frozen);
      station_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .action = RESTART});
      CHECK(!b->struck && !b->released && burst->tick == 0 && !r->shots);
      test->tour = true;
      test->station.pacified = true;
   }
   if (++test->frame == OPENING + BURRLINGS * CLOSEUP)
   {
      Habitat *h = test->station.habitat;
      CHECK(h->effects[0].visual.tick == 2 * GIB_HZ);
      // Simulate the restore hook while a burst is active. The host cache
      // must be rebuilt even if the previous address is no longer valid.
      CHECK(fw_debris_stats(h->physics).bodies);
      Minion *actors = h->animals;
      h->animals = NULL;
      station_module().checkpoint_restored(g, test->station.shift.relay.encounter);
      CHECK(h->animals == actors && actors[i].released && !h->effects[i].active);
      CHECK(!fw_debris_stats(h->physics).bodies);
      puts("PASS  Carbine hits, pause, mid-burst restart, all four variants, progression unchanged");
      fw_game_exit(g, 0);
   }
}

// Separate the pieces at release in an orthographic view. Keep the same
// scale for every mesh, and measure the live collision shapes in centimetres.
static fw_camera_t sheet_camera(const fw_game_t *g, float alpha)
{
   (void)g;
   (void)alpha;
   return (fw_camera_t){.eye = {0, 4, 8}, .pitch = -.29f, .ortho_height = 1.38f};
}

static const unsigned sheet_order[GIB_COUNT] = {7, 2, 8, 0, 3, 5, 1, 4, 6};

static void arrange(fw_game_t *g)
{
   Run *test = g->state;
   Habitat *h = test->station.habitat;
   fw_debris_clear(h->physics);
   FragmentBurst *effect = &h->effects[test->frame];
   GibBurst *b = &effect->visual;
   const GibRig *rig = &test->station.rigs[test->frame];
   const float yaw = .54f;
   gibs_spawn_at(b, test->frame, (fw_vec3_t){0}, yaw, 0, (fw_vec3_t){0}, 1, rig->pivot);
   fw_view_t view = fw_game_play_view(g, 1);
   fw_vec3_t center = fw_add(view.camera.eye, fw_scale(view.forward, 2));
   for (int k = 0; k < GIB_COUNT; k++)
   {
      float x = (k % 3 - 1) * view.half_width * (2.f / 3);
      float y = (1 - k / 3 + .108f) * view.half_height * (2.f / 3);
      b->pieces[sheet_order[k]].pose.origin = fw_add(center, fw_add(fw_scale(view.right, x), fw_scale(view.up, y)));
   }
   CHECK(fragments_release(h->physics, effect, rig));
   // Crossing a uniform-block boundary must append a second pass, and a
   // rejected request must preserve the previously assembled chain.
   fw_debris_shape_t repeated[65];
   CHECK(fw_debris_shapes(h->physics, effect->id, repeated, 1) >= GIB_COUNT);
   // One wire record per box, independent of the artist's first helper.
   repeated[0].shape.type = FW_COLLIDER_BOX;
   repeated[0].shape.size = fw_vec3(.2f, .2f, .2f);
   for (unsigned i = 1; i < 65; ++i)
      repeated[i] = repeated[0];
   fw_frame_overlay_t probe = {0};
   CHECK(fw_renderer_collider_overlay(g->renderer, g->frame, &view, &probe, repeated, 65));
   CHECK(probe.post.count == 3);
   CHECK(!fw_renderer_collider_overlay(g->renderer, g->frame, &view, &probe, repeated, FW_DEBRIS_MAX_SHAPES + 1));
   CHECK(probe.post.count == 3);
}

static bool start_sheet(fw_game_t *g)
{
   if (!record_colliders(g))
      return false;
   ((Run *)g->state)->tour = true;
   arrange(g);
   return fw_window_capture(g->window, false);
}

static void sheet_scene(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Run *test = ctx->state;
   const Station *s = &test->station;
   const GibBurst *b = &s->habitat->effects[test->frame].visual;
   static const fw_environment_t env = {.atmosphere_tint = {.096f, .211f, .266f}};
   scene->environment = &env;
   fw_part_batch_t *parts = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, GIB_COUNT);
   for (unsigned i = 0; i < GIB_COUNT; i++)
      parts[i] = (fw_part_batch_t){.part = s->parts[test->frame][i], .poses = &b->pieces[i].pose, .count = 1};
   scene->parts = (fw_parts_t){parts, GIB_COUNT};
}

// Turn the inside of the husk and the back of the globe towards the camera.
// This uses the same meshes, material and resolve passes as a live breakup.
static bool start_tissue(fw_game_t *g)
{
   ((Run *)g->state)->tour = true;
   return station_module().init(g) && fw_window_capture(g->window, false);
}

static fw_camera_t tissue_camera(const fw_game_t *g, float alpha)
{
   const Run *test = g->state;
   (void)alpha;
   return (fw_camera_t){.eye = {0, 1, 3}, .ortho_height = test->frame == RAGWING ? .21f : .294f};
}

static void tissue_scene(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Run *test = ctx->state;
   const Station *s = &test->station;
   static const fw_environment_t env = {.atmosphere_tint = {.096f, .211f, .266f}};
   scene->environment = &env;
   fw_part_batch_t *parts = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, 3);
   fw_part_pose_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, 3);
   // Expose the cut during the bite and tip the tail away from the heart.
   static const struct
   {
      unsigned piece;
      float offset, yaw, pitch, flex;
   } wing[] = {{MAW_R, -.152f, 1.21f, 0, .42f}, {WING_HEART, -.019f, -.75f, 0, 0}, {ABDOMEN, .142f, .10f, .15f, .32f}};
   bool flying = test->frame == RAGWING;
   for (int i = 0; i < 3; i++)
   {
      unsigned piece = flying ? wing[i].piece : sheet_order[i];
      float yaw = flying ? wing[i].yaw : (float[]){-1.37f, 2.92f, 1.20f}[i];
      float pitch = flying ? wing[i].pitch : 0;
      poses[i] = (fw_part_pose_t){
          .origin = {flying ? wing[i].offset : (i - 1) * .211f, 1, 0},
          .x = {cosf(yaw), 0, -sinf(yaw)},
          .y = {sinf(yaw) * sinf(pitch), cosf(pitch), cosf(yaw) * sinf(pitch)},
          .z = {sinf(yaw) * cosf(pitch), -sinf(pitch), cosf(yaw) * cosf(pitch)},
          .weights = {flying ? wing[i].flex : 0}};
      parts[i] = (fw_part_batch_t){.part = s->parts[test->frame][piece], .poses = poses + i, .count = 1};
   }
   scene->parts = (fw_parts_t){parts, 3};
}

static void tissue_frame(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   char path[64];
   snprintf(path, sizeof path, "tissue-%u.png", test->frame);
   CHECK(readback(g->renderer, info, path));
   if (++test->frame == MINION_TYPES)
      fw_game_exit(g, 0);
}

static WeaponBuild sample_courier(unsigned index)
{
   return (WeaponBuild){.stage = (index / 4) % COURIER_FRAMES, .fitted = (1u << (index % 4)) - 1};
}

enum
{
   FRONTIER_VIEWS = 24,
   DRUM_VIEWS = 10
};

static fw_camera_t courier_camera(const fw_game_t *g, float alpha)
{
   (void)alpha;
   const Run *t = g->state;
   WeaponBuild c = sample_courier(t->frame);
   if (t->frontier)
      return (fw_camera_t){
          .eye = {0, 1, 3},
          .ortho_height = t->frame >= FRONTIER_VIEWS ? .082f : (float[]){.176f, .227f, .665f}[(t->frame / 4) % 3]};
   return (fw_camera_t){.eye = {0, 1, 3}, .ortho_height = (float[]){.249f, .274f, .456f, .566f}[c.stage]};
}
static void courier_scene(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Run *t = ctx->state;
   static const fw_environment_t env = {.atmosphere_tint = {.096f, .211f, .266f}};
   static const fw_environment_t neutral = {.atmosphere_tint = {.817f, .818f, .805f}};
   scene->environment = t->frontier ? &neutral : &env;
   WeaponBuild c = sample_courier(t->frame);
   unsigned half = t->frontier ? 12 : 16;
   if (t->frontier)
   {
      c.stage = (t->frame / 4) % FRONTIER_FRAMES;
      if (c.fitted & CAPACITY_FITTING)
         c.fitted |= frame_max(FRONTIER, c.stage) & CYLINDER_BITS;
   }
   float yaw = t->frame < half ? -1.71f : -1.04f, pitch = t->frame < half ? -.115f : -.32f;
   if (t->frontier)
   {
      yaw = t->frame < half ? 1.59f : 1.94f;
      pitch = t->frame < half ? -.025f : -.24f;
   }
   bool isolated = t->frontier && t->frame >= FRONTIER_VIEWS;
   if (isolated)
   {
      bool end_on = t->frame < FRONTIER_VIEWS + DRUM_VIEWS;
      yaw = end_on ? 3.14159265f : 2.52f;
      pitch = end_on ? 0 : -.21f;
   }
   fw_part_pose_t p = {
       .x = {cosf(yaw), -sinf(yaw) * sinf(pitch), -sinf(yaw) * cosf(pitch)},
       .y = {0, cosf(pitch), -sinf(pitch)},
       .z = {sinf(yaw), cosf(yaw) * sinf(pitch), cosf(yaw) * cosf(pitch)}};
   if (isolated)
   {
      // Photograph each cylinder at the same scale, including the long rifle drums.
      unsigned idx = (t->frame - FRONTIER_VIEWS) % DRUM_VIEWS;
      unsigned stage = idx < 6 ? idx / 3 : OUTRIDER, rank = idx - 3 * stage;
      const FrontierArt *a = &t->station.arsenal.frontier[stage];
      p.origin = fw_sub(fw_vec3(0, 1, 0), fw_part_point(p, a->axis[rank]));
      fw_part_pose_t *pose = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, 1);
      fw_part_batch_t *batch = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, 1);
      *pose = p;
      *batch = (fw_part_batch_t){.part = a->drum[rank], .poses = pose, .count = 1};
      scene->parts = (fw_parts_t){batch, 1};
      return;
   }
   fw_vec3_t center =
       fw_vec3(0, (float[]){-.065f, -.058f, -.084f, -.033f}[c.stage], -(float[]){.052f, .06f, .063f, .085f}[c.stage]);
   if (t->frontier)
      center = fw_vec3(0, (float[]){-.037f, -.047f, -.029f}[c.stage], -(float[]){.044f, .079f, .123f}[c.stage]);
   p.origin = fw_sub(fw_vec3(0, 1, 0), fw_part_point(p, center));
   if (t->frontier)
   {
      scene->parts =
          frontier_pose(t->station.arsenal.frontier, c, p, frontier_spec(c).rounds, 1, 0, 0, ctx->frame).parts;
      return;
   }
   if (t->frame >= 16 && c.stage < SHRIKE)
      p.origin.y += .011f;
   scene->parts = courier_pose(t->station.arsenal.courier, c, p, 0, 0, 0, ctx->frame).parts;
}
static bool start_frontier(fw_game_t *g)
{
   ((Run *)g->state)->frontier = true;
   return start_tissue(g);
}

static void courier_frame(fw_game_t *g, fw_frame_info_t info)
{
   Run *t = g->state;
   char path[64];
   snprintf(path, sizeof path, t->frontier ? "frontier-%02u.png" : "courier-%02u.png", t->frame);
   CHECK(readback(g->renderer, info, path));
   if (++t->frame == (t->frontier ? FRONTIER_VIEWS + 2 * DRUM_VIEWS : 32))
      fw_game_exit(g, 0);
}

static void sheet_frame(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Habitat *h = test->station.habitat;
   char path[80];
   snprintf(path, sizeof path, "colliders/sheet%u.png", test->frame);
   CHECK(test->collider_overlay && readback(g->renderer, info, path));
   snprintf(path, sizeof path, "colliders/sheet%u.txt", test->frame);
   FILE *f = fopen(path, "w");
   CHECK(f);
   fw_debris_shape_t shapes[GIB_COUNT * FW_SHAPES_PER_BODY];
   unsigned n = fw_debris_shapes(h->physics, h->effects[test->frame].id, shapes, GIB_COUNT * FW_SHAPES_PER_BODY);
   CHECK(n >= GIB_COUNT && n <= GIB_COUNT * FW_SHAPES_PER_BODY);
   for (unsigned k = 0; k < GIB_COUNT; k++)
      for (unsigned j = 0; j < n; ++j)
      {
         unsigned i = sheet_order[k];
         if (shapes[j].key != i)
            continue;
         const fw_shape_t *c = &shapes[j].shape;
         const char *name = "box";
         fw_vec3_t size;
         if (c->type == FW_COLLIDER_CONVEX)
         {
            name = "hull";
            const fw_vec3_t *points;
            unsigned count = fw_hull_vertices(c->convex.hull, &points);
            CHECK(count);
            fw_vec3_t lo = points[0], hi = points[0];
            for (unsigned v = 1; v < count; ++v)
            {
               lo = fw_vec3(fminf(lo.x, points[v].x), fminf(lo.y, points[v].y), fminf(lo.z, points[v].z));
               hi = fw_vec3(fmaxf(hi.x, points[v].x), fmaxf(hi.y, points[v].y), fmaxf(hi.z, points[v].z));
            }
            size = fw_scale(fw_sub(hi, lo), c->convex.scale);
         }
         else if (c->type == FW_COLLIDER_CAPSULE)
         {
            name = "capsule";
            size = fw_vec3(2 * c->capsule.radius, c->capsule.height, 2 * c->capsule.radius);
         }
         else if (c->type == FW_COLLIDER_SPHERE)
         {
            name = "sphere";
            size = fw_vec3(2 * c->radius, 2 * c->radius, 2 * c->radius);
         }
         else
            size = c->size;
         size = fw_scale(size, 100);
         fprintf(f, "%s %s %.1f %.1f %.1f\n", gib_names[i], name, size.x, size.y, size.z);
      }
   CHECK(!fclose(f));
   if (++test->frame == BURRLINGS)
      fw_game_exit(g, 0);
   else
      arrange(g);
}

static bool upper(fw_game_t *g)
{
   ((Run *)g->state)->gallery = true;
   return station_module().init(g);
}
static bool services(fw_game_t *g)
{
   ((Run *)g->state)->services = true;
   return station_module().init(g);
}
static void shoot_once(void)
{
   SDL_Event e = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN};
   e.button.button = SDL_BUTTON_LEFT;
   e.button.down = true;
   SDL_PushEvent(&e);
   e.type = SDL_EVENT_MOUSE_BUTTON_UP;
   e.button.down = false;
   SDL_PushEvent(&e);
}

static FILE *track_file;
static unsigned track_tick;
static void note_sound(const char *path, unsigned slot, float gain)
{
   fprintf(track_file, "%u %u %f %s\n", track_tick, slot, gain, path);
}

// Drive all four receivers with the real key bindings. Record fixed-clock
// game frames separately from the clean part turnarounds in --courier.
static void evolution_check(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   Loadout *k = &s->arsenal.kit;
   RelayEncounter *e = s->shift.relay.encounter;
   unsigned frame = test->frame++, stage = frame / 276, t = frame % 276;
   s->pacified = true;
   if (!frame)
   {
      for (unsigned i = 0; i < e->level.warden_count; ++i)
         if (e->level.wardens[i].room == e->run.room)
            CHECK(relay_defeat(e, e->level.wardens + i));
      test->record = SDL_getenv("SHIFT_COURIER_PREVIEW") != NULL;
      if (test->record)
      {
         track_file = fopen("evolution/cues.txt", "w");
         CHECK(track_file);
         s->sounds.record = note_sound;
      }
      s->shift.tickets = 0;
      press(SDL_SCANCODE_5);
   }
   if (frame == 14)
      press(SDL_SCANCODE_Y);
   if (frame == 17)
   {
      CHECK(!k->courier.fitted && !k->salvage && !s->shift.tickets);
      s->shift.tickets = 8;
      k->salvage = 4;
   }
   track_tick = frame + 1;
   if (frame < 1104 && (test->record || t == 18 || t == 56 || t == 127 || t == 169 || t == 220 || t == 246))
   {
      char path[80];
      snprintf(path, sizeof path, test->record ? "evolution/%04u.png" : "step-%04u.png", frame);
      CHECK(readback(g->renderer, info, path));
   }
   if (stage < COURIER_FRAMES)
   {
      if (t == 18)
      {
         CHECK(k->slot == SIDEARM && k->courier.stage == stage && k->courier.fitted == 0);
         CHECK(k->weapons[SIDEARM].ammo == weapon_capacity(k, SIDEARM));
         press(SDL_SCANCODE_I);
      }
      if (t == 56 || t == 84 || t == 112)
         press(SDL_SCANCODE_Y);
      if (t == 68 || t == 96 || t == 124)
      {
         unsigned fitted = (1u << ((t - 68) / 28 + 1)) - 1;
         CHECK(k->courier.fitted == fitted && k->inspecting);
         CHECK(k->weapons[SIDEARM].ammo == weapon_capacity(k, SIDEARM));
      }
      if (t == 126 && stage == WREN)
         CHECK(k->salvage == 1 && s->shift.tickets == 8);
      if (t == 142)
         press(SDL_SCANCODE_I);
      if (t == 170)
         shoot_once();
      if (t == 181)
      {
         CHECK(k->weapons[SIDEARM].ammo + 1 == weapon_capacity(k, SIDEARM));
         CHECK(e->run.shots == stage + 1);
         CHECK(k->weapons[SIDEARM].gun.action_ticks == courier_spec(k->courier).cycle);
      }
      if (t == 190)
         press(SDL_SCANCODE_R);
      if (t == 194)
      {
         CHECK(k->reload_ticks && k->feed == BOX);
         press(SDL_SCANCODE_Y);
      }
      if (t == 209)
         CHECK(k->courier.stage == stage && k->courier.fitted == FITTED);
      return;
   }
   if (frame == 1104)
   {
      CHECK(k->courier.stage == OSPREY && k->courier.fitted == FITTED && !k->reload_ticks);
      CHECK(!k->salvage && !s->shift.tickets);
      if (test->record)
      {
         s->sounds.record = NULL;
         fclose(track_file);
      }
      press(SDL_SCANCODE_F1);
   }
   if (frame == 1108)
   {
      CHECK(s->lab.active && k->courier.stage == OSPREY && k->courier.fitted == FITTED);
      CHECK(frame_set(k, WREN, 0));
      press(SDL_SCANCODE_T);
      press(SDL_SCANCODE_Y);
   }
   if (frame == 1112)
   {
      CHECK(k->courier.fitted == LONG_BARREL && s->shift.tickets == 4);
      press(SDL_SCANCODE_Y);
      press(SDL_SCANCODE_Y);
      press(SDL_SCANCODE_R);
   }
   if (frame == 1117)
   {
      CHECK(k->reload_ticks && frame_ready(SIDEARM, k->courier));
      press(SDL_SCANCODE_1);
   }
   if (frame == 1120)
      press(SDL_SCANCODE_5);
   if (frame == 1180)
   {
      CHECK(!k->reload_ticks && k->courier.stage == WREN && frame_ready(SIDEARM, k->courier));
      k->weapons[SIDEARM].ammo = 0;
   }
   if (frame == 1185)
      CHECK(k->reload_ticks && k->courier.stage == WREN);
   if (frame == 1254)
   {
      CHECK(!k->reload_ticks && k->courier.stage == KESTREL && k->weapons[SIDEARM].ammo == 15);
      press(SDL_SCANCODE_F1);
   }
   if (frame == 1258)
   {
      CHECK(
          !s->lab.active && k->slot == SIDEARM && k->courier.stage == OSPREY && k->courier.fitted == FITTED &&
          k->weapons[SIDEARM].ammo == 48);
      puts("PASS  Courier fittings, inspect, ammo, three discrete swaps, reload cancellation and F1 restore");
      fw_game_exit(g, 0);
   }
}

// Fixed-tick footage doubles as an input test of all three frames.
static void frontier_run(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   Loadout *k = &s->arsenal.kit;
   RelayEncounter *e = s->shift.relay.encounter;
   unsigned frame = test->frame++, stage = frame / 360, t = frame % 360;
   s->pacified = true;
   if (!frame)
   {
      for (unsigned i = 0; i < e->level.warden_count; i++)
         if (e->level.wardens[i].room == e->run.room)
            CHECK(relay_defeat(e, e->level.wardens + i));
      test->record = SDL_getenv("SHIFT_FRONTIER_PREVIEW") != NULL;
      if (test->record)
      {
         track_file = fopen("frontier/cues.txt", "w");
         CHECK(track_file);
         s->sounds.record = note_sound;
      }
      k->salvage = 0;
      s->shift.tickets = 0;
      press(SDL_SCANCODE_9);
   }
   if (frame == 14)
      press(SDL_SCANCODE_Y);
   if (frame == 17)
   {
      CHECK(!k->frontier.fitted);
      k->salvage = 9;
      s->shift.tickets = 4;
   }
   track_tick = frame + 1;
   if (stage < FRONTIER_FRAMES)
   {
      if (test->record || t == 18 || t == 52 || t == 139 || t == 178 || t == 183 || t == 196 || t == 282 || t == 308 ||
          t == 328)
      {
         char path[80];
         snprintf(path, sizeof path, test->record ? "frontier/%04u.png" : "wheel-%04u.png", frame);
         CHECK(readback(g->renderer, info, path));
      }
      WeaponBuild c = k->frontier;
      FrameSpec spec = frontier_spec(c);
      Weapon *w = k->weapons + FRONTIER;
      if (t == 18)
      {
         CHECK(k->slot == FRONTIER && c.stage == stage && !c.fitted && w->ammo == spec.rounds);
         press(SDL_SCANCODE_I);
      }
      unsigned installs = spec.extra + 2;
      for (unsigned j = 0; j < installs; ++j)
      {
         if (t == 53 + 20 * j)
            press(SDL_SCANCODE_Y);
         if (t == 60 + 20 * j)
         {
            unsigned level = j < spec.extra ? j + 1 : spec.extra;
            CHECK(cylinder_rank(c) == level && k->inspecting && w->ammo == spec.rounds);
            CHECK(w->ammo == 3 + stage * 3 + level);
            CHECK((unsigned)__builtin_popcount(c.fitted) == j + 1);
         }
      }
      if (t == 151)
         press(SDL_SCANCODE_I);
      if (t == 181 || t == 220)
         shoot_once();
      // Each shot drives the hands back first, then lifts the muzzle.
      // Check both shots on the live clock, including the grip upgrade.
      if (t == 182 || t == 221)
         CHECK(k->motion.rear.x > .02f && k->motion.rise.x > 0);
      if (t == 184 || t == 223)
      {
         CHECK(k->motion.rear.x < k->motion.rear.previous);
         CHECK(k->motion.rise.x > (stage == OUTRIDER ? .055f : .08f) && k->motion.rise.x < .16f);
      }
      if (t == 201 || t == 240)
         CHECK(fabsf(k->motion.rise.x) < .01f && fabsf(k->motion.rear.x) < .001f);
      if (t == 249)
      {
         CHECK(w->ammo + 2 == spec.rounds && w->gun.action_ticks == spec.cycle);
         CHECK(e->run.shots == 2 * (stage + 1));
      }
      if (t == 259)
         press(SDL_SCANCODE_R);
      if (stage == OUTRIDER && t == 301)
         CHECK(k->reload_ticks && w->ammo == spec.rounds - 1);
      if (stage == OUTRIDER && t == 329)
         CHECK(k->reload_ticks && w->ammo == spec.rounds);
      if (t == 280)
         CHECK(k->reload_ticks && k->feed == (stage == OUTRIDER ? GATE : CYLINDER) && c.stage == stage);
      return;
   }
   if (frame == 1080)
   {
      CHECK(!k->salvage && !s->shift.tickets && !k->reload_ticks && k->weapons[FRONTIER].ammo == 12);
      CHECK(
          k->frontier.stage == OUTRIDER && k->frontier.fitted == frame_max(FRONTIER, k->frontier.stage) &&
          !k->courier.fitted);
      CHECK(s->sounds.next[FX_LEVER] && s->sounds.next[FX_INDEX]);
      if (test->record)
      {
         s->sounds.record = NULL;
         fclose(track_file);
      }
      press(SDL_SCANCODE_F1);
   }
   if (frame == 1085)
   {
      CHECK(s->lab.active && frame_set(k, PILGRIM, 0));
      press(SDL_SCANCODE_T);
      press(SDL_SCANCODE_Y);
   }
   if (frame == 1089)
   {
      CHECK(k->frontier.fitted == LONG_BARREL && s->shift.tickets == 4);
      press(SDL_SCANCODE_Y);
      press(SDL_SCANCODE_Y);
      press(SDL_SCANCODE_Y);
      press(SDL_SCANCODE_R);
   }
   if (frame == 1093)
   {
      CHECK(k->reload_ticks && frame_ready(FRONTIER, k->frontier));
      press(SDL_SCANCODE_5);
   }
   if (frame == 1112)
   {
      CHECK(k->slot == SIDEARM && !k->courier.fitted && !k->reload_ticks);
      press(SDL_SCANCODE_Y);
      press(SDL_SCANCODE_9);
   }
   if (frame == 1130)
   {
      CHECK(
          k->slot == FRONTIER && k->courier.fitted == CAPACITY_FITTING &&
          k->frontier.fitted == frame_max(FRONTIER, k->frontier.stage));
      k->weapons[FRONTIER].ammo = 0;
   }
   if (frame == 1134)
      CHECK(k->frontier.stage == PILGRIM && k->reload_ticks);
   if (frame == 1225)
   {
      CHECK(k->frontier.stage == MARSHAL && !k->frontier.fitted && k->weapons[FRONTIER].ammo == 6);
      CHECK(frame_set(k, OUTRIDER, frame_max(FRONTIER, OUTRIDER)));
      k->weapons[FRONTIER].ammo = 5;
      press(SDL_SCANCODE_R);
   }
   if (frame == 1265)
   {
      CHECK(k->reload_ticks && k->weapons[FRONTIER].ammo == 6);
      press(SDL_SCANCODE_5);
   }
   if (frame == 1282)
   {
      CHECK(!k->reload_ticks && k->weapons[FRONTIER].ammo == 6);
      press(SDL_SCANCODE_9);
   }
   if (frame == 1298)
   {
      CHECK(!k->reload_ticks && k->weapons[FRONTIER].ammo == 6);
      press(SDL_SCANCODE_F1);
   }
   if (frame == 1303)
   {
      CHECK(
          !s->lab.active && k->frontier.stage == OUTRIDER &&
          k->frontier.fitted == frame_max(FRONTIER, k->frontier.stage) && k->weapons[FRONTIER].ammo == 12 &&
          !k->courier.fitted);
      puts(
          "PASS  Frontier fittings, firing, two evolutions, capacity, reload cancellation, slot isolation and F1 "
          "restore");
      fw_game_exit(g, 0);
   }
}

// Use the actual player camera and mouse events. The optional recording is
// taken before the HUD. Every sound and physics change runs on the fixed clock.
static void freight_check(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   RelayRun *r = &s->shift.relay.encounter->run;
   Freight *f = &s->habitat->freight;
   unsigned frame = test->frame++;
   s->pacified = true;
   if (frame == 0)
   {
      test->record = SDL_getenv("SHIFT_STOCK_PREVIEW") != NULL;
      if (test->record)
      {
         track_file = fopen("stock/cues.txt", "w");
         CHECK(track_file);
         s->sounds.record = note_sound;
      }
      // Keep the shooting lane free while measuring the displacement of each load.
      RelayEncounter *e = s->shift.relay.encounter;
      for (unsigned i = 0; i < e->level.warden_count; i++)
         if (e->level.wardens[i].room == r->room)
            CHECK(relay_defeat(e, e->level.wardens + i));
   }
   track_tick = frame + 1;
   if (test->record && frame < 540)
   {
      char path[64];
      snprintf(path, sizeof path, "stock/%04u.png", frame);
      CHECK(readback(g->renderer, info, path));
   }
   if (frame == 543)
   {
      CHECK(s->lab.active && f->count == 5);
      press(SDL_SCANCODE_F1);
      return;
   }
   CHECK(f->count == 39);
   unsigned drum = 0, crate = 0, reel = 0;
   for (unsigned i = 0; i < f->count; i++)
   {
      const Cargo *c = &f->items[i];
      if (c->type == DRUM && f->bases[i].z > 5)
         drum = i;
      if (c->type == CRATE && f->bases[i].z > 7)
         crate = i;
      if (c->type == REEL && f->bases[i].z > -1)
         reel = i;
      if (frame == 34)
      {
         fw_vec3_t p = fw_entity_position(g->entities, c->id);
         fw_vec3_t d = fw_sub(p, f->bases[i]);
         if (hypotf(d.x, d.z) > .08f || d.y < .1f || d.y > .53f)
            fprintf(
                stderr,
                "Unstable freight %u type %d base %.2f %.2f %.2f delta %.2f %.2f %.2f\n",
                i,
                c->type,
                f->bases[i].x,
                f->bases[i].y,
                f->bases[i].z,
                d.x,
                d.y,
                d.z);
         CHECK(hypotf(d.x, d.z) < .08f && d.y > .1f && d.y < .53f);
      }
   }
   fw_entity_id_t barrel = f->items[drum].id, box = f->items[crate].id;
   fw_vec3_t at = frame < 92    ? minion_center(s->habitat->animals)
                  : frame < 195 ? fw_entity_position(g->entities, barrel)
                  : frame < 286 ? fw_entity_position(g->entities, box)
                                : minion_center(s->habitat->animals + 5);
   // Smooth turns stop before firing so recoil and barrel motion are visible.
   unsigned start = frame < 92 ? 3 : frame < 195 ? 92 : frame < 286 ? 195 : 286;
   unsigned end = frame < 92 ? 38 : frame < 195 ? 127 : frame < 286 ? 236 : 338;
   if (frame >= start && frame <= end)
   {
      fw_vec3_t d = fw_sub(at, relay_camera(g, 1).eye);
      float blend = fminf(1, 3.f / (end + 1 - frame));
      r->yaw += (atan2f(d.x, -d.z) - r->yaw) * blend;
      r->pitch += (atan2f(d.y, hypotf(d.x, d.z)) - r->pitch) * blend;
   }
   if (frame == 42 || frame == 130 || frame == 240 || frame == 416)
   {
      fw_entity_id_t target = frame == 42    ? s->habitat->animals[0].id
                              : frame == 130 ? barrel
                              : frame == 240 ? box
                                             : s->habitat->animals[5].id;
      CHECK(relay_sample_target(g, 1).value == target.value);
      shoot_once();
   }
   if (frame == 43)
      CHECK(s->habitat->animals[0].released && s->sounds.next[FX_BURST] == 1);
   if (frame == 166)
      CHECK(s->sounds.next[FX_STEEL] && fw_entity_position(g->entities, barrel).z < f->bases[drum].z - .35f);
   if (frame == 275)
   {
      CHECK(s->sounds.next[FX_WOOD] && fw_entity_position(g->entities, box).z < f->bases[crate].z - .25f);
      CHECK(r->hits == 1 && r->shots == 3 && s->arsenal.kit.salvage == 1);
      press(SDL_SCANCODE_R);
   }
   if (frame == 370)
      press(SDL_SCANCODE_2);
   if (frame == 450)
      press(SDL_SCANCODE_R);
   if (frame == 540)
   {
      if (test->record)
      {
         s->sounds.record = NULL;
         CHECK(!fclose(track_file));
      }
      CHECK(s->habitat->animals[5].released && r->shots == 4 && r->hits == 2);
      CHECK(s->arsenal.kit.salvage == 2);
      freight_blast(g, fw_add(f->bases[reel], fw_vec3(0, .3f, .7f)), 2.5f);
   }
   if (frame == 542)
   {
      CHECK(fw_entity_velocity(g->entities, f->items[reel].id).z < -.5f);
      press(SDL_SCANCODE_ESCAPE);
      press(SDL_SCANCODE_F1);
   }
   if (frame == 544)
   {
      CHECK(fw_game_paused(g) && !s->lab.active);
      for (unsigned i = 0; i < f->count; i++)
      {
         fw_body_pose_t before = s->lab.saved.cargo[i].pose, after = fw_entity_pose(g->entities, f->items[i].id, 1);
         fw_vec3_t d = fw_sub(before.position, after.position);
         float dot = 0;
         for (int j = 0; j < 4; j++)
            dot += before.rotation[j] * after.rotation[j];
         CHECK(fw_dot(d, d) < .0001f && fabsf(dot) > .999f);
      }
      press(SDL_SCANCODE_R);
   }
   if (frame == 548)
   {
      CHECK(!r->shots && fabsf(fw_entity_position(g->entities, barrel).z - f->bases[drum].z) < .02f);
      // Walk directly into the drum. Its rigid body must also react without firing.
      r->yaw = .35f;
      key(SDL_SCANCODE_W, true);
   }
   if (frame == 601)
   {
      key(SDL_SCANCODE_W, false);
      CHECK(fw_entity_position(g->entities, barrel).z < f->bases[drum].z - .32f);
      puts("PASS  Stable freight, shots, blast, F1 pose restore, restart and player push");
      fw_game_exit(g, 0);
   }
}

// Capture real fixed ticks through the same keyboard, camera and combat path.
// Readback precedes the HUD. Leave captions and overlays out of the footage.
static void showcase(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   RelayRun *r = &s->shift.relay.encounter->run;
   unsigned frame = test->frame++;
   char path[64];
   snprintf(path, sizeof path, "show/%04u.png", frame);
   CHECK(readback(g->renderer, info, path));
   if (frame == 24)
      press(SDL_SCANCODE_2);
   if (frame == 113 || frame == 176 || frame == 335 || frame == 412 || frame == 546 || frame == 666 || frame == 758 ||
       frame == 842)
      shoot_once();
   if (frame == 186 || frame == 564 || frame == 681)
      press(SDL_SCANCODE_R);
   if (frame == 275)
      press(SDL_SCANCODE_F1);
   if (frame == 294 || frame == 368)
   {
      Loadout *k = &s->arsenal.kit;
      CHECK(arsenal_tune(k, (wk_levels_t){{frame == 294 ? 2 : 5, frame == 294 ? 2 : 5}}, r->time.game_ticks));
   }
   if (frame == 429)
      key(SDL_SCANCODE_W, true);
   if (frame == 440)
      press(SDL_SCANCODE_SPACE);
   if (frame == 476)
      key(SDL_SCANCODE_W, false);
   if (frame == 495)
      press(SDL_SCANCODE_4);
   if (frame == 519)
      CHECK(arsenal_tune(&s->arsenal.kit, (wk_levels_t){{5, 4, 4}}, r->time.game_ticks));
   if (frame == 646)
      press(SDL_SCANCODE_1);
   if (frame == 737)
      press(SDL_SCANCODE_7);
   if (frame == 809)
      press(SDL_SCANCODE_8);
   if (frame == 904)
      press(SDL_SCANCODE_F1);
   if (frame == 940)
   {
      CHECK(!s->lab.active);
      puts("PASS  Gameplay reel with weapon cycles and F1 return");
      fw_game_exit(g, 0);
      return;
   }
   int target = frame < 125                   ? 0
                : frame < 181                 ? 5
                : frame >= 293 && frame < 350 ? 0
                : frame >= 370 && frame < 428 ? 1
                                              : -1;
   float pitch = -.075f, yaw = 0;
   if (target >= 0)
   {
      Minion *b = s->habitat->animals + target;
      if (b->struck)
         return;
      fw_vec3_t d = fw_sub(minion_center(b), relay_camera(g, 1).eye);
      pitch = atan2f(d.y, hypotf(d.x, d.z));
      yaw = atan2f(d.x, -d.z);
   }
   if (frame < 28)
      return;
   SDL_Event ev = {.type = SDL_EVENT_MOUSE_MOTION};
   ev.motion.xrel = remainderf(yaw - r->yaw, 6.283185f) * .17f / .0023f;
   ev.motion.yrel = (r->pitch - pitch) * .17f / .0023f;
   SDL_PushEvent(&ev);
}

// Orbit the real platform spawn, shoot it and inspect the debris.
// Then enter the shed through F1 and let a live Ragwing make one complete pass.
static fw_camera_t flight_camera(const fw_game_t *g, float alpha)
{
   const Run *test = g->state;
   if (test->frame >= 210)
      return relay_camera(g, alpha);
   const Minion *m = test->station.habitat->animals + 6;
   float u = fminf(1, test->frame / 100.f);
   float back = fminf(1, fmaxf(0, ((float)test->frame - 93) / 37));
   back *= back * (3 - 2 * back);
   float angle = -.75f + .83f * u * (2 - u);
   float radius = 1.67f - .43f * u + back * 2.72f;
   fw_vec3_t eye = fw_add(m->feet, fw_vec3(radius * sinf(angle), .46f - .31f * u - .31f * back, radius * cosf(angle)));
   fw_vec3_t d = fw_sub(fw_add(m->feet, fw_vec3(0, .233f - .99f * back, 0)), eye);
   return (fw_camera_t){
       .eye = eye, .yaw = atan2f(d.x, -d.z), .pitch = atan2f(d.y, hypotf(d.x, d.z)), .vertical_fov = .759f};
}

static bool flight_start(fw_game_t *g)
{
   Run *test = g->state;
   test->tour = true;
   test->station.pacified = true;
   return station_module().init(g);
}

static bool flight_record(fw_game_t *g)
{
   ((Run *)g->state)->record = true;
   return flight_start(g);
}

static void flight_check(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   RelayRun *r = &s->shift.relay.encounter->run;
   unsigned frame = test->frame++;
   Minion *pack = s->habitat->animals, *b = pack + (frame < 210 ? 6 : 0);
   if (test->record && (frame < 208 || (frame >= 220 && frame <= 433) || (frame >= 438 && frame < 634)))
   {
      char path[80];
      snprintf(path, sizeof path, "flight/%04u.png", frame < 208 ? frame : frame < 434 ? frame - 12 : frame - 16);
      CHECK(readback(g->renderer, info, path));
   }
   if (frame == 94)
   {
      CHECK(b->breed == RAGWING && relay_sample_target(g, 1).value == b->id.value);
      shoot_once();
   }
   if (frame == 95 || frame == 351)
   {
      const FragmentBurst *burst = &s->habitat->effects[b - pack];
      CHECK(b->struck == r->time.game_ticks && b->released && burst->active && burst->id.value);
      CHECK(burst->visual.tick == GIB_HZ / FW_TICK_RATE);
      CHECK(!s->shift.relay.audio || s->sounds.clips[FX_BURST][0]);
      unsigned blood = 0;
      for (unsigned j = GIB_COUNT; j < burst->visual.count; j++)
      {
         const Gib *gib = &burst->visual.pieces[j];
         blood += gib->mesh == GIB_BLOOD || gib->mesh == GIB_SPURT;
      }
      CHECK(blood == 2 * (GIB_DROPS + GIB_JETS));
      CHECK(burst->visual.pieces[SAIL_L].pose.weights[0] > 0);
   }
   if (frame == 110)
   {
      const FragmentBurst *burst = s->habitat->effects + 6;
      CHECK(r->hits == 1 && b->released && burst->active && burst->id.value);
      fw_debris_stats_t stats = fw_debris_stats(s->habitat->physics);
      unsigned shapes = 0;
      const GibRig *rig = &s->rigs[RAGWING];
      for (unsigned i = 0; i < GIB_COUNT; i++)
      {
         shapes += rig->count[i];
         CHECK(rig->count[i] && rig->shapes[i][0].type == (i == GIB_EYE ? FW_COLLIDER_SPHERE : FW_COLLIDER_CAPSULE));
      }
      CHECK(stats.bodies == GIB_COUNT && stats.shapes == shapes && shapes > GIB_COUNT);
      if (!test->record)
         press(SDL_SCANCODE_B);
   }
   if (frame == 120 && !test->record)
   {
      CHECK(s->show_colliders && test->collider_overlay);
      press(SDL_SCANCODE_B);
   }
   if (frame == 180)
   {
      const GibBurst *burst = &s->habitat->effects[6].visual;
      unsigned stains = 0;
      for (unsigned j = GIB_COUNT; j < burst->count; j++)
         stains += burst->pieces[j].mesh == GIB_STAIN;
      CHECK(stains && burst->pieces[GIB_EYE].pose.origin.y < .6f);
   }
   if (frame == 208)
   {
      test->tour = false;
      press(SDL_SCANCODE_F1);
   }
   if (frame == 212)
   {
      CHECK(s->lab.active && pack[4].breed == RAGWING && !pack[4].released);
      press(SDL_SCANCODE_LEFT);
      press(SDL_SCANCODE_LEFT);
      press(SDL_SCANCODE_RETURN);
   }
   if (frame == 218)
   {
      CHECK(!b->released && b->breed == RAGWING && pack[1].released);
      press(SDL_SCANCODE_UP);
      press(SDL_SCANCODE_RIGHT);
      press(SDL_SCANCODE_RETURN);
   }
   if (frame >= 220 && frame < 375 && !b->struck)
   {
      fw_vec3_t d = fw_sub(fw_add(b->feet, fw_vec3(0, .22f, 0)), relay_camera(g, 1).eye);
      r->yaw += .21f * remainderf(atan2f(d.x, -d.z) - r->yaw, 6.2831853f);
      r->pitch += .21f * (atan2f(d.y, hypotf(d.x, d.z)) - r->pitch);
      if (b->behavior == WINDUP)
         test->step |= 1;
      if (b->behavior == LEAP)
         test->step |= 2;
      if (b->behavior == RECOVER && r->health == 86)
         test->step |= 4;
      if (frame >= 350 && relay_sample_target(g, 1).value == b->id.value)
         shoot_once();
   }
   if (frame == 389)
   {
      CHECK(test->step == 7 && r->health == 86 && b->released && r->hits == 1);
      CHECK(s->habitat->effects[0].id.value);
   }
   if (frame == 434)
   {
      press(SDL_SCANCODE_DOWN);
      press(SDL_SCANCODE_RIGHT);
      press(SDL_SCANCODE_RETURN);
   }
   if (frame >= 438 && frame < 634)
   {
      unsigned threats = 0;
      for (unsigned i = 0; i < 3; i++)
      {
         CHECK(pack[i].breed == RAGWING && !pack[i].released);
         threats += pack[i].behavior == WINDUP || pack[i].behavior == LEAP;
      }
      CHECK(threats <= 1);
      if (threats)
         test->step |= 8;
   }
   if (frame == 634)
      press(SDL_SCANCODE_F1);
   if (frame == 638)
   {
      CHECK(test->step == 15 && !s->lab.active && pack[6].released && r->health == 100 && r->hits == 1);
      puts("PASS  Ragwing targeting, same-tick breakup, colliders, double spray, dive, staggered flight and F1 return");
      fw_game_exit(g, 0);
   }
}

static void point_slider(const Station *s, Uint32 type, float x, float y)
{
   SDL_Event ev = {.type = type};
   float scale = s->shift.relay.hud.scale;
   if (type == SDL_EVENT_MOUSE_MOTION)
   {
      ev.motion.x = x * scale;
      ev.motion.y = y * scale;
      ev.motion.xrel = 45;
   }
   else
   {
      ev.button.x = x * scale;
      ev.button.y = y * scale;
      ev.button.button = SDL_BUTTON_LEFT;
      ev.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
   }
   CHECK(SDL_PushEvent(&ev));
}

typedef struct SnapshotProbe
{
   uint64_t hash, bytes;
   unsigned packets;
   bool last;
} SnapshotProbe;
static bool snapshot_packet(void *context, const void *data, size_t size)
{
   SnapshotProbe *p = context;
   const uint8_t *bytes = data;
   CHECK(!p->last && size >= 16 && size <= 1024 && bytes[0] == 'F' && bytes[1] == 'S');
   for (size_t i = 0; i < size; ++i) p->hash = (p->hash ^ bytes[i]) * UINT64_C(1099511628211);
   p->last = bytes[3];
   p->bytes += size + 17;
   ++p->packets;
   return true;
}
static SnapshotProbe snapshot_probe(fw_game_t *g)
{
   fw_alloc_tmp_t scratch = fw_alloc_tmp_begin(g->frame);
   SnapshotProbe p = {.hash = UINT64_C(14695981039346656037)};
   fw_snapshot_writer_t w;
   fw_snapshot_begin(&w, fw_game_completed_ticks(g));
   w.observe = snapshot_packet;
   w.context = &p;
   fw_game_network_sample_t out;
   CHECK(station_network_snapshot(g, &w) && fw_snapshot_finish(&w, &out));
   CHECK(p.last && p.packets == out.messages && p.bytes == out.bytes);
   fw_alloc_tmp_end(&scratch);
   return p;
}
static void snapshot_check(fw_game_t *g)
{
   Station *s = g->state;
   Station before = *s;
   SnapshotProbe a = snapshot_probe(g), b = snapshot_probe(g);
   CHECK(a.hash == b.hash && a.bytes == b.bytes && a.bytes > 1000);
   CHECK(!memcmp(&before, s, sizeof before));
   s->arsenal.kit.weapons[0].ammo++;
   SnapshotProbe inventory = snapshot_probe(g);
   CHECK(inventory.hash != a.hash && inventory.bytes == a.bytes);
   --s->arsenal.kit.weapons[0].ammo;
   int health = s->shift.relay.encounter->run.health;
   s->shift.relay.encounter->run.health--;
   CHECK(snapshot_probe(g).hash != a.hash);
   s->shift.relay.encounter->run.health = health;
   FragmentBurst *effect = s->habitat->effects;
   FragmentBurst previous = *effect;
   // Physics fragments use -INFINITY to mean there is no artificial floor.
   *effect = (FragmentBurst){.active = true, .visual = {.count = 1, .ground = -INFINITY}};
   SnapshotProbe particles = snapshot_probe(g);
   CHECK(particles.bytes > a.bytes);
   CHECK(effect->visual.ground == -INFINITY); // Sampling never normalizes live state.
   effect->visual.ground = 0;
   SnapshotProbe floor = snapshot_probe(g);
   CHECK(floor.bytes == particles.bytes && floor.hash != particles.hash);
   effect->visual.ground = -INFINITY;
   CHECK(snapshot_probe(g).hash == particles.hash);
   *effect = previous;
   CHECK(snapshot_probe(g).hash == a.hash);
   printf("PASS  Full offline snapshot: %llu bytes, %u messages; inventory, health, effects and read-only sampling\n",
          (unsigned long long)a.bytes, a.packets);
}

static void snapshot_menu_check(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   switch (test->frame++)
   {
      case 0: CHECK(fw_game_tap_key(g, FW_KEY_F11)); break;
      case 1: fw_renderer_capture_next(g->renderer, true); break;
      case 2:
         snapshot_check(g);
         CHECK(readback(g->renderer, info, SDL_getenv("FW_SNAPSHOT_CAPTURE")));
         puts("PASS  F11 full-snapshot panel presented offscreen");
         fw_game_exit(g, 0);
         break;
   }
}

static void menu_check(fw_game_t *g, fw_frame_info_t info)
{
   (void)info;
   Run *test = g->state;
   Station *s = &test->station;
   Relay *r = &s->shift.relay;
   GameMenu *m = &s->menu;
   unsigned frame = test->frame++;
   if (frame < 26 && frame != 24)
      CHECK(fw_game_paused(g) && r->menu && !fw_window_captured(g->window));
   switch (frame)
   {
      case 18:
         snapshot_check(g);
         CHECK(m->title && m->page == HOME && !r->encounter->run.time.game_ticks);
         if (SDL_getenv("SHIFT_MENU_PREVIEW"))
            SDL_Delay(2400);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_RETURN);
         break;
      case 19:
         CHECK(m->page == DEVELOPER);
         if (SDL_getenv("SHIFT_MENU_PREVIEW"))
            SDL_Delay(2400);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_DOWN, 160, 307);
         point_slider(s, SDL_EVENT_MOUSE_MOTION, 520, 333);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_UP, 520, 333);
         break;
      case 20:
         CHECK(s->shift.grain.value[0] == 250 && m->nav.pressed == -1);
         press(SDL_SCANCODE_ESCAPE);
         break;
      case 21:
         CHECK(m->page == HOME && !memcmp(&s->shift.grain, &grain_defaults, sizeof grain_defaults));
         press(SDL_SCANCODE_RETURN);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_LEFT);
         break;
      case 22:
         CHECK(m->page == DEVELOPER && s->shift.grain.value[1] == 99);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_DOWN, 346, 528);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_UP, 346, 528);
         break;
      case 23:
         CHECK(m->page == HOME && s->shift.grain.value[1] == 99);
         press(SDL_SCANCODE_F1);
         break;
      case 24:
         CHECK(s->lab.active && !fw_game_paused(g));
         press(SDL_SCANCODE_F1);
         break;
      case 25:
         CHECK(m->title && !s->lab.active && s->shift.grain.value[1] == 99);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 26:
         CHECK(!m->title && !r->menu && !fw_game_paused(g) && s->shift.scenery.district == SALTWORKS);
         press(SDL_SCANCODE_ESCAPE);
         break;
      case 27:
         CHECK(r->menu && fw_game_paused(g));
         press(SDL_SCANCODE_LEFT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 28:
         CHECK(
             !r->menu && !fw_game_paused(g) && fw_window_captured(g->window) && s->shift.scenery.district == SALTWORKS);
         CHECK(!r->encounter->run.shots);
         puts("PASS  Title, live Developer drag, rollback, apply, test shed, district, pause and resume");
         fw_game_exit(g, 0);
         break;
   }
}

// Hold the camera, simulation and clock still. GPU readback precedes the
// HUD, so changing only a label cannot satisfy these comparisons.
static void grain_check(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   unsigned *v = s->shift.grain.value;
   unsigned frame = test->frame++;
   if (frame == 1)
   {
      press(SDL_SCANCODE_F1);
      press(SDL_SCANCODE_G);
   }
   // Local shadows fade in over 100 ms of presentation time after the shed
   // loads, even with a frozen simulation. Settle them before the baseline.
   if (frame == 3)
      SDL_Delay(120);
   if (frame < 4)
      return;
   uint64_t image = readback(g->renderer, info, NULL);
   if (frame <= 10)
      CHECK(s->lab.tuning && !fw_window_captured(g->window) && !s->shift.relay.encounter->run.pending_shot);
   switch (frame)
   {
      case 4:
         test->grain_default = image;
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_DOWN, 178, 112);
         break;
      case 5:
         CHECK(v[GRAIN_SIZE] == 145 && image != test->grain_previous);
         point_slider(s, SDL_EVENT_MOUSE_MOTION, 390, 165);
         break;
      case 6:
         CHECK(v[GRAIN_SIZE] == 250 && image != test->grain_previous);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_UP, 390, 165);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_DOWN, 48, 176);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_UP, 48, 176);
         break;
      case 7:
         CHECK(!v[GRAIN_INTENSITY] && image != test->grain_previous);
         press(SDL_SCANCODE_BACKSPACE);
         break;
      case 8:
         CHECK(image == test->grain_default);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_DOWN, 48, 240);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_UP, 48, 240);
         break;
      case 9:
         CHECK(v[GRAIN_FALLOFF] == 3 && image != test->grain_default);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_DOWN, 88, 305);
         point_slider(s, SDL_EVENT_MOUSE_BUTTON_UP, 88, 305);
         break;
      case 10:
         CHECK(image == test->grain_default);
         press(SDL_SCANCODE_UP);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_G);
         break;
      case 11:
         CHECK(!s->lab.tuning && fw_window_captured(g->window) && v[GRAIN_INTENSITY] == 101);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 12:
         CHECK(s->lab.map == 1 && v[GRAIN_INTENSITY] == 101);
         press(SDL_SCANCODE_G);
         press(SDL_SCANCODE_F1);
         break;
      case 13:
         CHECK(!s->lab.active && fw_window_captured(g->window) && v[GRAIN_INTENSITY] == 101);
         puts("PASS  Live grain sliders, drag limits, shader changes, defaults, map switch and F1 return");
         fw_game_exit(g, 0);
         break;
   }
   test->grain_previous = image;
}

static void shed_check(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   RelayEncounter *e = s->shift.relay.encounter;
   RelayRun *r = &e->run;
   Loadout *k = &s->arsenal.kit;
   Workshop *lab = &s->lab;
   unsigned frame = test->frame++;
   switch (frame)
   {
      case 3:
         shoot_once();
         break;
      case 6:
         CHECK(r->shots == 1 && k->weapons[FORGE].ammo == 9);
         press(SDL_SCANCODE_F1);
         break;
      case 9:
         CHECK(lab->active && !lab->map && !strcmp(r->room->name, "Test shed") && s->pacified);
         CHECK(!r->shots && s->shift.tickets == 4);
         CHECK(readback(g->renderer, info, "shed.png"));
         if (SDL_getenv("SHIFT_HOLD_SHED"))
         {
            printf("SHED READY\n");
            fflush(stdout);
            SDL_Delay(1700);
         }
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 12:
         CHECK(!s->habitat->animals[0].released && s->habitat->animals[1].released);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 15:
         CHECK(k->slot == SHOTGUN);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_RETURN);
         break;
      case 18:
         CHECK(k->weapons[SHOTGUN].gun.levels.rank[0] == 1);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_RETURN);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 21:
         CHECK(s->shift.tickets == 5 && r->health == 60);
         press(SDL_SCANCODE_DOWN);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 30:
         r->pitch = .005f;
         shoot_once();
         break;
      case 47:
         CHECK(lab->rings > 0 && lab->bulls > 0);
         CHECK(!s->pacified && s->habitat->animals[0].behavior == CHASING);
         CHECK(readback(g->renderer, info, "shed-chase.png"));
         press(SDL_SCANCODE_TAB);
         break;
      case 50:
         CHECK(lab->hidden);
         press(SDL_SCANCODE_TAB);
         press(SDL_SCANCODE_UP);
         press(SDL_SCANCODE_UP);
         press(SDL_SCANCODE_UP);
         press(SDL_SCANCODE_UP);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 54:
      case 58:
      case 62:
         CHECK(lab->active && lab->map == 1 + (frame - 54) / 4);
         CHECK(!strcmp(r->room->name, (frame == 54 ? "Platform 12" : frame == 58 ? "Turbine Hall" : "Freight Quay")));
         CHECK(k->slot == SHOTGUN && k->weapons[SHOTGUN].gun.levels.rank[0] == 1);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 66:
      case 70:
      case 74:
         CHECK(lab->active && lab->map == 4 + (frame - 66) / 4);
         CHECK(s->shift.scenery.district == lab->map - 3 && e->level.room_count == 5);
         CHECK(!strcmp(r->room->name, destinations[s->shift.scenery.district].name));
         CHECK(k->slot == SHOTGUN && k->weapons[SHOTGUN].gun.levels.rank[0] == 1);
         press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 78:
         CHECK(lab->active && !lab->map);
         press(SDL_SCANCODE_UP);
         for (unsigned i = 0; i < 4; i++)
            press(SDL_SCANCODE_RIGHT);
         press(SDL_SCANCODE_RETURN);
         break;
      case 82:
         CHECK(r->room->living == 1 && s->habitat->animals[0].released);
         press(SDL_SCANCODE_F1);
         break;
      case 87:
         CHECK(!lab->active && !s->pacified && r->health == 100 && !s->shift.tickets);
         CHECK(r->shots == 1 && k->weapons[FORGE].ammo == 9 && k->slot == FORGE);
         CHECK(k->weapons[SHOTGUN].gun.levels.rank[0] == 0 && r->time.game_ticks < 20);
         CHECK(e->level.room_count == 3 && r->room->living == 2 && !s->habitat->animals[0].released);
         CHECK(fabsf(fw_entity_position(g->entities, r->player).z - 9.35f) < .05f);
         press(SDL_SCANCODE_ESCAPE);
         break;
      case 90:
         CHECK(fw_game_paused(g));
         press(SDL_SCANCODE_F1);
         break;
      case 93:
         CHECK(lab->active && !fw_game_paused(g));
         press(SDL_SCANCODE_F1);
         break;
      case 96:
         CHECK(!lab->active && fw_game_paused(g) && s->shift.relay.menu);
         press(SDL_SCANCODE_RIGHT);
         break;
      case 99:
         CHECK(s->selection == SALTWORKS && s->shift.scenery.district == SECOND_SHIFT);
         press(SDL_SCANCODE_R);
         break;
      case 102:
         CHECK(!fw_game_paused(g) && s->shift.scenery.district == SALTWORKS && !s->lab.active);
         CHECK(!s->shift.tickets && r->hits == 0 && e->level.room_count == 5);
         press(SDL_SCANCODE_F1);
         break;
      case 105:
         CHECK(lab->active && !lab->map && !strcmp(r->room->name, "Test shed"));
         press(SDL_SCANCODE_F1);
         break;
      case 108:
         CHECK(!lab->active && !fw_game_paused(g) && s->shift.scenery.district == SALTWORKS);
         CHECK(!strcmp(r->room->name, "Saltworks") && s->habitat->animals[0].breed == 2);
         puts("PASS  F1, pack, single, Inspector, AI, items, guns, ranks, map starts, paused and live return");
         fw_game_exit(g, 0);
         break;
   }
}

static void check_cylinder(fw_game_t *g, const FrontierArt *art, WeaponBuild build)
{
   fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
   fw_part_pose_t root = {.x = {1, 0, 0}, .y = {0, 1, 0}, .z = {0, 0, 1}};
   const FrontierArt *a = art + build.stage;
   unsigned size = frontier_spec(build).rounds, rank = cylinder_rank(build);
   float angle = 6.2831853f / size;
   for (unsigned spent = 0; spent <= size; spent++)
   {
      unsigned ammo = size - spent;
      fw_parts_t p = frontier_pose(art, build, root, ammo, 1, 0, 0, g->frame).parts;
      const fw_part_batch_t *wheel = p.batches + 3;
      CHECK(wheel->part == a->drum[rank]);
      CHECK(fabsf(wheel->poses->x.x - cosf(angle * spent)) < 1e-5f);
      CHECK(fabsf(wheel->poses->x.y - sinf(angle * spent)) < 1e-5f);
      if (build.stage == OUTRIDER)
      {
         const fw_part_batch_t *last = p.batches + p.count - 1;
         if (ammo)
         {
            CHECK(last->part == a->round && last->count == ammo);
            fw_vec3_t delta = fw_sub(last->poses->origin, a->chamber[rank]);
            CHECK(fw_dot(delta, delta) < 1e-10f);
         }
         else
            CHECK(last->part != a->round);
      }
   }
   if (build.stage == OUTRIDER)
   {
      // Track a single round from the hand into the drum on the exact seat tick.
      float duration = GATE_IN + GATE_FEED + GATE_OUT;
      float r0 = frontier_feed_phase(GATE_IN + GATE_SEAT - .001f, duration);
      float r1 = frontier_feed_phase(GATE_IN + GATE_SEAT, duration);
      fw_parts_t before = frontier_pose(art, build, root, size - 1, 1, r0, 0, g->frame).parts;
      fw_parts_t after = frontier_pose(art, build, root, size, 1, r1, 0, g->frame).parts;
      CHECK(before.count == after.count + 1);
      const fw_part_batch_t *hand = before.batches + before.count - 2, *full = after.batches + after.count - 1;
      CHECK(hand->part == a->round && hand->count == 1 && full->part == a->round && full->count == size);
      fw_vec3_t delta = fw_sub(hand->poses->origin, full->poses->origin);
      CHECK(fw_dot(delta, delta) < 1e-10f);
   }
   else
   {
      fw_parts_t inspect = frontier_pose(art, build, root, size, 1, 0, 1, g->frame).parts;
      fw_part_pose_t swing = inspect.batches[3].poses[0];
      fw_vec3_t delta = fw_sub(fw_part_point(swing, a->hinge), a->hinge);
      CHECK(fw_dot(delta, delta) < 1e-10f && fw_part_point(swing, a->axis[rank]).x < -.02f);
      CHECK(inspect.batches[4].part == a->rounds[rank] && inspect.batches[4].poses->x.y == swing.x.y);
      fw_parts_t eject = frontier_pose(art, build, root, 0, 1, .34f, 0, g->frame).parts;
      const fw_part_batch_t *last = eject.batches + eject.count - 1;
      CHECK(last->part == a->spent && last->count == size);
   }
   fw_alloc_tmp_end(&tmp);
}

static void configurations(fw_game_t *g)
{
   Station *s = g->state;
   Loadout *k = &s->arsenal.kit;
   Loadout saved = *k;
   RelayRun *r = &s->shift.relay.encounter->run;
   uint64_t tick = r->time.game_ticks;
   r->time.game_ticks = 200;
   unsigned count = 0, forms = 0;
   fw_view_t view = fw_game_play_view(g, 1);
   for (unsigned slot = 0; slot < SLOTS; slot++)
   {
      unsigned seen = 0;
      k->slot = slot;
      wk_state_t *w = &k->weapons[slot].gun;
      unsigned combinations = slot == FRONTIER ? 40 : slot == SIDEARM ? COURIER_FRAMES * 8 : 1296u;
      for (unsigned combo = 0; combo < combinations; combo++)
      {
         unsigned v = combo;
         wk_levels_t levels = {0};
         for (unsigned j = 0; j < 4; j++, v /= 6)
            levels.rank[j] = v % 6;
         if (stepped(slot))
         {
            k->reload_ticks = 0;
            if (slot == FRONTIER)
            {
               // Each of ten cylinder sizes with all four barrel/accessory choices.
               unsigned stage = (combo / 4 < 6) ? combo / 12 : OUTRIDER;
               unsigned rank = combo / 4 - stage * 3;
               CHECK(frame_set(k, stage, cylinder_fittings(rank) | ((combo % 4) << 1)));
               CHECK(weapon_capacity(k, slot) == 3 + combo / 4);
               if (combo % 4 == 0)
                  check_cylinder(g, s->arsenal.frontier, k->frontier);
            }
            else
               CHECK(frame_set(k, combo / 8, combo % 8));
            WeaponBuild c = weapon_build(k, slot);
            w->action_ticks = frame_spec(slot, c).cycle;
            seen |= 1u << c.stage;
         }
         else
         {
            if (!wk_equip(w, weapon_names[slot], levels))
               continue;
            wk_result_t result;
            CHECK(wk_begin(w, 195, &result));
            seen |= 1u << result.form;
         }
         // Cover firing, contact, follow-through, walking, flight, a
         // partially open action, magazine removal and seating a round.
         for (unsigned mode = 0; mode < 8; mode++)
         {
            fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
            k->reload_ticks = mode >= 4 && slot != MELEE ? 75 : 0;
            k->reload = 200 - (unsigned[]){0, 0, 0, 0, 11, 32, 44, 57}[mode];
            w->action_start = 200 - (unsigned[]){
                                        1,
                                        w->action_ticks * 2 / 5,
                                        w->action_ticks * 3 / 5,
                                        w->action_ticks * 4 / 5,
                                        90,
                                        slot == THROWABLE ? 36 : 90,
                                        90,
                                        90}[mode];
            k->motion.walk.x = k->motion.walk.previous = mode ? 0 : 1;
            k->motion.air.x = k->motion.air.previous = mode == 1 ? 1 : 0;
            fw_frame_overlay_t out = {0};
            unsigned quads = s->shift.relay.hud.count;
            arsenal_overlay(g, &view, &out);
            s->shift.relay.hud.count = quads;
            CHECK(out.parts.count >= 4);
            if (slot == FRONTIER)
            {
               WeaponBuild c = k->frontier;
               const FrontierArt *a = s->arsenal.frontier + c.stage;
               const fw_part_batch_t *b = out.parts.batches;
               CHECK(b[0].part == s->arsenal.hands[c.stage == OUTRIDER ? OUTRIDER_GRIP : PILGRIM_GRIP]);
               CHECK(b[3].part == s->arsenal.hands[COURIER_SUPPORT]);
               unsigned parts = 8 + !!(c.fitted & FITTING);
               CHECK(out.parts.count >= 6 + parts);
               unsigned start = 6;
               while (start < out.parts.count && b[start].part != a->body)
                  ++start;
               CHECK(start + parts <= out.parts.count);
               const fw_part_batch_t *gun = b + start;
               CHECK(
                   gun[0].part == a->body && gun[1].part == a->action &&
                   gun[2].part == a->tube[!!(c.fitted & LONG_BARREL)]);
               unsigned cap = cylinder_rank(c);
               CHECK(gun[3].part == a->drum[cap]);
               if (c.stage == OUTRIDER)
               {
                  CHECK(gun[4].part == a->gate && gun[7].part == a->lever);
                  const fw_part_batch_t *loaded = b + out.parts.count - 1;
                  CHECK(loaded->part == a->round && loaded->count == k->weapons[slot].ammo);
                  fw_part_pose_t drum = gun[3].poses[0], root = gun[0].poses[0];
                  fw_vec3_t delta = fw_sub(fw_part_point(drum, a->axis[cap]), fw_part_point(root, a->axis[cap]));
                  CHECK(fw_dot(delta, delta) < 1e-10f);
                  if (mode == 1)
                     CHECK(fw_dot(drum.x, root.x) < .999f * fw_dot(root.x, root.x));
                  if (mode == 3)
                     CHECK(fw_dot(drum.x, root.x) > .999f * fw_dot(root.x, root.x));
               }
               else
                  CHECK(gun[4].part == a->rounds[cap] && gun[7].part == a->crane);
               CHECK(gun[5].part == a->hammer && gun[6].part == a->trigger);
               if (c.fitted & FITTING)
                  CHECK(gun[parts - 1].part == a->kit);
               fw_vec3_t grip = fw_part_point(gun[c.stage == OUTRIDER ? 7 : 0].poses[0], a->grip);
               fw_vec3_t d = fw_sub(b[0].poses[0].origin, grip);
               CHECK(fw_dot(d, d) < 1e-10f);
               if (mode == 6 && c.stage != OUTRIDER)
               {
                  fw_vec3_t hold = fw_part_point(gun[4].poses[0], a->hold[cap]);
                  d = fw_sub(b[3].poses[0].origin, hold);
                  CHECK(fw_dot(d, d) < 1e-10f);
               }
            }
            if (slot == SIDEARM)
            {
               CHECK(out.parts.count >= 10);
               WeaponBuild c = k->courier;
               const CourierArt *a = s->arsenal.courier + c.stage;
               const fw_part_batch_t *gun = out.parts.batches + out.parts.count - ((c.fitted & FITTING) ? 5 : 4);
               CHECK(gun[0].part == a->body && gun[1].part == a->action);
               CHECK(gun[2].part == a->tube[!!(c.fitted & LONG_BARREL)]);
               CHECK(gun[3].part == a->mag[!!(c.fitted & CAPACITY_FITTING)]);
               if (c.fitted & FITTING)
                  CHECK(gun[4].part == a->kit);
               // Verify the sockets after animation and scaling, including
               // both magazine lengths while the magazine is detached.
               const fw_part_batch_t *arms = out.parts.batches;
               CHECK(arms[0].part == s->arsenal.hands[COURIER_GRIP]);
               CHECK(arms[3].part == s->arsenal.hands[COURIER_SUPPORT]);
               fw_vec3_t grip = fw_part_point(gun[0].poses[0], a->grip);
               fw_vec3_t delta = fw_sub(arms[0].poses[0].origin, grip);
               CHECK(fw_dot(delta, delta) < 1e-10f);
               fw_part_pose_t right = arms[0].poses[0], left = arms[3].poses[0];
               CHECK((c.stage == WREN) == (right.weights[s->arsenal.deep] == 0));
               if (mode == 5 || mode == 6)
                  CHECK(right.weights[s->arsenal.clear] == 1 && right.weights[s->arsenal.squeeze] == 0);
               if (mode < 4)
               {
                  fw_vec3_t support = c.stage < SHRIKE ? grip : fw_part_point(gun[0].poses[0], a->support);
                  delta = fw_sub(left.origin, support);
                  CHECK(fw_dot(delta, delta) < 1e-10f);
                  CHECK(left.weights[s->arsenal.brace] == (c.stage < SHRIKE ? 1.f : 0.f));
               }
               else if (mode == 5 || mode == 6)
               {
                  fw_vec3_t hold = fw_part_point(gun[3].poses[0], a->hold[!!(c.fitted & CAPACITY_FITTING)]);
                  delta = fw_sub(left.origin, hold);
                  CHECK(fw_dot(delta, delta) < 1e-10f && left.weights[s->arsenal.clasp] == 1.f);
               }
            }
            for (unsigned j = 0; j < out.parts.count; j++)
            {
               const fw_part_batch_t *batch = &out.parts.batches[j];
               CHECK(batch->part && batch->count);
               for (unsigned m = 0; m < batch->count; m++)
               {
                  const fw_part_pose_t *p = batch->poses + m;
                  float sum = 0;
                  for (unsigned q = 0; q < FW_PART_WEIGHTS; q++)
                  {
                     CHECK(p->weights[q] >= 0 && p->weights[q] <= 1);
                     sum += p->weights[q];
                  }
                  // Depth and thumb motion are independent of the index finger.
                  if (batch->part == s->arsenal.hands[COURIER_GRIP])
                     sum -= p->weights[s->arsenal.deep];
                  if (batch->part == s->arsenal.hands[PILGRIM_GRIP])
                     sum -= p->weights[s->arsenal.cock];
                  if (batch->part == s->arsenal.hands[GRIP] || batch->part == s->arsenal.hands[CRADLE] ||
                      batch->part == s->arsenal.hands[COURIER_GRIP] || batch->part == s->arsenal.hands[PILGRIM_GRIP] ||
                      batch->part == s->arsenal.hands[OUTRIDER_GRIP] ||
                      batch->part == s->arsenal.hands[COURIER_SUPPORT])
                     CHECK(sum <= 1.0001f);
                  if (batch->part == s->arsenal.hands[SLEEVE] || batch->part == s->arsenal.hands[COURIER_SLEEVE])
                     CHECK(fabsf(fw_dot(p->z, p->z) - .81f) < .0001f);
                  CHECK(
                      isfinite(fw_dot(p->origin, p->origin)) && fw_dot(p->x, p->x) > 0 && fw_dot(p->y, p->y) > 0 &&
                      fw_dot(p->z, p->z) > 0);
               }
            }
            fw_alloc_tmp_end(&tmp);
         }
         count++;
      }
      forms += __builtin_popcount(seen);
   }
   *k = saved;
   r->time.game_ticks = tick;
   printf("Checked %u rank combinations across %u forms\n", count, forms);
   CHECK(count == 5544 && forms == 47);
}
static void bench(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   Station *s = &test->station;
   s->pacified = true;
   Loadout *k = &s->arsenal.kit;
   RelayRun *r = &s->shift.relay.encounter->run;
   unsigned frame = test->frame++, slot = frame / 154, t = frame % 154;
   if (!frame)
   {
      configurations(g);
      CHECK(s->sounds.mixer);
      for (unsigned i = 0; i < FX_COUNT; i++)
         CHECK(s->sounds.clips[i][0]);
   }
   if (t == 0)
      press(SDL_SCANCODE_1 + slot);
   if (t == 16)
   {
      CHECK(k->slot == slot);
      SDL_Event e = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN};
      e.button.button = SDL_BUTTON_LEFT;
      e.button.down = true;
      SDL_PushEvent(&e);
      e.type = SDL_EVENT_MOUSE_BUTTON_UP;
      e.button.down = false;
      SDL_PushEvent(&e);
   }
   if (t == 21)
   {
      CHECK(r->shots == slot + 1);
      wk_result_t v = {0};
      if (!stepped(slot))
         CHECK(wk_resolve(&k->weapons[slot].gun, &v));
      CHECK(s->sounds.next[shot_cue(k, &v)] > 0);
   }
   if (t == 52)
      press(SDL_SCANCODE_R);
   if (t == 60 && slot != MELEE)
      CHECK(k->reload_ticks);
   if (t == 145)
      CHECK(!k->reload_ticks && k->weapons[slot].ammo == weapon_capacity(k, slot));
   if (t == 16 || t == 23 || t == 82 || t == 150)
   {
      char path[80];
      snprintf(path, sizeof path, "pose-%u-%u.png", slot, t);
      CHECK(readback(g->renderer, info, path));
   }
   if (t == 138 && stepped(slot))
      CHECK(frame_set(k, frame_count(slot) - 1, frame_max(slot, frame_count(slot) - 1)));
   else if (t == 138)
   {
      wk_state_t *gun = &k->weapons[slot].gun;
      wk_levels_t levels = {0};
      for (unsigned i = 0; wk_axis(gun->recipe, i); i++)
         levels.rank[i] = 5;
      CHECK(arsenal_tune(k, levels, r->time.game_ticks));
   }
   if (test->frame == 154 * SLOTS)
   {
      CHECK(
          s->sounds.next[FX_SEAT] && s->sounds.next[FX_BOLT] && s->sounds.next[FX_SHELLS] &&
          s->sounds.next[FX_CYLINDER]);
      CHECK(s->sounds.next[FX_BLAST] && s->sounds.next[FX_SWING]);
      puts("PASS  All weapon keys, trigger, ammunition, reload, retargeting and sound cues");
      fw_game_exit(g, 0);
   }
}

static void hunt(fw_game_t *g, fw_frame_info_t info)
{
   (void)info;
   Run *test = g->state;
   Station *s = &test->station;
   RelayRun *r = &s->shift.relay.encounter->run;
   Minion *pack = s->habitat->animals;
   if (pack[0].feet.z > 6.4f && pack[0].behavior == CHASING)
      test->step |= 1;
   if (pack[4].behavior == VAULT && pack[4].feet.y > .36f)
      test->step |= 2;
   if (pack[4].feet.z > 4.8f && pack[4].feet.y < .08f)
      test->step |= 4;
   if (pack[0].behavior == LEAP && pack[0].bit)
      test->step |= 8;
   if (++test->frame % 60 == 0)
      printf(
          "tick %u, checks %u, HP %d, trunk %.2f %.2f %.2f state %d\n",
          test->frame,
          test->step,
          r->health,
          pack[4].feet.x,
          pack[4].feet.y,
          pack[4].feet.z,
          pack[4].behavior);
   if (test->frame == 220)
   {
      CHECK(test->step == 15 && r->health >= 70 && r->health <= 90);
      station_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .action = PAUSE});
      fw_vec3_t at = pack[0].feet;
      station_module().fixed_update(g, fw_game_paused(g));
      CHECK(pack[0].feet.z == at.z);
      station_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .action = RESTART});
      CHECK(pack[0].behavior == WATCHING && r->health == 100 && pack[0].feet.z == 6.18f);
      puts("PASS  Pursuit, trunk clearance, pounce, damage cooldown, pause and restart");
      fw_game_exit(g, 0);
   }
}
static fw_vec3_t feet_of(fw_vec3_t center)
{
   return fw_add(center, fw_vec3(0, -.9f, 0));
}

// Follow the baked navigation mesh with real movement and firing input. Probe
// the optional service wing before leaving its junction for the next encounter.
static void district_frame(fw_game_t *g, fw_frame_info_t info)
{
   (void)info;
   Run *test = g->state;
   Station *s = &test->station;
   RelayEncounter *e = s->shift.relay.encounter;
   RelayRun *r = &e->run;
   fw_vec3_t p = feet_of(fw_entity_position(g->entities, r->player));
   if (!test->frame)
   {
      CHECK(s->shift.scenery.district && e->level.room_count == 5);
      CHECK(!strcmp(e->level.start->name, destinations[s->shift.scenery.district].name));
      test->walker = fw_entity_attach_navigation(g->entities, r->player);
      CHECK(test->walker);
      unsigned mask = 0;
      for (unsigned i = 0; i < ROOSTS; i++)
      {
         const Minion *b = &s->habitat->animals[i];
         mask |= 1u << b->breed;
         if (b->breed == RAGWING)
            continue;
         fw_ray_hit_t h = fw_physics_ray_fixed(e->world, fw_add(b->feet, fw_vec3(0, .5f, 0)), fw_vec3(0, -1, 0), .65f);
         if (!h.body || fabsf(h.distance - .5f) > .09f)
            fprintf(stderr, "Bad ground for %u at %.2f %.2f %.2f\\n", i, b->feet.x, b->feet.y, b->feet.z);
         CHECK(h.body && fabsf(h.distance - .5f) < .09f);
      }
      CHECK(mask == (1 << MINION_TYPES) - 1);
   }
   CHECK(++test->frame < 5200 && r->phase != DOWN);
   if (r->phase == ESCAPED)
   {
      CHECK(r->upgrade && r->hits && s->shift.phone == CALL_PLACED && r->room == e->level.exit);
      for (unsigned i = 0; i < e->level.room_count; i++)
         CHECK(e->level.rooms[i].visited && !e->level.rooms[i].living);
      printf(
          "PASS  %s, %u ticks, %u hits, %d HP, core, Night Call and extraction\n",
          e->level.start->name,
          test->frame,
          r->hits,
          r->health);
      fw_game_exit(g, 0);
      return;
   }
   if (r->phase == FIT_CORE)
   {
      press(SDL_SCANCODE_LEFT);
      return;
   }
   fw_vec3_t goal = feet_of(r->room->reward.center);
   if (r->phase == FIGHT)
   {
      for (unsigned i = 0; i < e->level.warden_count; i++)
      {
         Warden *w = &e->level.wardens[i];
         if (w->room == r->room && w->health > 0)
         {
            goal = feet_of(fw_entity_position(g->entities, w->id));
            break;
         }
      }
   }
   if (r->phase == ADVANCE)
   {
      float distance = INFINITY;
      for (unsigned i = 0; i < e->level.room_count; i++)
      {
         const RelayRoom *next = e->level.rooms + i;
         fw_vec3_t delta = fw_sub(next->entry.center, r->room->gate.center);
         if (next->visited || fw_dot(delta, delta) >= distance)
            continue;
         distance = fw_dot(delta, delta);
         goal = next->entry.center;
         goal.y -= 1.12f;
      }
      CHECK(distance < 150);
      unsigned visited = 0;
      for (unsigned i = 0; i < e->level.room_count; i++)
         visited += e->level.rooms[i].visited;
      unsigned junction = s->shift.scenery.district == NIGHT_MAIL ? 2 : 4;
      if (visited == junction && s->shift.phone == IDLE_PHONE)
      {
         goal = fw_add(s->shift.scenery.phone, fw_vec3(0, 0, 1.16f));
         if (hypotf(p.x - goal.x, p.z - goal.z) < .22f)
            press(SDL_SCANCODE_E);
      }
   }
   fw_vec3_t step = goal;
   fw_nav_set_goal(test->walker, goal);
   fw_nav_begin_tick(e->map.navigation, 8);
   fw_nav_status_t status = fw_nav_waypoint(e->map.navigation, test->walker, p, &step);
   if (test->frame % 200 == 1 || status >= FW_NAV_BLOCKED)
   {
      printf(
          "%u %s phase %u  %.2f %.2f %.2f  waypoint %.2f %.2f %.2f  goal %.2f %.2f %.2f  nav %d HP %d\n",
          test->frame,
          r->room->name,
          r->phase,
          p.x,
          p.y,
          p.z,
          step.x,
          step.y,
          step.z,
          goal.x,
          goal.y,
          goal.z,
          status,
          r->health);
      fflush(stdout);
   }
   CHECK(status != FW_NAV_LIMIT && status != FW_NAV_UNREACHABLE);
   walk_and_shoot(g, step.x - p.x, step.z - p.z, hypotf(step.x - p.x, step.z - p.z) > .11f);
}

static const View postcards[DISTRICTS][5] = {
    [SALTWORKS] =
        {{"intake", {-6.7f, 2.43f, 7.3f}, .53f, -.07f},
         {"spillway", {-9.1f, 3.8f, -20.6f}, .48f, -.365f},
         {"sluice", {.24f, -1.62f, -31.6f}, .38f, .064f},
         {"citadel", {11.45f, 3.58f, -60.71f}, -.65f, -.35f},
         {"filters", {-6.04f, 2.8f, -102}, .68f, -.15f}},
    [KILN_ROW] =
        {{"kiln", {6.7f, 2.31f, 8.26f}, -.69f, .003f},
         {"blast", {-5.76f, 4.3f, -19.8f}, .38f, .092f},
         {"anneal", {19.93f, 4.13f, -28.25f}, 1.47f, .04f},
         {"crucible", {48.1f, 2.f, -34.8f}, 2.34f, .02f},
         {"slag", {52, 2.14f, -47.6f}, .31f, -.003f}},
    [NIGHT_MAIL] = {
        {"departure", {3.2f, 1.76f, 8.46f}, -.34f, .12f},
        {"sort", {6.08f, 1.84f, -19.67f}, -.72f, .067f},
        {"letters", {-20, 5, -27.6f}, -1.66f, .02f},
        {"bridge", {-32.1f, 4.78f, -48.23f}, .32f, .24f},
        {"arrival", {-32.24f, 2, -76.3f}, .25f, .115f}}};

static fw_camera_t district_camera(const fw_game_t *g, float alpha)
{
   const Run *test = g->state;
   if (!test->frame)
      return relay_camera(g, alpha);
   View v = postcards[test->station.shift.scenery.district][test->frame - 1];
   return (fw_camera_t){.eye = v.eye, .yaw = v.yaw, .pitch = v.pitch, .vertical_fov = 1.05f};
}

static void district_capture(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   District d = test->station.shift.scenery.district;
   char path[80];
   snprintf(path, sizeof path, "%s.png", test->frame ? postcards[d][test->frame - 1].name : destinations[d].slug);
   CHECK(readback(g->renderer, info, path));
   test->tour = true;
   if (++test->frame > SDL_arraysize(postcards[d]))
      fw_game_exit(g, 0);
}

// Three short tracking shots per seed, using the game's normal animated
// models, sky and post passes. Hold combat while the camera leaves the player.
enum
{
   TRACK = 64
};
static const Shot tracks[DISTRICTS][3] = {
    [SALTWORKS] =
        {{{-11, 5.6f, -19.9f}, {-6.1f, 2.5f, -24.1f}, .58f, .37f, -.32f, -.13f, 116},
         {{-.63f, -1.58f, -32}, {1.3f, -1.66f, -36.81f}, .29f, -.21f, .22f, .25f, 55},
         {{12.7f, 4.64f, -62.47f}, {8.07f, 2.29f, -65.4f}, -.64f, -.43f, -.39f, -.18f, 185}},
    [KILN_ROW] =
        {{{4.25f, 1.57f, 8.14f}, {.31f, 2.18f, 5.14f}, -.57f, -.23f, .14f, .13f, 72},
         {{-5.56f, 4.15f, -19.51f}, {-3.96f, 4.75f, -20.47f}, .45f, .12f, .13f, -.045f, 83},
         {{48.42f, 2.58f, -34.72f}, {50.26f, 1.48f, -35.41f}, 2.34f, 2.51f, .01f, .12f, 93}},
    [NIGHT_MAIL] = {
        {{3.76f, 2.45f, 9.24f}, {-.23f, 1.48f, 6.54f}, -.45f, -.14f, .01f, .13f, 41},
        {{6.08f, 1.86f, -19.67f}, {1.8f, 2.8f, -23.2f}, -.64f, -.16f, .13f, -.055f, 211},
        {{-32.2f, 4.07f, -48.3f}, {-29.34f, 4.64f, -50.94f}, .41f, .085f, .239f, .17f, 97}}};

static const Shot *tracking(const Run *test)
{
   return &tracks[test->station.shift.scenery.district][test->frame / TRACK];
}

static void track_time(fw_game_t *g, bool paused)
{
   (void)paused;
   Run *test = g->state;
   test->tour = true;
   test->station.shift.relay.encounter->run.time.game_ticks = tracking(test)->tick + 2 * (test->frame % TRACK);
}

static fw_camera_t track_camera(const fw_game_t *g, float alpha)
{
   (void)alpha;
   const Run *test = g->state;
   const Shot *v = tracking(test);
   float t = (test->frame % TRACK) / (TRACK - 1.f);
   t = t * (.75f + .75f * t - .5f * t * t);
   return (fw_camera_t){
       .eye = fw_lerp(v->first, v->last, t),
       .yaw = v->yaw0 + (v->yaw1 - v->yaw0) * t,
       .pitch = v->pitch0 + (v->pitch1 - v->pitch0) * t,
       .vertical_fov = 1.03f};
}

static void track_frame(fw_game_t *g, fw_frame_info_t info)
{
   Run *test = g->state;
   unsigned d = test->station.shift.scenery.district;
   unsigned length = TRACK * SDL_arraysize(tracks[d]);
   char path[80];
   snprintf(path, sizeof path, "district-tour/%04u.png", (d - 1) * length + test->frame);
   CHECK(readback(g->renderer, info, path));
   if (++test->frame == length)
      fw_game_exit(g, 0);
}

int main(int argc, char **argv)
{
   RelayOptions options = {.seed = 1219, .map_path = SHIFT_MAP};
   bool stock = argc > 1 && !strcmp(argv[1], "--stock");
   bool preview = false;
   fw_game_config_t cfg = stock ? relay_config() : station_config(options.map_path);
   cfg.fixed_frame = true;
   cfg.immediate_present = true;
   cfg.input.file = NULL;
   fw_game_module_t m = station_module();
   m.state_size = sizeof(Run);
   m.camera = camera;
   m.overlay = overlay;
   m.presented = presented;
   if (argc == 3 &&
       (!strcmp(argv[1], "--district") || !strcmp(argv[1], "--postcards") || !strcmp(argv[1], "--district-tour")))
   {
      unsigned d = 1;
      while (d < DISTRICTS && strcmp(argv[2], destinations[d].slug))
         ++d;
      CHECK(d < DISTRICTS);
      options.map_path = destinations[d].path;
      cfg.preload.map = options.map_path;
      bool capture = !strcmp(argv[1], "--postcards");
      preview = strcmp(argv[1], "--district") != 0;
      cfg.width = capture ? 1280 : 512;
      cfg.height = capture ? 720 : 288;
      m.camera = capture ? district_camera : relay_camera;
      m.presented = capture ? district_capture : district_frame;
      if (!strcmp(argv[1], "--district-tour"))
      {
         cfg.width = 1024;
         cfg.height = 576;
         m.camera = track_camera;
         m.event = NULL;
         m.fixed_update = track_time;
         m.presented = track_frame;
      }
   }
   else if (argc > 1 && !strcmp(argv[1], "--freight"))
   {
      preview = SDL_getenv("SHIFT_STOCK_PREVIEW") != NULL;
      cfg.width = preview ? 1024 : 512;
      cfg.height = cfg.width * 9 / 16;
      m.camera = relay_camera;
      m.presented = freight_check;
   }
   else if (argc > 1 && !strcmp(argv[1], "--network-snapshot"))
   {
      cfg.width = 1280;
      cfg.height = 720;
      m.init = menu_title;
      m.camera = relay_camera;
      m.overlay = station_module().overlay;
      m.presented = snapshot_menu_check;
   }
   else if (argc > 1 && !strcmp(argv[1], "--menu"))
   {
      preview = SDL_getenv("SHIFT_MENU_PREVIEW") != NULL;
      cfg.width = 1280;
      cfg.height = 720;
      cfg.immediate_present = false;
      m.init = menu_title;
      m.camera = relay_camera;
      m.presented = menu_check;
   }
   else if (argc > 1 && !strcmp(argv[1], "--frontier-run"))
   {
      preview = SDL_getenv("SHIFT_FRONTIER_PREVIEW") != NULL;
      cfg.width = preview ? 1120 : 800;
      cfg.height = cfg.width * 9 / 16;
      m.camera = relay_camera;
      m.presented = frontier_run;
   }
   else if (argc > 1 && !strcmp(argv[1], "--evolution"))
   {
      preview = SDL_getenv("SHIFT_COURIER_PREVIEW") != NULL;
      cfg.width = preview ? 1120 : 800;
      cfg.height = cfg.width * 9 / 16;
      m.camera = relay_camera;
      m.presented = evolution_check;
   }
   else if (argc > 1 && (!strcmp(argv[1], "--courier") || !strcmp(argv[1], "--frontier")))
   {
      preview = true;
      cfg.width = 1344;
      cfg.height = 768;
      m.fixed_update = NULL;
      m.event = NULL;
      m.init = !strcmp(argv[1], "--frontier") ? start_frontier : start_tissue;
      m.camera = courier_camera;
      m.build_scene = courier_scene;
      m.presented = courier_frame;
   }
   else if (argc > 1 && !strcmp(argv[1], "--tissue"))
   {
      preview = true;
      cfg.width = 1360;
      cfg.height = 560;
      m.fixed_update = NULL;
      m.event = NULL;
      m.init = start_tissue;
      m.camera = tissue_camera;
      m.build_scene = tissue_scene;
      m.presented = tissue_frame;
   }
   else if (argc > 1 && !strcmp(argv[1], "--collider-sheet"))
   {
      preview = true;
      cfg.width = 1440;
      cfg.height = 1080;
      m.init = start_sheet;
      m.fixed_update = NULL;
      m.event = NULL;
      m.camera = sheet_camera;
      m.build_scene = sheet_scene;
      m.presented = sheet_frame;
   }
   else if (argc > 1 && !strcmp(argv[1], "--tour"))
   {
      preview = true;
      m.init = init_tour;
      m.event = NULL;
      m.fixed_update = set_time;
   }
   else if (
       argc > 1 && (!strcmp(argv[1], "--gibs") || !strcmp(argv[1], "--impacts") || !strcmp(argv[1], "--colliders")))
   {
      preview = strcmp(argv[1], "--gibs") != 0;
      if (!strcmp(argv[1], "--colliders"))
         m.init = record_colliders;
      else if (!strcmp(argv[1], "--impacts"))
         m.init = record_impacts;
      else
      {
         cfg.width = 512;
         cfg.height = 288;
      }
      m.camera = impact_camera;
      m.presented = impact_frame;
   }
   else if (argc > 1 && (!strcmp(argv[1], "--flight") || !strcmp(argv[1], "--ragwing")))
   {
      preview = !strcmp(argv[1], "--flight");
      cfg.width = preview ? 1120 : 512;
      cfg.height = preview ? 630 : 288;
      m.init = preview ? flight_record : flight_start;
      m.camera = flight_camera;
      m.presented = flight_check;
   }
   else if (argc > 1 && !strcmp(argv[1], "--showcase"))
   {
      preview = true;
      cfg.width = 960;
      cfg.height = 540;
      m.camera = relay_camera;
      m.presented = showcase;
   }
   else if (argc > 1 && !strcmp(argv[1], "--grain"))
   {
      cfg.width = 960;
      cfg.height = 540;
      m.camera = relay_camera;
      m.fixed_update = NULL;
      m.physics_tick = NULL;
      m.presented = grain_check;
   }
   else if (argc > 1 && !strcmp(argv[1], "--shed"))
   {
      preview = SDL_getenv("SHIFT_HOLD_SHED") != NULL;
      m.camera = relay_camera;
      m.presented = shed_check;
      cfg.title = "Rogue Shooter / Test shed verification";
   }
   else if (argc > 1 && !strcmp(argv[1], "--weapons"))
   {
      cfg.width = 800;
      cfg.height = 450;
      m.camera = relay_camera;
      m.presented = bench;
   }
   else if (argc > 1)
   {
      cfg.width = 512;
      cfg.height = 288;
      m = stock ? relay_module : station_module();
      m.state_size = sizeof(Run);
      m.presented = !strcmp(argv[1], "--ai") ? hunt : drive;
      if (!strcmp(argv[1], "--upper"))
         m.init = upper;
      if (!strcmp(argv[1], "--services"))
         m.init = services;
   }
   cfg.offscreen = !preview;
   return fw_game_run(&cfg, &m, &options);
}
