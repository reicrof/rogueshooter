#include "scene.h"
#include "../../editor_catalog.h"
#include <math.h>
#include <stdio.h>

static bool meridian(const Outpost *s)
{
   return s->gun.recipe == s->lever.recipe;
}

static unsigned scope_power(const Outpost *s)
{
   if (!meridian(s))
      return 0;
   wk_pose_t pose;
   // Consult the recipe's destination pose even during an upgrade.
   if (!wk_sample(&s->gun, UINT64_MAX, 0, &pose))
      return 0;
   const wk_node_t *optic = wk_socket(&pose, "optic");
   unsigned precision = s->gun.levels.rank[3];
   return optic && optic->visibility > 0 && precision > 1 ? precision - 1 : 0;
}

static wk_levels_t preset(const Outpost *s, fw_game_key_t key)
{
   wk_state_t next = s->gun;
   wk_result_t current;
   wk_resolve(&next, &current);
   // Visit the last balanced build of each form before moving on to the next.
   unsigned choice = key == FW_KEY_M ? WK_RANK : 0;
   if (key == FW_KEY_N)
   {
      wk_result_t candidate;
      int closest = -1;
      for (unsigned rank = 1; rank <= WK_RANK; rank++)
      {
         for (unsigned i = 0; wk_axis(next.recipe, i); i++)
            next.levels.rank[i] = rank;
         wk_resolve(&next, &candidate);
         if (candidate.form < current.form && candidate.form >= closest)
         {
            closest = candidate.form;
            choice = rank;
         }
      }
   }
   for (unsigned i = 0; wk_axis(next.recipe, i); i++)
      next.levels.rank[i] = choice;
   return next.levels;
}

void outpost_swap(Outpost *s)
{
   wk_state_t last = s->gun;
   s->gun = s->stowed;
   s->stowed = last;
   s->magnification = 0;
   s->trigger = false;
}

static bool load_weapon(fw_game_t *g, wk_state_t *gun, wk_art_t *art, const char *id, wk_levels_t ranks)
{
   return wk_equip(gun, id, ranks) &&
          wk_bind(art, gun->recipe, fw_renderer_load_parts(g->renderer, wk_library(gun->recipe)));
}

void outpost_reset(Outpost *s)
{
   s->angle = s->inspect ? 1.94f : 0;
   s->elevation = s->inspect ? .21f : .019f;
   s->zoom = 1;
   s->sun = -.99f;
   s->magnification = 0;
   s->spin = false;
}

static bool init(fw_game_t *g)
{
   Outpost *s = g->state;
   if (!load_weapon(g, &s->gun, &s->shotgun, "shotgun", (wk_levels_t){{3, 3}}) ||
       !load_weapon(g, &s->stowed, &s->lever, "lever", (wk_levels_t){0}))
      return false;
   const char *names[2][PIECES] = {
       {"Ridge", "Garage", "Yard", "Courier", "Helmet", "Left", "Right"},
       {"Track", "Foundry", "Chimneys", "Keeper", "Lens", "Lamp", "Claw"}};
   for (unsigned j = 0; j < 2; ++j)
   {
      const fw_part_library_t *level =
          fw_renderer_load_parts(g->renderer, j ? "assets/crossing.glb" : "assets/outpost.glb");
      for (unsigned i = 0; i < PIECES; ++i)
      {
         s->pieces[j][i] = fw_part_find(level, names[j][i]);
         if (!s->pieces[j][i])
         {
            fprintf(stderr, "Scene mesh missing: %s\n", names[j][i]);
            return false;
         }
      }
   }
   outpost_reset(s);
   s->crossing = true;
   s->mode = KILN;
   s->press = fw_renderer_load_post_shader(g->renderer, "press.frag", 32);
   s->smooth = fw_renderer_load_post_shader(g->renderer, "smooth.frag", 0);
   return s->press && s->smooth;
}

static float limit(float x, float lo, float hi)
{
   return fminf(hi, fmaxf(lo, x));
}

static void orbit(Outpost *s, float x, float y)
{
   if (s->magnification)
   {
      s->pan_x = limit(s->pan_x + x * .56f / s->magnification, -1, 1);
      s->pan_y = limit(s->pan_y - y * .56f / s->magnification, -.7f, .7f);
      return;
   }
   s->angle += x;
   s->elevation = limit(s->elevation + y, s->inspect ? -1.35f : -.19f, s->inspect ? 1.35f : .68f);
   s->spin = false;
}

static void input(fw_game_t *g, const fw_game_event_t *e)
{
   Outpost *s = g->state;
   if (e->type == FW_GAME_POINTER_DOWN && e->button == 1)
      s->dragging = true;
   if (e->type == FW_GAME_POINTER_UP || e->type == FW_GAME_FOCUS_LOST)
      s->dragging = false;
   if (e->type == FW_GAME_POINTER_MOVE && s->dragging)
      orbit(s, .008f * e->dx, .006f * e->dy);
   if (e->type == FW_GAME_POINTER_WHEEL)
      s->zoom = limit(s->zoom * expf(-.08f * e->dy), .67f, 1.46f);
   if (e->type != FW_GAME_KEY_DOWN)
      return;
   if (e->key == FW_KEY_LEFT || e->key == FW_KEY_RIGHT)
      orbit(s, e->key == FW_KEY_LEFT ? -.083f : .083f, 0);
   if (e->key == FW_KEY_UP || e->key == FW_KEY_DOWN)
      orbit(s, 0, e->key == FW_KEY_UP ? .045f : -.045f);
   if (e->key == FW_KEY_Q || e->key == FW_KEY_E)
      s->sun += e->key == FW_KEY_Q ? -.14f : .14f;
   if (e->repeat)
      return;
   switch (e->key)
   {
      case FW_KEY_ESCAPE:
         fw_game_exit(g, 0);
         break;
      case FW_KEY_1:
      case FW_KEY_2:
      case FW_KEY_3:
      case FW_KEY_4:
      case FW_KEY_5:
      case FW_KEY_6:
      case FW_KEY_7:
      case FW_KEY_8:
      case FW_KEY_9:
         s->mode = e->key - FW_KEY_1;
         break;
      case FW_KEY_X:
         s->mode = ASTRAL;
         break;
      case FW_KEY_TAB:
         s->crossing = !s->crossing;
         break;
      case FW_KEY_L:
         outpost_swap(s);
         break;
      case FW_KEY_Z:
      {
         unsigned power = scope_power(s);
         if (power)
         {
            if (s->inspect)
            {
               s->inspect = false;
               outpost_reset(s);
            }
            s->magnification = s->magnification ? 0 : power;
            s->pan_x = s->pan_y = 0;
            s->spin = false;
         }
         break;
      }
      case FW_KEY_SPACE:
         s->trigger = true;
         break;
      case FW_KEY_R:
         s->spin = !s->spin;
         break;
      case FW_KEY_H:
         s->hide = !s->hide;
         break;
      case FW_KEY_I:
         s->no_lines = !s->no_lines;
         break;
      case FW_KEY_V:
         s->inspect = !s->inspect;
         outpost_reset(s);
         break;
      case FW_KEY_0:
         outpost_reset(s);
         break;
      case FW_KEY_C:
      case FW_KEY_F:
      case FW_KEY_D:
      case FW_KEY_P:
      case FW_KEY_N:
      case FW_KEY_M:
      case FW_KEY_B:
      {
         wk_levels_t levels = s->gun.levels;
         if (e->key == FW_KEY_N || e->key == FW_KEY_M || e->key == FW_KEY_B)
            levels = preset(s, e->key);
         else
         {
            unsigned i = e->key == FW_KEY_C ? 0 : e->key == FW_KEY_F ? 1 : e->key == FW_KEY_D ? 2 : 3;
            if (!wk_axis(s->gun.recipe, i))
               break;
            levels.rank[i] = (levels.rank[i] + (e->shift ? WK_RANK : 1)) % (WK_RANK + 1);
         }
         s->magnification = 0;
         if (!wk_retarget(&s->gun, levels, s->tick))
            fw_game_exit(g, 1);
         break;
      }
      default:
         break;
   }
}

static void update(fw_game_t *g, bool paused)
{
   if (paused)
      return;
   Outpost *s = g->state;
   ++s->tick;
   if (s->spin)
      s->angle += .011f;
   if (s->trigger)
   {
      wk_result_t shot;
      wk_begin(&s->gun, s->tick, &shot);
      s->trigger = false;
   }
}

static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   const Outpost *s = g->state;
   fw_camera_t cam = {.pitch = -s->elevation};
   if (s->inspect)
   {
      float height = .89f;
      if (meridian(s))
      {
         // Frame the short pistol and the long rifle without zooming on recoil.
         wk_state_t resting = s->gun;
         resting.action_ticks = 0;
         wk_pose_t pose;
         if (wk_sample(&resting, s->tick, alpha, &pose))
         {
            float length = wk_socket(&pose, "muzzle")->base.z - fminf(-.14f, wk_socket(&pose, "pad")->tip.z);
            height = .20f + .54f * length;
         }
      }
      cam.ortho_height = height * s->zoom * fmaxf(1, 1.72f / fw_game_viewport(g).aspect);
      cam.eye = fw_scale(fw_camera_forward(cam), -2.3f);
   }
   else
   {
      cam.yaw = s->angle;
      // Pull inside the crate line on the sides of the road. Widen the lens
      // to maintain the courier's size, keeping room for the held barrel.
      float side = limit((fabsf(sinf(cam.yaw)) - .32f) / .66f, 0, 1);
      float radius = 5.f - 2.94f * side * side * (3 - 2 * side);
      if (s->crossing)
      {
         float across = fabsf(sinf(cam.yaw));
         radius = fminf(
             5.f, (1.78f - .76f * cosf(cam.yaw) * s->zoom * (sinf(cam.yaw) < 0 ? 1.f : -1.f)) / fmaxf(.01f, across));
         radius = fmaxf(1.94f, radius);
      }
      float power = s->magnification ? s->magnification : 1;
      cam.vertical_fov = 2 * atanf(2.48f * s->zoom / (radius * power));
      fw_vec3_t right = fw_vec3(cosf(cam.yaw), 0, sinf(cam.yaw));
      cam.eye = fw_add(fw_scale(right, .824f * s->zoom), fw_scale(fw_camera_forward(cam), -radius));
      cam.eye.y += s->crossing ? 1.51f : 1.33f;
      if (s->crossing)
         cam.eye.y = fmaxf(1.18f, cam.eye.y);
      if (s->magnification)
      {
         // Pivot in place to inspect the subject rather than orbiting the set.
         cam.yaw += s->pan_x - atan2f(.824f * s->zoom, radius);
         cam.pitch += s->pan_y + atan2f(s->crossing ? .32f : .13f, radius);
      }
   }
   return cam;
}

static bool gun(const Outpost *s, const fw_view_t *view, float alpha, fw_alloc_t *frame, fw_parts_t *parts)
{
   wk_pose_t p;
   if (!wk_sample(&s->gun, s->tick, alpha, &p))
      return false;
   fw_vec3_t center;
   fw_camera_t cam = view->camera;
   if (s->inspect)
   {
      cam = (fw_camera_t){.yaw = s->angle};
      const wk_node_t *pad = wk_socket(&p, "pad");
      float rear = meridian(s) ? -.14f : -.114f;
      if (pad)
         rear = fminf(rear, pad->tip.z);
      float mid = .5f * (wk_socket(&p, "muzzle")->base.z + rear);
      float lift = meridian(s) ? .055f - .056f * wk_socket(&p, "optic")->visibility : .057f;
      center = fw_add(fw_scale(fw_camera_forward(cam), -mid), fw_vec3(0, lift, 0));
   }
   else
   {
      float drop = meridian(s) ? .042f * wk_socket(&p, "optic")->visibility : 0;
      center = fw_add(
          cam.eye,
          fw_add(
              fw_scale(view->right, .164f), fw_add(fw_scale(view->up, -.139f - drop), fw_scale(view->forward, .287f))));
      cam.yaw -= .182f;
      cam.pitch += .056f;
   }
   fw_view_t basis = fw_view_prepare(cam, view->viewport);
   return wk_meshes(&p, meridian(s) ? &s->lever : &s->shotgun, &basis, center, s->inspect ? 1 : .668f, frame, parts);
}

static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *draw)
{
   const Outpost *s = ctx->state;
   float t = ((float)s->tick + ctx->alpha) * FW_TICK_DT;
   fw_environment_t *env = fw_alloc_push_struct(ctx->frame, fw_environment_t);
   // For the hot-metal styles, the wave takes 0.6 s to run from breech to
   // muzzle. It can continue as the new pieces cool after the morph ends.
   float phase = s->gun.morph_start ? fminf(1.f, (s->tick - s->gun.morph_start + ctx->alpha) / FW_TICKS_MS(600)) : 1.f;
   *env = (fw_environment_t){
       .ambient = {phase, .5f + .5f * sinf(s->angle), .5f - .5f * cosf(s->angle)},
       // Private sky and material shaders share this unused tint vector.
       // Zero in X is reserved for Fieldwork's unlit wireframe pass.
       .atmosphere_tint = {1.f + s->mode, t, s->crossing},
       .sun = {
           .type = FW_LIGHT_SUN,
           .direction = {-sinf(s->sun), -.946f, -cosf(s->sun)},
           .color = {1, .95f, .76f},
           .intensity = 1.13f,
           .cast_shadows = true}};
   draw->environment = env;
   draw->sun_resolution = 2048;
   draw->shadow_distance = s->inspect ? 3.4f : 16;
   if (s->inspect)
   {
      if (!gun(s, ctx->view, ctx->alpha, ctx->frame, &draw->parts))
         fprintf(stderr, "Missing turntable pose\n");
      return;
   }
   fw_part_batch_t *batches = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, PIECES);
   fw_part_pose_t *p = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, PIECES);
   for (int i = 0; i < PIECES; ++i)
   {
      p[i] = fw_part_identity();
      batches[i] = (fw_part_batch_t){.part = s->pieces[s->crossing][i], .poses = p + i, .count = 1};
   }
   float a = .168f * sinf(t * 1.93f) + .11f;
   p[HELMET].origin = fw_vec3(0, 1.54f + .027f * sinf(t * 4.2f), 0);
   if (s->crossing)
      p[HELMET].origin = fw_vec3(0, 2.16f + .008f * sinf(2.9f * t), 0);
   p[HELMET].x = fw_vec3(cosf(a), 0, -sinf(a));
   p[HELMET].z = fw_vec3(sinf(a), 0, cosf(a));
   for (int i = 0; i < 2; i++)
   {
      float k = i ? 1.f : -1.f;
      float pitch = -.37f + k * (.17f * sinf(t * 3.4f) - .12f);
      fw_part_pose_t *hand = p + LEFT_HAND + i;
      hand->origin = fw_vec3(k * .811f, .978f + k * .041f * sinf(t * 3.4f), .024f);
      if (s->crossing)
      {
         pitch = .19f * sinf(2.8f * t + k);
         hand->origin = fw_vec3(k * .692f, 1.175f + .013f * sinf(t * 3.1f), .151f);
      }
      hand->y = fw_vec3(0, cosf(pitch), sinf(pitch));
      hand->z = fw_vec3(0, -sinf(pitch), cosf(pitch));
   }
   draw->parts = (fw_parts_t){batches, PIECES};
}

static void hud(fw_game_t *g, fw_frame_overlay_t *out)
{
   Outpost *s = g->state;
   fw_ui_canvas_t *ui = &s->ui;
   fw_game_ui_begin(g, ui);
   out->ui = ui;
   const char *names[LOOKS] = {"CEL", "COMIC", "NOIR", "KILN", "DRYPOINT", "NIGHT", "FROST", "FAULT", "STORYBOOK", "ASTRAL"};
   const uint32_t ink = 0x100e20ff, paper = 0xfff8dbff, yellow = 0xffd13dff;
   float w = ui->width, h = ui->height;
   wk_result_t result;
   if (!wk_resolve(&s->gun, &result))
      return;
   char desc[120];
   const uint8_t *ranks = s->gun.levels.rank;
   if (meridian(s))
   {
      float rounds, damage, spread;
      if (!wk_stat(&result, "rounds", &rounds) || !wk_stat(&result, "damage", &damage) ||
          !wk_stat(&result, "spread", &spread))
         return;
      snprintf(
          desc,
          sizeof desc,
          "MERIDIAN  /  %s    C %u   F %u   D %u   P %u     %.0f RDS   %.0f DMG   %.2f SPREAD",
          wk_form(&result),
          ranks[0],
          ranks[1],
          ranks[2],
          ranks[3],
          rounds,
          damage,
          spread);
   }
   else
      snprintf(desc, sizeof desc, "SHOTGUN  /  %s    C %u   F %u", wk_form(&result), ranks[0], ranks[1]);
   float bar = fw_ui_text_width(FW_UI_MONO, 15, 0, desc) + 32;
   float title = fmaxf(114, fw_ui_text_width(FW_UI_HEADING, 17, 0, names[s->mode]) + 16);
   fw_ui_rect(ui, (fw_ui_rect_t){19, 19, title, 38}, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){16, 16, title, 38}, yellow);
   fw_ui_text(ui, 24, 24, FW_UI_HEADING, 17, 0, ink, names[s->mode]);
   if (w > bar + title + 44)
   {
      fw_ui_rect(ui, (fw_ui_rect_t){title + 16, 19, bar, 38}, ink);
      fw_ui_text(ui, title + 31, 28, FW_UI_MONO, 15, 0, paper, desc);
   }
   if (!s->inspect && !s->magnification)
   {
      for (int i = 0; i < 4; i++)
      {
         float x = cosf(i * 1.5707963f), y = sinf(i * 1.5707963f);
         for (int j = 0; j < 2; j++)
            fw_ui_line(
                ui, w * .5f + 6 * x, h * .5f + 6 * y, w * .5f + 13 * x, h * .5f + 13 * y, j ? 2 : 4, j ? paper : ink);
      }
   }
   const char *hint = meridian(s) ? "N Next   Space Fire   C/F/D/P Upgrade   B/M Base/Max   L Shotgun   V View   Z "
                                    "Scope   Drag Orbit   1-9/X Style   Tab Scene   H Hide"
                                  : "N  Next    Space  Fire    C/F  Upgrade    B/M  Base/Max    L  Meridian    V  View "
                                    "   Drag  Orbit    1-9/X  Style    Tab  Scene    H  Hide";
   if (s->magnification)
      hint = "Drag  Pan    Z  Lower scope    V  Inspect    1-9/X  Style    Tab  Scene    H  Hide";
   if (fw_ui_text_width(FW_UI_MONO, 14, 0, hint) + 32 >= w)
      hint = "N Next   Space Fire   L Weapon   V View   Z Scope   1-9/X Style   H Hide";
   float width = fw_ui_text_width(FW_UI_MONO, 14, 0, hint);
   if (width + 32 < w && h > 220)
   {
      fw_ui_rect(ui, (fw_ui_rect_t){(w - width) / 2 - 12, h - 46, width + 24, 31}, 0x100e20ec);
      fw_ui_text(ui, (w - width) / 2, h - 40, FW_UI_MONO, 14, 0, paper, hint);
   }
}

static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *draw, fw_frame_overlay_t *out)
{
   (void)draw;
   Outpost *s = g->state;
   if (!s->inspect && !s->magnification && !gun(s, view, fw_game_alpha(g), g->frame, &out->parts))
   {
      fw_game_exit(g, 1);
      return;
   }
   float *params = fw_alloc_push_struct_array(g->frame, float, 8);
   params[0] = s->mode;
   params[1] = !s->no_lines;
   params[2] = s->gun.action_ticks && s->tick - s->gun.action_start < 3 ? 1 : 0;
   params[3] = s->inspect ? -1 : ((float)s->tick + fw_game_alpha(g)) * FW_TICK_DT;
   params[4] = s->magnification;
   params[5] = 0;
   fw_post_pass_t *passes = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, 2);
   passes[0] = (fw_post_pass_t){s->press, params};
   passes[1] = (fw_post_pass_t){s->smooth, NULL};
   out->post = (fw_post_chain_t){passes, 2};
   if (!s->hide)
      hud(g, out);
}

fw_game_module_t outpost_module(void)
{
   return (fw_game_module_t){
       .editor_groups = "Weapons/shotgun Weapons/lever",
       .editor_catalog = rogue_editor_catalog,
       .state_size = sizeof(Outpost),
       .init = init,
       .event = input,
       .fixed_update = update,
       .camera = camera,
       .build_scene = scene,
       .overlay = overlay};
}
fw_game_config_t outpost_config(void)
{
   static const fw_hdr_t hdr = {.pbr = true};
   return (fw_game_config_t){
       .title = "RogueShooter   /   Outpost 07", .hdr = &hdr, .width = 1280, .height = 720, .resizable = true};
}
