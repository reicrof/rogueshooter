// Standalone, deterministic Fieldwork viewer for the Burrling family.
#include "shift.h"
#include "gibs.h"
#include "readback.h"
#include <math.h>
#include <string.h>

enum
{
   FPS = 30,
   LENGTH = 7,
   SHOT = FPS * LENGTH,
   SUBJECTS = 4
};
typedef enum
{
   LIVE,
   POSES,
   FILM,
   FINISHES,
   FINISH_POSES
} Mode;
typedef enum
{
   WATCH,
   SCUTTLE,
   SPRINT,
   GLARE,
   SNAP,
   POUNCE,
   DODGE,
   HIT,
   WITHER,
   SPROUT,
   SKEWER,
   SHEAR,
   FOCUS,
   BLOOM,
   DEATH,
   BURST,
   CLIPS
} Clip;
#include "eye_contacts.inc"
typedef struct
{
   RelayOptions relay;
   Mode mode;
   bool first_only;
} Launch;
typedef struct
{
   Shift shift;
   const fw_animated_model_t *model[SUBJECTS];
   const fw_animation_clip_t *clips[SUBJECTS][CLIPS];
   const fw_part_t *debris[SUBJECTS][GIB_MESHES];
   GibBurst burst;
   bool broken;
   unsigned seed;
   fw_post_shader_t copy;
   unsigned frame, subject;
   float t, seconds;
   Mode mode;
   bool hold, slow, hide;
   int solo;
   float orbit;
} Study;
static const char *names[] = {"Briar", "Ripsaw", "Hoarfrost", "Nightbloom"};
static const char *actions[] = {
    "Watch",
    "Scuttle",
    "Sprint",
    "Glare",
    "Snap",
    "Pounce",
    "Dodge",
    "Hit",
    "Wither",
    "Sprout",
    "Skewer",
    "Shear",
    "Focus",
    "Bloom",
    "Death",
    "Burst"};
static const unsigned stills[][12] = {
    {3, 36, 76, 109, 121, 145, 150, 156, 171, 180, 189, 197},
    {0, 16, 26, 48, 65, 101, 107, 128, 150, 157, 166, 175},
    {4, 24, 55, 81, 92, 110, 138, 145, 167, 175, 187, 194},
    {1, 10, 30, 53, 87, 106, 126, 148, 165, 172, 179, 187}};
typedef struct
{
   Clip clip;
   float start;
} Cue;
static const Cue shows[SUBJECTS][8] = {
    {{WATCH, 0}, {SCUTTLE, 2}, {GLARE, 3.2}, {SNAP, 4.6}, {SKEWER, 5.4}, {CLIPS, LENGTH}},
    {{GLARE, 0}, {SPRINT, 1.4}, {POUNCE, 2.9}, {HIT, 4.1}, {SHEAR, 4.7}, {WATCH, 6.3}, {CLIPS, LENGTH}},
    {{SCUTTLE, 0}, {DODGE, 2.4}, {SNAP, 3.3}, {POUNCE, 4.1}, {FOCUS, 5.3}, {WATCH, 6.9}, {CLIPS, LENGTH}},
    {{SNAP, 0}, {HIT, .8}, {WITHER, 1.4}, {SPROUT, 3}, {GLARE, 3.8}, {BLOOM, 5.2}, {WATCH, 6.8}, {CLIPS, LENGTH}}};
// Five seconds per variant. First a regular death, then a slowed burst.
enum
{
   FINISH_SHOT = 5 * FPS
};
static const unsigned finish_stills[] = {5, 18, 23, 27, 32, 46, 58, 74, 77, 80, 84, 90, 100, 113, 132};
static bool finishes(const Study *s)
{
   return s->mode == FINISHES || s->mode == FINISH_POSES;
}
static float elapsed_burst(const Study *s)
{
   return s->t - s->clips[s->subject][BURST]->duration;
}
static float unit(float t)
{
   return fminf(1, fmaxf(0, t));
}
static float ease(float a, float b, float t)
{
   float x = unit((t - a) / (b - a));
   return x * x * (3 - 2 * x);
}
static float distance_at(Clip c, float sec)
{
   if (c == SCUTTLE)
      return .177f * .69f * (sec / 1.2f);
   if (c == SPRINT)
      return .292f * .69f * (sec / .5f);
   if (c == POUNCE)
      return .611f * unit((sec / 1.2f - .35f) / .42f);
   return 0;
}

typedef struct
{
   fw_model_instance_t animal;
   fw_vec3_t center;
   float air, down, phase;
   Clip clip;
} Sample;

static Sample sample(const Study *s)
{
   unsigned id = s->subject;
   const Cue *cue = shows[id];
   float travel = 0;
   if (s->solo < 0)
   {
      while (cue[1].clip != CLIPS && cue[1].start <= s->t)
      {
         travel += distance_at(cue->clip, cue[1].start - cue->start);
         ++cue;
      }
   }
   Clip c = s->solo < 0 ? cue->clip : (Clip)s->solo;
   const fw_animation_clip_t *clip = s->clips[id][c];
   float sec = s->t - (s->solo < 0 ? cue->start : 0);
   float phase = unit(sec / clip->duration);
   float a = c == POUNCE ? unit((phase - .35f) / .42f) : 0;
   float air = 4 * a * (1 - a);
   float dodge = c == DODGE ? ease(.089f, .397f, phase) - ease(.564f, .974f, phase) : 0;
   float hop = .05727f * powf(sinf(phase * 3.141593f), 2) * (c == DODGE);
   float down = c == WITHER ? ease(.114f, .64f, phase) : c == SPROUT ? ease(.114f, .64f, 1 - phase) : 0;
   float yaw = (float[]){-.074f, .079f, -.061f, .081f}[id];
   fw_vec3_t p = (fw_vec3_t[]){{-6.35f, 0, -14.24f}, {-.26f, 0, -7.25f}, {.31f, 0, -53.8f}, {-7.69f, 0, -24.356f}}[id];
   p.y = (float[]){.858f, -.0025f, 0, 0}[id];
   // Use the open approach for Briar's debris so it cannot hover past
   // the edge of the canteen table.
   if (id == 0 && (c == BURST || finishes(s)))
      p = fw_vec3(0, -.0025f, 3.25f);
   fw_vec3_t face = fw_vec3(sinf(yaw), 0, cosf(yaw)), right = fw_vec3(cosf(yaw), 0, -sinf(yaw));
   p = fw_add(p, fw_scale(face, travel + distance_at(c, sec)));
   fw_animation_player_t player;
   fw_animation_play(&player, clip, 1, c == SCUTTLE || c == SPRINT || c == WATCH);
   fw_model_instance_t pose = fw_animation_pose(&player, sec, p, yaw, 1);
   // Ease between different gaits over three frames, using the two native
   // matrix slots. The rest of each shot samples at sub-frame precision.
   if (s->solo < 0 && cue != shows[id] && sec < .1f &&
       (c == SCUTTLE || c == SPRINT || cue[-1].clip == SPRINT || cue[-1].clip == SCUTTLE))
   {
      const fw_animation_clip_t *prev = s->clips[id][cue[-1].clip];
      pose.second = pose.blend > .5f ? pose.second : pose.first;
      pose.first = prev->first_matrix + (prev->frames - 1) * prev->joints;
      pose.blend = ease(0, .1f, sec);
   }
   // A tightening pupil precedes the strike. Use the signed per-instance
   // highlight to warm the rim during this warning, or flash on impact.
   if (c == GLARE || c == FOCUS || c == BLOOM)
      pose.highlight = -(ease(.07f, .35f, phase) - ease(.58f, .84f, phase));
   if (c == POUNCE || c == SKEWER || c == SNAP)
      pose.highlight = -(ease(0, .27f, phase) - ease(.29f, .47f, phase));
   if (c == HIT)
      pose.highlight = .55f * (ease(0, .08f, phase) - ease(.08f, .26f, phase));
   if (c == BURST)
      pose.highlight = .81f * ease(.52f, 1, phase);
   if (c == DEATH)
   {
      down = ease(.188f, .385f, phase);
      pose.highlight = phase > .266f ? 1.501f + ease(.266f, .51f, phase) : .71f * (1 - ease(0, .104f, phase));
   }
   fw_vec3_t center = fw_add(p, fw_scale(right, .148f * dodge));
   center.y += .13455f * air + hop;
   if (c == DEATH)
   {
      float v = unit((phase - .029f) / .279f);
      center.y += .068f * .69f * 4 * v * (1 - v);
      center = fw_add(
          center, fw_scale(fw_add(fw_scale(face, -.06969f), fw_scale(right, -.01932f)), ease(.035f, .29f, phase)));
   }
   return (Sample){pose, center, air, down, phase, c};
}

// Keep simulation in the update path. Drawing may happen repeatedly
// while paused, or at sub-tick rates in capture and slow motion.
static void sync_debris(Study *s)
{
   if (s->solo != BURST || elapsed_burst(s) < 0)
   {
      s->broken = false;
      return;
   }
   unsigned goal = (unsigned)lroundf(fminf(elapsed_burst(s), 2) * GIB_HZ);
   if (!s->broken || s->burst.variant != s->subject || s->burst.tick > goal)
   {
      Sample v = sample(s);
      gibs_spawn(
          &s->burst,
          s->subject,
          v.animal.position,
          v.animal.yaw,
          v.animal.position.y,
          fw_vec3(.058f, .03f, -.117f),
          s->seed + 1219u + s->subject * 43);
      s->broken = true;
   }
   while (s->burst.tick < goal)
      gibs_step(&s->burst);
}

static void draw_debris(const fw_scene_context_t *ctx, fw_scene_draw_t *out, Sample v)
{
   const Study *s = ctx->state;
   const GibBurst *b = &s->burst;
   fw_part_batch_t *batch = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, 1 + GIB_MESHES);
   fw_part_pose_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, GIB_PIECES);
   fw_light_t *lights = fw_alloc_push_struct_array(ctx->frame, fw_light_t, 1 + GIB_COUNT);
   batch[0] = out->parts.batches[0];
   out->parts = (fw_parts_t){batch, 1};
   out->model_batch_count = 0;
   out->models = NULL;
   out->lights = lights;
   out->light_count = 0;
   float glow = 1 - ease(0, .231f, elapsed_burst(s));
   if (glow > 0)
   {
      fw_vec3_t tint = (fw_vec3_t[]){
          {.82f, .327f, .069f}, {.88f, .168f, .041f}, {.11f, .612f, .917f}, {.93f, .102f, .38f}}[s->subject];
      lights[out->light_count++] = (fw_light_t){
          .type = FW_LIGHT_POINT,
          .position = fw_add(v.animal.position, fw_vec3(0, .048f, 0)),
          .color = fw_scale(tint, glow),
          .intensity = 1,
          .radius = .69f};
   }
   // Drops can become stains. Collect by current mesh so every stream
   // including the newly landed drops stays in a single instance batch.
   unsigned n = 0;
   for (unsigned mesh = 0; mesh < GIB_MESHES; mesh++)
      for (unsigned i = 0; i < GIB_PIECES; i++)
      {
         if (b->pieces[i].mesh != mesh || !gibs_pose(b, i, &poses[n]))
            continue;
         const fw_part_t *part = s->debris[s->subject][b->pieces[i].mesh];
         if (batch[out->parts.count - 1].part != part)
            batch[out->parts.count++] = (fw_part_batch_t){.part = part, .poses = &poses[n]};
         batch[out->parts.count - 1].count++;
         if (i < GIB_COUNT)
         {
            fw_vec3_t at = poses[n].origin;
            at.y += .004f;
            float radius = .19f * sqrtf(fw_dot(poses[n].x, poses[n].x));
            lights[out->light_count++] = (fw_light_t){
                .type = FW_LIGHT_POINT,
                .position = at,
                .color = {.001f, .001f, .001f},
                .intensity = 1,
                .radius = radius};
         }
         n++;
      }
}
static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *out)
{
   const Study *s = ctx->state;
   shift_module().build_scene(ctx, out);
   CHECK(out->parts.count > 0);
   out->parts.count = 1;  // Moving railway
   out->rigid_count = 0;
   if (s->broken)
   {
      out->shadow_distance = 8;
      draw_debris(ctx, out, sample(s));
      return;
   }
   fw_model_batch_t *batch = fw_alloc_push_struct_array(ctx->frame, fw_model_batch_t, 1);
   fw_model_instance_t *instance = fw_alloc_push_struct_array(ctx->frame, fw_model_instance_t, 1);
   Sample view = sample(s);
   *instance = view.animal;
   *batch = (fw_model_batch_t){.model = s->model[s->subject], .instances = instance, .count = 1};
   out->models = batch;
   out->model_batch_count = 1;
   out->shadow_distance = 8.f;
   fw_light_t *pool = fw_alloc_push_struct_array(ctx->frame, fw_light_t, 8);
   out->lights = pool;
   out->light_count = 8;
   fw_vec3_t face = fw_vec3(sinf(instance->yaw), 0, cosf(instance->yaw));
   for (int i = 0; i < 2; ++i)
   {
      fw_vec3_t p = fw_add(view.center, fw_scale(face, i ? .038f : -.038f));
      p.y += .02f;
      pool[i] = (fw_light_t){
          .type = FW_LIGHT_POINT,
          .position = p,
          .intensity = 1,
          .radius = .277f,
          .color = i ? (s->subject == 2   ? fw_vec3(.006, .071, .082)
                        : s->subject == 3 ? fw_vec3(.085, .014, .046)
                                          : fw_vec3(.09, .042, .004))
                     : fw_vec3(0, 0, 0)};
   }
   // Each foot has a soft local shadow driven by its actual exported path.
   float key = view.phase * lastKey[view.clip];
   unsigned a = (unsigned)key, b = (unsigned)ceilf(key);
   fw_vec3_t right = fw_vec3(face.z, 0, -face.x);
   for (int i = 0; i < 6; i++)
   {
      fw_vec3_t u = toes[view.clip][a][i], v = toes[view.clip][b][i];
      fw_vec3_t toe = fw_add(u, fw_scale(fw_sub(v, u), key - a));
      fw_vec3_t p = fw_add(instance->position, fw_add(fw_scale(face, toe.z), fw_scale(right, toe.x)));
      p.y += toe.y + .004f;
      pool[i + 2] = (fw_light_t){
          .type = FW_LIGHT_POINT, .position = p, .intensity = 1, .radius = .086f, .color = {.0001f, .0001f, .0001f}};
   }
}
static fw_camera_t look(fw_vec3_t eye, fw_vec3_t to, float fov)
{
   fw_vec3_t a = fw_sub(to, eye);
   return (fw_camera_t){
       .eye = eye, .yaw = atan2f(a.x, -a.z), .pitch = atan2f(a.y, hypotf(a.x, a.z)), .vertical_fov = fov};
}
static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   (void)alpha;
   const Study *s = g->state;
   Sample v = sample(s);
   float u = s->solo < 0 ? ease(0, LENGTH, s->t) : .5f;
   float side = s->subject % 2 ? -1 : 1;
   float reveal = s->solo < 0 ? ease(4.96f, 6.34f, s->t) : 0;
   float angle = s->orbit + side * (.393f - .354f * u + .241f * reveal);
   float wide = .679f + .082f * v.air + .043f * (s->subject == 2);
   fw_vec3_t to = v.center;
   to.x += .68f * (v.animal.position.x - to.x);
   to.z += .68f * (v.animal.position.z - to.z);
   to.y = v.animal.position.y + .109f + .74f * (v.center.y - v.animal.position.y) - .036f * v.down;
   fw_vec3_t eye = fw_add(to, fw_vec3(wide * sinf(angle), .081f - .055f * u + .074f * v.down, wide * cosf(angle)));
   if (v.clip == DEATH)
   {
      eye.y += .042f * v.down;
   }
   if (v.clip == BURST || (finishes(s) && (unsigned)(s->seconds * FPS + .5f) % FINISH_SHOT >= 2 * FPS))
   {
      float age = v.clip == BURST ? elapsed_burst(s) : -.2f;
      float fly = ease(-.093f, .26f, age);
      float settle = ease(.32f, .89f, age);
      float kick = (1 - ease(.0f, .14f, age)) * ease(-.03f, .019f, age);
      to.y = v.animal.position.y + .118f + .087f * fly - .123f * settle;
      angle += .148f * settle + .01f * kick * sinf(198 * age);
      wide = .728f + .847f * fly + .061f * kick;
      eye = fw_add(to, fw_vec3(wide * sinf(angle), .094f + .298f * fly + .282f * settle, wide * cosf(angle)));
      return look(eye, to, .523f);
   }
   return look(eye, to, .491f + .041f * (1 - u));
}
static void clock_frame(Study *s)
{
   unsigned f = s->frame;
   if (finishes(s))
   {
      if (s->mode == FINISH_POSES)
         f = f / SDL_arraysize(finish_stills) * FINISH_SHOT + finish_stills[f % SDL_arraysize(finish_stills)];
      s->seconds = f / (float)FPS;
      s->subject = f / FINISH_SHOT;
      int shot = f % FINISH_SHOT;
      bool burst = shot >= 2 * FPS;
      float t = (shot - (burst ? 2 * FPS : 0)) / (float)FPS;
      s->solo = t < .4f ? WATCH : burst ? BURST : DEATH;
      s->t = s->solo == WATCH ? t : t - .4f;
      if (s->solo == BURST && elapsed_burst(s) > 0)
         s->t -= fminf(.31f, elapsed_burst(s) * .5f);
   }
   else
   {
      if (s->mode == POSES)
         f = f / SDL_arraysize(stills[0]) * SHOT + stills[f / SDL_arraysize(stills[0])][f % SDL_arraysize(stills[0])];
      if (s->mode != LIVE)
         s->seconds = f / (float)FPS;
      if (s->solo < 0)
      {
         s->subject = (unsigned)(s->seconds / LENGTH) % SUBJECTS;
         s->t = fmodf(s->seconds, LENGTH);
      }
      else
      {
         float hold = s->solo >= GLARE ? .33f : 0;
         s->t = (s->solo == DEATH || s->solo == BURST)
                    ? s->seconds
                    : fmodf(s->seconds, s->clips[s->subject][s->solo]->duration + hold);
      }
   }
   sync_debris(s);
   s->shift.relay.encounter->run.time.game_ticks = (uint64_t)((.24f + s->seconds) * FW_TICK_RATE);
}
static bool start(fw_game_t *g)
{
   Study *s = g->state;
   s->mode = ((const Launch *)g->launch)->mode;
   s->solo = -1;
   if (!shift_module().init(g))
      return false;
   for (unsigned i = 0; i < SUBJECTS; i++)
   {
      char path[120];
      snprintf(path, sizeof path, "../../burrlings/assets/%s.glb", names[i]);
      s->model[i] = fw_renderer_load_model(g->renderer, path);
      if (!s->model[i])
      {
         fprintf(stderr, "%s: %s\n", path, SDL_GetError());
         return false;
      }
      snprintf(path, sizeof path, "../../burrlings/assets/gibs/%s.glb", names[i]);
      const fw_part_library_t *lib = fw_renderer_load_parts(g->renderer, path);
      if (!lib)
      {
         fprintf(stderr, "%s: %s\n", path, SDL_GetError());
         return false;
      }
      for (int j = 0; j < GIB_MESHES; j++)
      {
         s->debris[i][j] = fw_part_find(lib, gib_names[j]);
         if (!s->debris[i][j])
            return false;
      }
      for (int j = 0; j < CLIPS; j++)
      {
         s->clips[i][j] = fw_model_clip(s->model[i], actions[j]);
         if (!s->clips[i][j])
            return false;
      }
   }
   s->copy = fw_renderer_load_post_shader(g->renderer, "copy.frag", 0);
   clock_frame(s);
   return s->copy && fw_window_capture(g->window, false);
}
static void event(fw_game_t *g, const fw_game_event_t *ev)
{
   Study *s = g->state;
   if (!fw_game_event_pressed(ev))
      return;
   if (ev->key == FW_KEY_ESCAPE)
      fw_game_exit(g, 0);
   if (s->mode != LIVE)
      return;
   switch (ev->key)
   {
      case FW_KEY_K:
      case FW_KEY_G:
         s->solo = ev->key == FW_KEY_K ? DEATH : BURST;
         s->hold = false;
         s->seconds = 0;
         if (s->solo == BURST)
            s->seed += 7919;
         break;
      case FW_KEY_H:
         s->hide = !s->hide;
         break;
      case FW_KEY_F:
         s->solo = SKEWER + s->subject;
         s->seconds = 0;
         break;
      case FW_KEY_N:
         s->hold = true;
         s->seconds += 1.f / FPS;
         break;
      case FW_KEY_SPACE:
         s->hold = !s->hold;
         break;
      case FW_KEY_S:
         s->slow = !s->slow;
         break;
      case FW_KEY_A:
         s->orbit -= .26f;
         break;
      case FW_KEY_D:
         s->orbit += .26f;
         break;
      case FW_KEY_LEFT:
      case FW_KEY_RIGHT:
         s->subject = (s->subject + (ev->key == FW_KEY_LEFT ? SUBJECTS - 1 : 1)) % SUBJECTS;
         s->seconds = s->solo < 0 ? s->subject * LENGTH : 0;
         break;
      case FW_KEY_UP:
      case FW_KEY_DOWN:
         if (s->solo < 0)
            s->solo = ev->key == FW_KEY_UP ? 0 : CLIPS - 1;
         else
            s->solo = (s->solo + (ev->key == FW_KEY_UP ? 1 : CLIPS - 1)) % CLIPS;
         s->seconds = 0;
         SDL_Log("%s / %s", names[s->subject], actions[s->solo]);
         break;
      case FW_KEY_RETURN:
         s->solo = -1;
         s->seconds = s->subject * LENGTH;
         s->orbit = 0;
         break;
      default:
         break;
   }
   clock_frame(s);
}
static void update(fw_game_t *g, bool paused)
{
   Study *s = g->state;
   if (!paused && !s->hold && s->mode == LIVE)
   {
      s->seconds += FW_TICK_DT * (s->slow ? .25f : 1);
      if (s->solo < 0)
         s->seconds = fmodf(s->seconds, SUBJECTS * LENGTH);
   }
   clock_frame(s);
}
static void overlay(fw_game_t *g, const fw_view_t *v, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   (void)v;
   (void)scene;
   Study *s = g->state;
   float *params = fw_alloc_push_struct_array(g->frame, float, 4);
   memset(params, 0, 4 * sizeof(float));
   fw_post_pass_t *p = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, 3);
   if (s->broken)
      params[0] = .67f * (1 - ease(0, .107f, elapsed_burst(s)));
   p[0] = (fw_post_pass_t){s->shift.print, params};
   p[1] = (fw_post_pass_t){s->shift.smooth, NULL};
   p[2] = (fw_post_pass_t){s->copy, NULL};
   out->post = (fw_post_chain_t){p, 3};
   if (s->mode == LIVE && !s->hide)
   {
      Sample v = sample(s);
      fw_ui_canvas_t *ui = &s->shift.relay.hud;
      fw_game_ui_begin(g, ui);
      uint32_t accent = (uint32_t[]){0xffbe69ff, 0xff944fff, 0x86e5ffff, 0xff838eff}[s->subject];
      char caption[88];
      snprintf(
          caption,
          sizeof caption,
          "%s   /   %s%s",
          names[s->subject],
          actions[v.clip],
          s->hold   ? "   PAUSED"
          : s->slow ? "   0.25x"
                    : "");
      fw_ui_rect(ui, (fw_ui_rect_t){18, 18, 354, 42}, 0x21182be6);
      fw_ui_rect(ui, (fw_ui_rect_t){18, 58, 354 * v.phase, 2}, accent);
      fw_ui_text(ui, 33, 29, FW_UI_HEADING, 18, .3f, accent, caption);
      if (ui->width >= 810)
      {
         fw_ui_rect(ui, (fw_ui_rect_t){18, ui->height - 53, 776, 35}, 0x21182be6);
         fw_ui_text(
             ui,
             32,
             ui->height - 44,
             FW_UI_BODY,
             15,
             0,
             0xffead4ff,
             "Arrows   Variant / clip      K   Death      G   Gibs      F   Signature      S   Slow      Space   Pause "
             "     "
             "Enter   Reel      H   Hide");
      }
      out->ui = ui;
   }
}
static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Study *s = g->state;
   char path[128];
   if (s->mode == LIVE)
      return;
   if (finishes(s))
   {
      snprintf(path, sizeof path, s->mode == FINISHES ? "ends/%04u.png" : "ends/pose%04u.png", s->frame);
      CHECK(readback(g->renderer, info, 0, path));
      if (++s->frame == SUBJECTS * (s->mode == FINISHES ? FINISH_SHOT : SDL_arraysize(finish_stills)))
         fw_game_exit(g, 0);
      else
         clock_frame(s);
      return;
   }
   if (s->mode == POSES)
      snprintf(path, sizeof path, "%s%u.png", names[s->subject], s->frame % (unsigned)SDL_arraysize(stills[0]));
   else
      snprintf(path, sizeof path, "eye-reel/%04u.png", s->frame);
   CHECK(readback(g->renderer, info, 0, path));
   unsigned count = ((const Launch *)g->launch)->first_only ? 1 : SUBJECTS;
   if (++s->frame == count * (s->mode == FILM ? SHOT : SDL_arraysize(stills[0])))
      fw_game_exit(g, 0);
   else
      clock_frame(s);
}
int main(int argc, char **argv)
{
   Mode mode = argc < 2 ? LIVE : !strcmp(argv[1], "--film") ? FILM : POSES;
   if (argc > 1 && !strcmp(argv[1], "--finishes"))
      mode = FINISHES;
   if (argc > 1 && !strcmp(argv[1], "--finish-poses"))
      mode = FINISH_POSES;
   Launch options = {.relay = {.seed = 1219, .map_path = SHIFT_MAP}, .mode = mode};
   options.first_only = argc > 2 && !strcmp(argv[2], "--first-only");
   fw_game_config_t cfg = shift_config();
   cfg.title = "Second Shift   /   Burrlings";
   cfg.fixed_frame = cfg.immediate_present = mode != LIVE;
   cfg.input.file = NULL;
   cfg.resizable = mode == LIVE;
   if (mode == FILM || mode == FINISHES || mode == FINISH_POSES)
   {
      cfg.width = 1024;
      cfg.height = 576;
   }
   fw_game_module_t m = shift_module();
   m.state_size = sizeof(Study);
   m.init = start;
   m.event = event;
   m.fixed_update = update;
   m.build_scene = scene;
   m.camera = camera;
   m.overlay = overlay;
   m.presented = presented;
   return fw_game_run(&cfg, &m, &options);
}
