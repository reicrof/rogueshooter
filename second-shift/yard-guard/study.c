// A motion study using the actual Second Shift scene. All movement is local to
// this viewer. It never registers damage, navigation or live enemy spawns.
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
   const fw_part_library_t *library;
   const fw_part_t *pulse;
   unsigned frame, subject;
   float t, seconds;
   Mode mode;
   bool hold;
} Study;
typedef fw_part_pose_t Pose;
typedef struct
{
   const Study *s;
   fw_alloc_t *frame;
   fw_part_batch_t *batches;
   unsigned count;
} Draw;
static const char *names[] = {"hound", "droplight", "turnstile", "bellman"};
static const unsigned stills[] = {9, 38, 56, 67, 83};

static float ease(float a, float b, float x)
{
   x = fminf(1, fmaxf(0, (x - a) / (b - a)));
   return x * x * (3 - 2 * x);
}
static Pose at(float x, float y, float z)
{
   Pose p = fw_part_identity();
   p.origin = fw_vec3(x, y, z);
   return p;
}
static Pose offset(Pose p, float x, float y, float z)
{
   p.origin = fw_part_point(p, fw_vec3(x, y, z));
   return p;
}
static void rotate(fw_vec3_t *a, fw_vec3_t *b, float rad)
{
   fw_vec3_t u = *a, v = *b;
   *a = fw_add(fw_scale(u, cosf(rad)), fw_scale(v, sinf(rad)));
   *b = fw_add(fw_scale(u, -sinf(rad)), fw_scale(v, cosf(rad)));
}
static Pose pitch(Pose p, float a)
{
   rotate(&p.y, &p.z, a);
   return p;
}
static Pose yaw(Pose p, float a)
{
   rotate(&p.z, &p.x, a);
   return p;
}
static Pose roll(Pose p, float a)
{
   rotate(&p.x, &p.y, a);
   return p;
}
static void place(Draw *d, const char *part, Pose pose, float intensity)
{
   const fw_part_t *mesh = part ? fw_part_find(d->s->library, part) : d->s->pulse;
   CHECK(mesh && d->count < 16);
   Pose *p = fw_alloc_push_struct(d->frame, Pose);
   *p = pose;
   d->batches[d->count++] =
       (fw_part_batch_t){.part = mesh, .poses = p, .count = 1, .tint = {intensity, intensity, intensity}};
}
static void put(Draw *d, const char *part, Pose p)
{
   place(d, part, p, 1);
}
static void ring(Draw *d, Pose p, float radius)
{
   p.x = fw_scale(p.x, radius);
   p.z = fw_scale(p.z, radius);
   put(d, NULL, p);
}

// The axle angle comes directly from the distance travelled by the tug.
static float distance_run(float t)
{
   return .6f * ease(-.3f, 1.15f, t) - .19f * ease(1.15f, 1.89f, t) + 5.46f * ease(1.94f, 3.16f, t);
}
static void hound(Draw *d, float t)
{
   float dist = distance_run(t);
   Pose root = at(0, 0, 2.9f + dist);
   float open = ease(.72f, 1.63f, t) - ease(2.48f, 2.62f, t);
   Pose cab = offset(root, 0, .012f * sinf(6 * dist), 0);
   put(d, "Hound", cab);
   float on = (t > 1 && t < 1.26f) || (t > 1.51f && t < 1.82f) || (t >= 1.97f && t < 2.64f);
   place(d, "HoundLamp", offset(cab, 0, 1.417f, -.665f), on ? 1.f : .16f);
   put(d, "Jaw", pitch(offset(cab, 0, .537f, .887f), .281f * open));
   for (int i = 0; i < 4; i++)
   {
      Pose wheel = offset(root, i % 2 ? .694f : -.694f, .328f, i < 2 ? .741f : -.761f);
      put(d, "Wheel", pitch(wheel, dist / .328f));
   }
}
static void droplight(Draw *d, float t)
{
   Pose root = at(-8.43f, 2.465f, -26.12f);
   float target = ease(.42f, 1.59f, t) - ease(2.66f, 3.87f, t);
   float drop = ease(1.74f, 2.06f, t) - ease(2.58f, 3.71f, t);
   float length = .45f + .11f * sinf(t * 3.14f) * (1 - target) + 1.218f * drop;
   put(d, "Hoist", root);
   put(d, "Lamps", pitch(root, .123f + .881f * target));
   Pose line = offset(root, 0, -.285f, 0);
   line.y.y = length;
   put(d, "Line", line);
   put(d, "Grapple", offset(root, 0, -.285f - length, 0));
   if (t > .18f && t < 2.09f)
   {
      for (int i = -1; i <= 1; i += 2)
      {
         Pose mark = offset(root, i * .935f * (1 - target), -2.431f, .97f * (1 - target));
         ring(d, mark, .429f);
      }
   }
}
static void turnstile(Draw *d, float t)
{
   Pose root = at(.41f, 0, -8.6f);
   put(d, "Turnstile", root);
   bool flash = (t > .69f && t < 1.f) || (t > 1.23f && t < 1.59f) || (t > 1.74f && t < 2.75f);
   place(d, "SignalLens", offset(root, 0, 1.819f, .503f), flash ? 1.f : .12f);
   float a = .214f - .353f * ease(.65f, 1.67f, t) + 4.542f * ease(1.71f, 3.19f, t);
   put(d, "Sweeper", yaw(offset(root, 0, .666f, 0), a));
}
static void bellman(Draw *d, float t)
{
   float rise = ease(.59f, 1.81f, t) - ease(2.13f, 3.78f, t);
   float hit = fmaxf(0, t - 2.f);
   float swing = -.616f * ease(.42f, 1.58f, t) + 1.332f * ease(1.64f, 2.f, t);
   if (t > 2.f)
      swing = .716f * cosf(7 * hit) * expf(-2.88f * hit);
   Pose root = at(1.22f, .066f + .046f * sinf(t * 3.14f) + .31f * rise, -59.62f + .187f * sinf(1.57f * t));
   root = yaw(root, -.27f + .17f * sinf(t * 1.571f));
   root = roll(root, swing * -.107f);
   put(d, "Bellman", root);
   put(d, "Clapper", roll(offset(root, 0, 1.225f, 0), swing));
   for (int i = 0; i < 2; i++)
   {
      float r = (hit - .212f * i) * 4.43f;
      if (r > .17f && r < 6.5f)
         ring(d, at(root.origin.x, .062f, root.origin.z), r);
   }
}
static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *out)
{
   const Study *s = ctx->state;
   shift_module().build_scene(ctx, out);
   // Keep the railway batch and omit all gameplay actors in the studies.
   Draw d = {s, ctx->frame, fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, 16), 0};
   CHECK(out->parts.count > 0);
   d.batches[d.count++] = out->parts.batches[0];
   out->rigid_count = 0;
   void (*const draw[])(Draw *, float) = {hound, droplight, turnstile, bellman};
   draw[s->subject](&d, s->t);
   out->parts = (fw_parts_t){d.batches, d.count};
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
   float t = s->t, u = ease(0, 4, t);
   switch (s->subject)
   {
      case 0:
      {
         float z = 2.9f + distance_run(t);
         return look(
             fw_vec3(1.846f - .41f * u, 1.239f - .42f * u, 7.25f + distance_run(t - .078f) * .998f),
             fw_vec3(0, .756f, z + .476f),
             .631f);
      }
      case 1:
         return look(fw_vec3(-6.47f - 1.87f * u, 1.61f, -21.04f), fw_vec3(-8.43f, 1.486f, -26.12f), .769f);
      case 2:
         return look(fw_vec3(-.969f + 2.67f * u, 1.627f + .655f * u, -2.294f), fw_vec3(.41f, 1.379f, -8.6f), .677f);
      default:
         return look(fw_vec3(-.571f + 2.37f * u, 1.17f - .437f * u, -54.45f), fw_vec3(1.22f, 1.52f, -59.62f), .738f);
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
   s->library = fw_renderer_load_parts(g->renderer, "assets/yard-guard.glb");
   const fw_part_library_t *fx = fw_renderer_load_parts(g->renderer, "assets/pulse.glb");
   if (!s->library || !fx)
      return false;
   s->pulse = fw_part_find(fx, "Pulse");
   clock_frame(s);
   return s->pulse && fw_window_capture(g->window, false);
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
      snprintf(path, sizeof path, "guard-reel/%04u.png", s->frame);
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
   cfg.title = "Rogue Shooter   /   Yard Guard";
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
