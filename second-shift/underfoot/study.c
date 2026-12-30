// One instanced mesh per species. No AI, collision or combat events.
#include "shift.h"
#include "readback.h"
#include <math.h>
#include <string.h>

enum
{
   FPS = 24,
   LENGTH = 4,
   SHOT = FPS * LENGTH,
   SUBJECTS = 4
};
typedef enum
{
   LIVE,
   POSES,
   FILM
} Mode;
typedef struct
{
   RelayOptions relay;
   Mode mode;
} Launch;
typedef struct
{
   Shift shift;
   const fw_part_t *species[SUBJECTS];
   unsigned frame, subject;
   float t, seconds;
   Mode mode;
   bool hold;
} Study;
typedef fw_part_pose_t Pose;
static const char *names[] = {"Cinderkit", "Ragwing", "Burrling", "Guttermaw"};
static const unsigned stills[] = {1, 21, 39, 54, 64, 84};
static float unit(float t)
{
   return fminf(1, fmaxf(0, t));
}
static float ease(float a, float b, float x)
{
   x = unit((x - a) / (b - a));
   return x * x * (3 - 2 * x);
}
static float arc(float t)
{
   return 4 * t * (1 - t);
}
static float wave(float a)
{
   return .5f + .5f * sinf(a);
}
static void rotate(fw_vec3_t *a, fw_vec3_t *b, float rad)
{
   fw_vec3_t u = *a, v = *b;
   *a = fw_add(fw_scale(u, cosf(rad)), fw_scale(v, sinf(rad)));
   *b = fw_add(fw_scale(u, -sinf(rad)), fw_scale(v, cosf(rad)));
}
static Pose at(float x, float y, float z, float yaw, float size)
{
   Pose p = fw_part_identity();
   p.origin = fw_vec3(x, y, z);
   p.x.x = p.y.y = p.z.z = size;
   rotate(&p.z, &p.x, yaw);
   return p;
}
static void cinderkits(Pose *group, float t)
{
   const float pack[][4] = {
       {0, 0, -.42f, 1}, {-.871f, -.302f, .087f, .9f}, {.541f, -.512f, -.799f, .85f}, {.161f, -.928f, -.109f, .92f}};
   for (int i = 0; i < 4; i++)
   {
      float v = t - i * .219f, angle = pack[i][2];
      float run = ease(-.5f, 1.18f, v);
      float air = unit((v - 1.896f) / .641f);
      float leap = arc(air);
      float dist = .542f * run + .936f * air + .366f * ease(2.54f, 3.53f, v);
      float phase = sinf(31.f * dist + i);
      float gait = unit(1 - ease(.71f, 1.18f, v) + ease(2.54f, 2.81f, v) - ease(3.08f, 3.58f, v));
      Pose p =
          at(pack[i][0] + sinf(angle) * dist,
             .003f + .286f * leap,
             1.18f + pack[i][1] + cosf(angle) * dist,
             angle,
             pack[i][3]);
      float crouch = ease(1.39f, 1.87f, v) - ease(1.871f, 2.055f, v);
      p.y = fw_scale(p.y, 1 - .269f * crouch - .039f * wave(7 * v));
      rotate(&p.y, &p.z, (air - .5f) * leap * .97f);
      p.weights[0] = fmaxf(0, phase) * gait;
      p.weights[1] = leap;
      p.weights[2] = wave(v * 5.61f + i * 2.4f);
      p.weights[3] = fmaxf(0, -phase) * gait;
      group[i] = p;
   }
}
static void ragwings(Pose *group, float t)
{
   const float flock[][4] = {
       {0, 0, 0, 1},
       {-.489f, .145f, -.334f, .777f},
       {.418f, -.124f, -.403f, .837f},
       {.266f, .278f, -.651f, .584f},
       {-.281f, -.192f, -.742f, .654f}};
   for (int i = 0; i < 5; i++)
   {
      float v = t - i * .23f;
      float dive = ease(1.652f, 2.37f, v) - ease(2.42f, 3.54f, v);
      float sail = ease(1.407f, 1.721f, v) - ease(2.3f, 2.657f, v);
      float phase = (1 - sail) * sinf(v * 17.0f + i * .464f) + .148f * sail;
      Pose p =
          at(2.48f + flock[i][0] + .089f * sinf(v * 3.64f) - .147f * dive,
             1.458f + flock[i][1] + .073f * sinf(v * 5.74f + i) - .356f * dive,
             -66.99f + flock[i][2] + .077f * sinf(v * 2.96f + i) + .496f * dive,
             .16f + .408f * sinf(3.3f * v + i * 1.21f),
             flock[i][3]);
      rotate(&p.y, &p.z, -.349f + .12f * cosf(6.f * v) + .829f * sail - .356f * dive);
      rotate(&p.x, &p.y, .238f * sinf(v * 3.65f + .68f * i));
      p.weights[0] = fmaxf(0, phase);
      p.weights[1] = fmaxf(0, -phase);
      p.weights[2] = wave(v * 8.67f + .521f);
      group[i] = p;
   }
}
static void burrlings(Pose *group, float t)
{
   const float pod[][4] = {
       {-6.238f, -14.169f, 0, 1},
       {-5.946f, -14.221f, -.64f, .77f},
       {-6.475f, -14.201f, -.36f, .765f},
       {-7.78f, -14.087f, .347f, .85f}};
   for (int i = 0; i < 4; i++)
   {
      float v = t - .327f * i;
      float a = unit((v - 1.19f) / .491f), b = unit((v - 2.62f) / .398f);
      float hop = arc(a) + arc(b);
      float coil = ease(.72f, 1.156f, v) - ease(1.156f, 1.32f, v) + ease(2.24f, 2.602f, v) - ease(2.602f, 2.72f, v);
      float land = arc(unit((v - 1.68f) / .19f)) + arc(unit((v - 3.018f) / .214f));
      Pose p =
          at(pod[i][0] + .042f * (a - b),
             .858f + .177f * hop,
             pod[i][1] + .229f * a + .106f * b,
             pod[i][2] - .231f + .27f * sinf(3.14f * v),
             pod[i][3]);
      p.weights[0] = fminf(1, .11f * wave(10 * v) + .89f * coil + .547f * land);
      p.weights[1] = hop;
      p.weights[2] = wave(8.56f * v + i);
      group[i] = p;
   }
}
static void guttermaws(Pose *group, float t)
{
   const float nest[][4] = {
       {0, 0, -.027f, 1}, {.353f, -.247f, .105f, .83f}, {-.387f, -.332f, .042f, .846f}, {.709f, -.064f, -.087f, .75f}};
   for (int i = 0; i < 4; i++)
   {
      float v = t - .272f * i;
      float lunge = ease(1.839f, 2.318f, v) - .32f * ease(2.41f, 2.88f, v);
      float u = 4.247f * v + .62f * i + 3 * lunge;
      float dist = .127f * v + .373f * lunge;
      float angle = nest[i][2];
      Pose p =
          at(-7.69f + nest[i][0] + dist * sinf(angle) + .024f * sinf(u),
             .005f,
             -24.356f + nest[i][1] + dist * cosf(angle),
             angle + .114f * cosf(u),
             nest[i][3]);
      // Three phases 120 degrees apart form a continuous lateral wave.
      for (unsigned k = 0; k < 3; k++)
         p.weights[k] = (1 + cosf(u - 2.0943951f * k)) / 3;
      p.weights[3] = .088f * wave(u * 1.66f) + .91f * (ease(1.12f, 1.891f, v) - ease(2.318f, 2.524f, v));
      group[i] = p;
   }
}
static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *out)
{
   const Study *s = ctx->state;
   shift_module().build_scene(ctx, out);
   fw_part_batch_t *b = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, 2);
   CHECK(out->parts.count > 0);
   b[0] = out->parts.batches[0];  // Railway
   out->rigid_count = 0;
   static const unsigned counts[] = {4, 5, 4, 4};
   Pose *poses = fw_alloc_push_struct_array(ctx->frame, Pose, counts[s->subject]);
   void (*const draw[])(Pose *, float) = {cinderkits, ragwings, burrlings, guttermaws};
   draw[s->subject](poses, s->t);
   b[1] = (fw_part_batch_t){.part = s->species[s->subject], .poses = poses, .count = counts[s->subject]};
   out->parts = (fw_parts_t){b, 2};
   out->shadow_distance = 8.f;
   if (s->subject == 1)
      return;
   // Warm reflected light at the chest and a smaller pool by the feet.
   fw_light_t *pool = fw_alloc_push_struct_array(ctx->frame, fw_light_t, 2 * counts[s->subject]);
   out->lights = pool;
   for (unsigned i = 0; i < counts[s->subject]; ++i)
   {
      Pose p = poses[i];
      float scale = sqrtf(fw_dot(p.x, p.x));
      float size = scale * (s->subject == 0 ? .398f : s->subject == 2 ? .237f : .278f);
      float back = s->subject == 0 ? -.089f : s->subject == 2 ? 0 : -.163f;
      pool[out->light_count++] = (fw_light_t){
          .type = FW_LIGHT_POINT,
          .position = fw_part_point(p, fw_vec3(0, .028f, back)),
          .color = {.004, .001, .001},
          .intensity = 1,
          .radius = size};
      float front = s->subject == 0 ? .081f : s->subject == 2 ? .032f : .003f;
      pool[out->light_count++] = (fw_light_t){
          .type = FW_LIGHT_POINT,
          .position = fw_part_point(p, fw_vec3(0, .032f, front)),
          .color = {.083, .026, .008},
          .intensity = 1,
          .radius = size};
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
   float t = s->t;
   float wide = 1 - ease(0, 1.49f, t) + .7f * ease(2.79f, 4, t);
   float u = ease(0, 4, t);
   switch (s->subject)
   {
      case 0:
      {
         float leap = unit((t - 1.896f) / .641f);
         float z = 1.618f + .937f * leap + .312f * ease(2.54f, 3.53f, t);
         return look(
             fw_vec3(.657f - .549f * u, .282f + .637f * wide, z + 1.034f + wide * 1.21f),
             fw_vec3(-.205f - .381f * leap, .148f + .225f * arc(leap), z - .065f),
             .642f);
      }
      case 1:
      {
         float dive = ease(1.652f, 2.37f, t) - ease(2.42f, 3.54f, t);
         return look(
             fw_vec3(2.873f - u * .577f, 1.448f - .147f * dive, -65.74f + 1.13f * wide + .346f * dive),
             fw_vec3(2.47f - .1f * dive, 1.441f - .28f * dive, -66.98f),
             .624f);
      }
      case 2:
         return look(
             fw_vec3(-6.927f + .527f * u - 1.29f * wide, 1.269f + .32f * wide, -13.174f + .652f * wide),
             fw_vec3(-6.302f - .639f * wide, 1.005f, -14.064f + .191f * ease(1.17f, 1.64f, t)),
             .583f);
      default:
      {
         float z = -24.36f + .127f * t + .29f * ease(1.841f, 2.351f, t);
         return look(
             fw_vec3(-8.219f + .429f * u, .275f + .49f * wide, z + .778f + .93f * wide),
             fw_vec3(-7.667f + .004f * u, .079f, z - .133f),
             .546f);
      }
   }
}
static void clock_frame(Study *s)
{
   int frame = s->frame;
   if (s->mode == POSES)
      frame = (frame / SDL_arraysize(stills)) * SHOT + stills[frame % SDL_arraysize(stills)];
   if (s->mode != LIVE)
      s->seconds = frame / (float)FPS;
   s->subject = (unsigned)(s->seconds / LENGTH) % SUBJECTS;
   s->t = fmodf(s->seconds, LENGTH);
   s->shift.relay.encounter->run.time.game_ticks = (uint64_t)((.24f + s->seconds) * FW_TICK_RATE);
}
static bool start(fw_game_t *g)
{
   Study *s = g->state;
   s->mode = ((const Launch *)g->launch)->mode;
   if (!shift_module().init(g))
      return false;
   const fw_part_library_t *lib = fw_renderer_load_parts(g->renderer, "assets/underfoot.glb");
   if (!lib)
      return false;
   for (int i = 0; i < SUBJECTS; i++)
   {
      s->species[i] = fw_part_find(lib, names[i]);
      if (!s->species[i])
         return false;
   }
   clock_frame(s);
   return fw_window_capture(g->window, false);
}
static void event(fw_game_t *g, const fw_game_event_t *ev)
{
   Study *s = g->state;
   if (!fw_game_event_pressed(ev))
      return;
   if (ev->action == PAUSE)
      fw_game_exit(g, 0);
   if (s->mode != LIVE)
      return;
   if (ev->action == JUMP)
      s->hold = !s->hold;
   if (ev->action == POWER || ev->action == CYCLE)
      s->seconds = ((s->subject + (ev->action == POWER ? SUBJECTS - 1 : 1)) % SUBJECTS) * LENGTH;
}
static void update(fw_game_t *g, bool paused)
{
   Study *s = g->state;
   if (!paused && !s->hold && s->mode == LIVE)
      s->seconds = fmodf(s->seconds + FW_TICK_DT, SUBJECTS * LENGTH);
   clock_frame(s);
}
static void overlay(fw_game_t *g, const fw_view_t *v, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   (void)v;
   (void)scene;
   Study *s = g->state;
   float *params = fw_alloc_push_struct_array(g->frame, float, 4);
   memset(params, 0, 4 * sizeof(float));
   fw_post_pass_t *p = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, 2);
   p[0] = (fw_post_pass_t){s->shift.print, params};
   p[1] = (fw_post_pass_t){s->shift.smooth, NULL};
   out->post = (fw_post_chain_t){p, 2};
   if (s->mode != LIVE)
      fw_renderer_capture_next(g->renderer, false);
}
static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Study *s = g->state;
   char path[128];
   if (s->mode == LIVE)
      return;
   if (s->mode == POSES)
      snprintf(path, sizeof path, "%s%u.png", names[s->subject], s->frame % (unsigned)SDL_arraysize(stills));
   else
      snprintf(path, sizeof path, "litter-reel/%04u.png", s->frame);
   CHECK(readback(g->renderer, info, path));
   if (++s->frame == SUBJECTS * (s->mode == FILM ? SHOT : SDL_arraysize(stills)))
      fw_game_exit(g, 0);
   else
      clock_frame(s);
}
int main(int argc, char **argv)
{
   Mode mode = argc < 2 ? LIVE : !strcmp(argv[1], "--film") ? FILM : POSES;
   Launch options = {.relay = {.seed = 1219, .map_path = SHIFT_MAP}, .mode = mode};
   fw_game_config_t cfg = shift_config();
   cfg.title = "Rogue Shooter   /   Underfoot";
   cfg.fixed_frame = cfg.immediate_present = mode != LIVE;
   cfg.input.file = NULL;
   cfg.resizable = mode == LIVE;
   if (mode == FILM)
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
