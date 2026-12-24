#include "forge.h"
#include "../../editor_catalog.h"
#include <math.h>
#include <stdio.h>

#include "comic/scene.h"  // Shared style indices for Forge and Outpost.

// A landmark is just a position, never an inventory slot or a model ID.
// Clockwise from the top: damage, fire rate, capacity, precision.
const Landmark landmarks[LANDMARKS] = {
    {"Pistol", {{1, 1, 1, 1}}},
    {"Revolver", {{3, 1, 2, 1}}},
    {"Double", {{5, 1, 1, 0}}},
    {"Pump", {{5, 2, 4, 0}}},
    {"Lever", {{3, 1, 3, 3}}},
    {"Sniper", {{5, 1, 2, 5}}},
    {"SMG", {{1, 5, 4, 1}}},
    {"Assault", {{3, 4, 4, 3}}},
    {"Machine gun", {{4, 5, 5, 2}}}};

static float clamp(float x, float lo, float hi)
{
   return fminf(hi, fmaxf(lo, x));
}
static Build interpolate(Build a, Build b, float t)
{
   Build v;
   for (unsigned i = 0; i < WK_INPUTS; i++)
      v.ranks[i] = a.ranks[i] + (b.ranks[i] - a.ranks[i]) * t;
   return v;
}
static void apply(Forge *s, Build v)
{
   s->live = v;
   wk_drive(&s->gun, v.ranks);
}
void forge_mix(Forge *s, float t)
{
   s->linked = true;
   s->travel = 0;
   s->mix = clamp(t, 0, 1);
   apply(s, interpolate(s->ends[0], s->ends[1], s->mix));
}
static void detach(Forge *s)
{
   s->linked = s->playing = false;
   s->travel = 0;
}
static void reset_view(Forge *s)
{
   s->spin = false;
   s->yaw = 1.9f;
   s->pitch = .16f;
   s->zoom = 1;
   s->sun = -.92f;
}
static void reset(Forge *s)
{
   reset_view(s);
   s->ends[0] = landmarks[3].build;
   s->ends[1] = landmarks[5].build;
   s->playing = false;
   s->direction = 1;
   s->mode = PRINT;
   forge_mix(s, .5f);
}
static bool init(fw_game_t *g)
{
   Forge *s = g->state;
   if (!wk_equip(&s->gun, "forge", (wk_levels_t){0}) ||
       !wk_bind(&s->art, s->gun.recipe, fw_renderer_load_parts(g->renderer, wk_library(s->gun.recipe))))
      return false;
   reset(s);
   s->press = fw_renderer_load_post_shader(g->renderer, "press.frag", 32);
   s->smooth = fw_renderer_load_post_shader(g->renderer, "smooth.frag", 0);
   return s->press && s->smooth;
}
static void play(Forge *s)
{
   if (!s->linked)
      forge_mix(s, 0);
   if (s->mix <= 0)
      s->direction = 1;
   if (s->mix >= 1)
      s->direction = -1;
   s->playing = !s->playing;
}
static void action(Forge *s, int id)
{
   s->drag = NONE;
   if (id >= PRESET && id < SAVE)
   {
      detach(s);
      s->start = s->live;
      s->goal = landmarks[id - PRESET].build;
      s->travel = 1;
   }
   else if (id >= SAVE && id < LOAD)
   {
      int i = id - SAVE;
      s->ends[i] = s->travel > 0 ? s->goal : s->live;
      s->playing = false;
      forge_mix(s, i);
   }
   else if (id >= LOAD && id < BAR)
   {
      s->playing = false;
      forge_mix(s, id - LOAD);
   }
   else if (id == PLAY)
      play(s);
   else if (id == STYLE)
      s->mode = (s->mode + 1) % LOOKS;
   else if (id == RESET)
      reset(s);
}
static void drag(Forge *s, const Layout *l, float x, float y)
{
   if (s->drag == BAR)
   {
      s->playing = false;
      forge_mix(s, (x - l->bar.x) / l->bar.w);
   }
   else if (s->drag >= AXIS && s->drag < PRESET)
   {
      int i = s->drag - AXIS;
      float dist[] = {l->cy - y, x - l->cx, y - l->cy, l->cx - x};
      Build v = s->live;
      // The center dead zone keeps the four zero handles independently selectable.
      v.ranks[i] = WK_RANK * clamp((dist[i] - 20) / (l->radius - 20), 0, 1);
      detach(s);
      apply(s, v);
   }
}
static void input(fw_game_t *g, const fw_game_event_t *e)
{
   Forge *s = g->state;
   Layout l = forge_layout(fw_game_viewport(g));
   float x = e->x / l.scale, y = e->y / l.scale;
   if (e->type == FW_GAME_FOCUS_LOST)
   {
      s->hover = s->drag = NONE;
      return;
   }
   if (e->type == FW_GAME_POINTER_MOVE || e->type == FW_GAME_POINTER_DOWN || e->type == FW_GAME_POINTER_UP)
   {
      s->hover = s->hide ? ORBIT : forge_hit(&l, x, y);
      if (e->type == FW_GAME_POINTER_DOWN && e->button == 1)
      {
         int id = s->hover;
         if ((id >= AXIS && id < PRESET) || id == BAR || id == ORBIT)
            s->drag = id;
         else
            action(s, id);
      }
      if (s->drag == ORBIT && e->type == FW_GAME_POINTER_MOVE)
      {
         s->spin = false;
         s->yaw += .008f * e->dx;
         s->pitch = clamp(s->pitch + .006f * e->dy, -1.4f, 1.4f);
      }
      else if (s->drag)
         drag(s, &l, x, y);
      if (e->type == FW_GAME_POINTER_UP && e->button == 1)
         s->drag = NONE;
   }
   if (e->type == FW_GAME_POINTER_WHEEL)
      s->zoom = clamp(s->zoom * expf(-.085f * e->dy), .58f, 1.48f);
   if (e->type != FW_GAME_KEY_DOWN)
      return;
   if (e->key == FW_KEY_LEFT || e->key == FW_KEY_RIGHT)
   {
      s->playing = false;
      forge_mix(s, s->mix + (e->key == FW_KEY_RIGHT ? .01f : -.01f));
      return;
   }
   if (e->key == FW_KEY_Q || e->key == FW_KEY_E)
      s->sun += e->key == FW_KEY_Q ? -.12f : .12f;
   if (e->repeat)
      return;
   const fw_game_key_t keys[] = {FW_KEY_D, FW_KEY_F, FW_KEY_C, FW_KEY_P};
   for (int i = 0; i < WK_INPUTS; i++)
      if (e->key == keys[i])
      {
         Build v = s->live;
         v.ranks[i] = clamp(v.ranks[i] + (e->shift ? -.25f : .25f), 0, WK_RANK);
         detach(s);
         apply(s, v);
         return;
      }
   if (e->key >= FW_KEY_1 && e->key <= FW_KEY_9)
      s->mode = e->key - FW_KEY_1;
   switch (e->key)
   {
      case FW_KEY_ESCAPE:
         fw_game_exit(g, 0);
         break;
      case FW_KEY_R:
         s->spin = !s->spin;
         break;
      case FW_KEY_X:
         s->mode = ASTRAL;
         break;
      case FW_KEY_0:
         reset_view(s);
         break;
      case FW_KEY_H:
         s->hide = !s->hide;
         s->drag = NONE;
         break;
      case FW_KEY_SPACE:
      {
         wk_result_t shot;
         wk_begin(&s->gun, s->tick, &shot);
         break;
      }
      case FW_KEY_A:
      case FW_KEY_B:
         action(s, (e->shift ? SAVE : LOAD) + (e->key == FW_KEY_B));
         break;
      case FW_KEY_RETURN:
         action(s, PLAY);
         break;
      default:
         break;
   }
}
static void update(fw_game_t *g, bool paused)
{
   if (paused)
      return;
   Forge *s = g->state;
   ++s->tick;
   if (s->spin)
      s->yaw += .012f;
   if (s->playing)
   {
      forge_mix(s, s->mix + s->direction * FW_TICK_DT / 4.f);
      if (s->mix >= .99999f || s->mix <= .00001f)
      {
         forge_mix(s, s->mix > .5f ? 1 : 0);
         s->direction *= -1;
      }
   }
   if (s->travel > 0)
   {
      s->travel = fmaxf(0, s->travel - FW_TICK_DT / .48f);
      float t = 1 - s->travel;
      apply(s, interpolate(s->start, s->goal, t * t * (3 - 2 * t)));
   }
}
static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   const Forge *s = g->state;
   fw_viewport_t v = fw_game_viewport(g);
   Layout l = forge_layout(v);
   fw_camera_t cam = {.pitch = -s->pitch};
   wk_pose_t pose;
   wk_state_t rest = s->gun;
   rest.action_ticks = 0;
   wk_sample(&rest, s->tick, alpha, &pose);
   float rear = fminf(-.14f, wk_socket(&pose, "pad")->tip.z);
   float front = wk_socket(&pose, "muzzle")->base.z;
   float span = front - rear;
   float panel = s->hide ? 0 : PANEL, foot = s->hide ? 0 : FOOT;
   float width = l.w - panel;
   float available = fminf(width - 62, 1.72f * (l.h - foot));
   float height = .744f + .368f * wk_socket(&pose, "boxmag")->visibility + .23f * wk_socket(&pose, "drum")->visibility;
   height += .58f * span * fabsf(cosf(s->yaw)) * fmaxf(0, fabsf(sinf(s->pitch)) - .21f);
   cam.ortho_height = s->zoom * fmaxf(height, (span + .135f) * l.h / available);
   cam.eye = fw_scale(fw_camera_forward(cam), -2.55f);
   cam.eye.x -= .5f * panel * cam.ortho_height / l.h;
   fw_vec3_t up = fw_vec3(0, cosf(s->pitch), -sinf(s->pitch));
   cam.eye = fw_add(cam.eye, fw_scale(up, -foot * .555f * cam.ortho_height / l.h));
   return cam;
}
static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *draw)
{
   const Forge *s = ctx->state;
   wk_pose_t p;
   if (!wk_sample(&s->gun, s->tick, ctx->alpha, &p))
      return;
   const wk_node_t *pad = wk_socket(&p, "pad"), *optic = wk_socket(&p, "optic");
   float mid = .5f * (wk_socket(&p, "muzzle")->base.z + fminf(-.14f, pad->tip.z));
   fw_view_t basis = fw_view_prepare((fw_camera_t){.yaw = s->yaw}, ctx->view->viewport);
   float lift = .055f - .061f * optic->visibility + .043f * wk_socket(&p, "boxmag")->visibility;
   fw_vec3_t origin = fw_add(fw_scale(basis.forward, -mid), fw_vec3(0, lift, 0));
   if (!wk_meshes(&p, &s->art, &basis, origin, 1, ctx->frame, &draw->parts))
      fprintf(stderr, "Missing forge assembly\n");
   fw_environment_t *env = fw_alloc_push_struct(ctx->frame, fw_environment_t);
   // Layout tags for the paper and night skies. The other full-screen
   // styles keep their own Outpost backgrounds when H hides the panel.
   bool centered = s->mode <= PRINT || s->mode == STORYBOOK || s->mode == ASTRAL;
   *env = (fw_environment_t){
       .ambient = {1, .5f + .5f * sinf(s->yaw), .5f - .5f * cosf(s->yaw)},
       .atmosphere_tint = {1.f + s->mode, s->tick * FW_TICK_DT, s->hide ? (centered ? 3 : 0) : 2},
       .sun = {
           .type = FW_LIGHT_SUN,
           .direction = {-sinf(s->sun), -.93f, -cosf(s->sun)},
           .color = {1, .95f, .76f},
           .intensity = 1.13f,
           .cast_shadows = true}};
   draw->environment = env;
   draw->sun_resolution = 1024;
   draw->shadow_distance = 3.4f;
}
static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *draw, fw_frame_overlay_t *out)
{
   (void)draw;
   Forge *s = g->state;
   float *params = fw_alloc_push_struct_array(g->frame, float, 8);
   params[0] = s->mode;
   params[1] = 1;
   params[2] = s->gun.action_ticks && s->tick - s->gun.action_start < 3;
   params[3] = -1;
   params[4] = 0;
   params[5] = 1;
   fw_post_pass_t *passes = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, 2);
   passes[0] = (fw_post_pass_t){s->press, params};
   passes[1] = (fw_post_pass_t){s->smooth, NULL};
   out->post = (fw_post_chain_t){passes, 2};
   if (!s->hide)
   {
      Layout l = forge_layout(view->viewport);
      forge_panel(s, g->frame, &l);
      out->ui = &s->ui;
   }
}
fw_game_module_t forge_module(void)
{
   return (fw_game_module_t){
       .editor_groups = "Weapons/forge",
       .editor_catalog = rogue_editor_catalog,
       .state_size = sizeof(Forge),
       .init = init,
       .event = input,
       .fixed_update = update,
       .camera = camera,
       .build_scene = scene,
       .overlay = overlay};
}
fw_game_config_t forge_config(void)
{
   static const fw_hdr_t hdr = {.pbr = true};
   return (fw_game_config_t){
       .title = "RogueShooter   /   Weapon Forge", .hdr = &hdr, .width = 1360, .height = 765, .resizable = true};
}
