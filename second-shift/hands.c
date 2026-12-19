#include "station.h"
#include <stdio.h>
#include <string.h>

static float ease(float a, float b, float x)
{
   float t = fminf(1, fmaxf(0, (x - a) / (b - a)));
   return t * t * (3 - 2 * t);
}

static fw_vec3_t unit(fw_vec3_t v)
{
   return fw_scale(v, 1 / fmaxf(.00001f, sqrtf(fw_dot(v, v))));
}
static fw_vec3_t cross(fw_vec3_t a, fw_vec3_t b)
{
   return fw_vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static fw_vec3_t blend(fw_vec3_t a, fw_vec3_t b, float t)
{
   return fw_add(fw_scale(a, cosf(t)), fw_scale(b, sinf(t)));
}
static void tilt(fw_view_t *v, float pitch, float roll)
{
   fw_vec3_t up = v->up;
   v->up = blend(up, v->forward, -pitch);
   v->forward = blend(v->forward, up, pitch);
   up = v->up;
   v->up = blend(up, v->right, -roll);
   v->right = blend(v->right, up, roll);
}
static fw_vec3_t point(const fw_view_t *v, fw_vec3_t origin, fw_vec3_t p)
{
   return fw_add(origin, fw_add(fw_scale(v->right, p.x), fw_add(fw_scale(v->up, p.y), fw_scale(v->forward, p.z))));
}

static fw_part_pose_t glove(const fw_view_t *v, fw_vec3_t where, float size, float angle)
{
   fw_view_t basis = *v;
   tilt(&basis, angle, 0);
   return (fw_part_pose_t){
       .origin = where,
       .x = fw_scale(basis.right, size),
       .y = fw_scale(basis.up, size),
       .z = fw_scale(basis.forward, -size)};
}

// Only the length axis changes with the reach. Keep the cuff round.
static fw_part_pose_t sleeve(const fw_view_t *v, fw_vec3_t wrist, float side)
{
   fw_vec3_t elbow = point(v, v->camera.eye, fw_vec3(.31f * side, -.36f, .075f));
   fw_vec3_t z = unit(fw_sub(wrist, elbow)), x = unit(cross(v->up, z)), y = cross(z, x);
   return (fw_part_pose_t){
       .origin = wrist, .x = fw_scale(x, .79f), .y = fw_scale(y, .79f), .z = fw_scale(fw_sub(wrist, elbow), 2.56f)};
}

static void add(fw_part_batch_t *b, unsigned *n, const fw_part_t *mesh, fw_part_pose_t *poses, fw_part_pose_t p)
{
   poses[*n] = p;
   b[*n] = (fw_part_batch_t){.part = mesh, .poses = poses + *n, .count = 1};
   ++*n;
}

static fw_vec3_t middle(const wk_node_t *n, float t)
{
   return fw_lerp(n->base, n->tip, t);
}
static void slide(wk_pose_t *pose, const char *name, fw_vec3_t d)
{
   const wk_node_t *node = wk_socket(pose, name);
   if (!node)
      return;
   wk_node_t *n = pose->nodes + (node - pose->nodes);
   n->base = fw_add(n->base, d);
   n->tip = fw_add(n->tip, d);
}

static fw_vec3_t hinge(fw_vec3_t p, fw_vec3_t pivot, float a)
{
   fw_vec3_t d = fw_sub(p, pivot);
   return fw_add(pivot, fw_vec3(d.x, d.y * cosf(a) + d.z * sinf(a), d.z * cosf(a) - d.y * sinf(a)));
}

// Animate just the sampled copy. Morph tracks and the next shot stay independent.
static void open_breech(wk_pose_t *p, float a)
{
   const wk_node_t *body = wk_socket(p, "body");
   if (!body)
      return;
   fw_vec3_t pivot = body->tip;
   for (unsigned i = 0; i < p->count; i++)
   {
      wk_node_t *n = p->nodes + i;
      if (n->base.z < pivot.z - .002f || n == body)
         continue;
      n->base = hinge(n->base, pivot, a);
      n->tip = hinge(n->tip, pivot, a);
      n->pitch += a;
   }
}

static void panel(Station *s, fw_game_t *g, const wk_result_t *result, float progress)
{
   if (fw_game_paused(g))
      return;
   Loadout *k = &s->arsenal.kit;
   Weapon *w = &k->weapons[k->slot];
   fw_ui_canvas_t *ui = &s->shift.relay.hud;
   float x = ui->width - 278, y = ui->height - 72;
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){x - 1, y - 1, 258, 52}, 5, 0x241f32ff);
   char text[100];
   snprintf(text, sizeof text, "%u   %s   /   %s", 1 + k->slot, weapon_names[k->slot], wk_form(result));
   for (char *c = text; *c; c++)
      if (*c == '_')
         *c = ' ';
   fw_ui_text(ui, x + 12, y + 4, FW_UI_HEADING, 15, 0, 0xffedcfff, text);
   char ammo[30] = "Blade";
   if (k->reload_ticks)
      snprintf(ammo, sizeof ammo, "Loading");
   else if (k->slot != MELEE)
      snprintf(ammo, sizeof ammo, "%u / %u", w->ammo, weapon_capacity(&w->gun));
   snprintf(
       text,
       sizeof text,
       "%s    T  %s %u    Y  +1 (%u)",
       ammo,
       wk_axis(w->gun.recipe, k->axis),
       w->gun.levels.rank[k->axis],
       s->shift.tickets);
   fw_ui_text(ui, x + 12, y + 26, FW_UI_BODY, 14, 0, 0xffca87ff, text);
   if (k->reload_ticks)
      fw_ui_rect(ui, (fw_ui_rect_t){x, y + 47, 256 * progress, 3}, 0x73ffe1ff);
}

void arsenal_overlay(fw_game_t *g, const fw_view_t *v, fw_frame_overlay_t *out)
{
   Station *s = g->state;
   Arsenal *a = &s->arsenal;
   Loadout *k = &a->kit;
   const wk_state_t *gun = &k->weapons[k->slot].gun;
   uint64_t tick = s->shift.relay.encounter->run.time.game_ticks;
   float alpha = fw_game_alpha(g);
   wk_pose_t p;
   wk_result_t result;
   if (!wk_sample(gun, tick, alpha, &p) || !wk_resolve(gun, &result))
      return;
   const char *action = wk_action(&result);
   bool melee = k->slot == MELEE, thrown = k->slot == THROWABLE;
   float cycle = gun->action_ticks ? fminf(1, (tick - gun->action_start + alpha) / gun->action_ticks) : 1;
   float reload = k->reload_ticks ? (tick - k->reload + alpha) / k->reload_ticks : 0;
   float raise = ease(0, .26f, reload) - ease(.71f, 1, reload);
   float reach = ease(.08f, .31f, reload) - ease(.68f, .92f, reload);
   float extract = ease(.22f, .42f, reload) - ease(.47f, .68f, reload);
   float latch = ease(.62f, .68f, reload) - ease(.68f, .81f, reload);
   float draw = k->draw ? 1 - ease(0, 15, (float)tick + alpha - k->draw) : 0;
   float shot = gun->action_ticks ? tick - gun->action_start + alpha : 100;
   float kick = melee || thrown ? 0 : (ease(0, 1.6f, shot) - ease(1.6f, 10, shot));
   float breath = sinf((tick % 36000 + alpha) * .034f);
   float stride = k->stride + k->run * .206f * alpha;
   float sway = k->run * sinf(stride), bob = k->run * cosf(2 * stride);
   float swing = melee ? sinf(cycle * 6.283185f) * sinf(cycle * 3.14159f) : 0;
   float toss = thrown ? ease(.19f, .43f, cycle) - ease(.52f, .94f, cycle) : 0;
   float size = melee ? .61f : .72f;
   fw_vec3_t origin = point(
       v,
       v->camera.eye,
       fw_vec3(
           .153f + .017f * sway - .052f * raise - .013f * k->sway + .08f * swing,
           -.123f + .003f * breath - .009f * bob - .014f * k->run - .021f * k->lift - .035f * k->land + .035f * raise -
               .019f * latch - .21f * draw + .013f * kick + .06f * toss,
           .405f - .027f * kick - .029f * raise + .006f * bob + .09f * toss));
   fw_view_t basis = *v;
   float yaw = (melee ? -.48f : -.175f) + .025f * sway - .30f * raise + .4f * swing - .04f * k->sway;
   basis.forward = blend(v->forward, v->right, yaw);
   basis.right = blend(v->right, v->forward, -yaw);
   float pitch = .038f + .053f * kick - .024f * k->run + .052f * k->lift - .07f * k->land + .21f * raise - .39f * draw;
   tilt(
       &basis,
       pitch + (melee    ? .59f
                : thrown ? .56f
                         : 0),
       (melee ? .31f : 0) + .044f * sway + .06f * k->sway - .66f * raise + .05f * kick + .21f * swing);

   const wk_node_t *mag = wk_socket(&p, "boxmag");
   if (!mag)
      mag = wk_socket(&p, "magazine");
   if (!mag || mag->visibility < .42f)
      mag = wk_socket(&p, "drum");
   if (mag && mag->visibility < .42f)
      mag = NULL;
   const wk_node_t *cylinder = wk_socket(&p, "cylinder");
   bool drum = cylinder && cylinder->visibility > .45f;
   if (reload)
   {
      if (!strcmp(action, "break_open"))
         open_breech(&p, -.48f * raise);
      if (mag)
      {
         fw_vec3_t offset = fw_vec3(-.084f * extract, -.23f * extract, .025f * extract);
         slide(&p, "boxmag", offset);
         slide(&p, "magazine", offset);
         slide(&p, "foot", offset);
         slide(&p, "drum", offset);
      }
      if (drum)
      {
         fw_vec3_t offset = fw_vec3(-.101f * reach, 0, 0);
         slide(&p, "cylinder", offset);
         const wk_node_t *first = wk_socket(&p, "chamber");
         if (first)
            for (unsigned j = first - p.nodes; j < p.count && j < (unsigned)(first - p.nodes) + 12; j++)
            {
               p.nodes[j].base = fw_add(p.nodes[j].base, offset);
               p.nodes[j].tip = fw_add(p.nodes[j].tip, offset);
            }
      }
      slide(&p, "bolt", fw_vec3(0, 0, -.077f * latch));
   }
   fw_parts_t weapon = {0};
   if (!(thrown && cycle > .4f && cycle < .78f))
      wk_meshes(&p, &a->art[k->slot], &basis, origin, size, g->frame, &weapon);
   fw_part_batch_t *b = fw_alloc_push_struct_array(g->frame, fw_part_batch_t, weapon.count + 7);
   fw_part_pose_t *poses = fw_alloc_push_struct_array(g->frame, fw_part_pose_t, 7);
   unsigned n = 0;
   const wk_node_t *handle = wk_socket(&p, "handle"), *fore = wk_socket(&p, "fore"), *pump = wk_socket(&p, "pump");
   fw_vec3_t grip =
       handle ? middle(handle, .38f) : middle(wk_socket(&p, melee ? "haft" : "core"), melee ? .052f : .46f);
   float angle = handle ? handle->pitch + 1.97f : (melee ? wk_socket(&p, "haft")->pitch : 0) - 1.48f;
   if (!strcmp(action, "lever_cycle"))
      grip.y -= .047f * sinf(cycle * 3.14159f);
   fw_part_pose_t right = glove(&basis, point(&basis, origin, fw_scale(grip, size)), size, angle);
   add(b, &n, a->hands[GRIP], poses, right);
   fw_part_pose_t trigger = right;
   trigger.origin = fw_part_point(right, fw_vec3(0, 0, .017f * kick));
   add(b, &n, a->hands[TRIGGER], poses, trigger);
   add(b, &n, a->hands[SLEEVE], poses, sleeve(v, fw_part_point(right, fw_vec3(.054f, -.052f, .09f)), 1));

   fw_vec3_t hold = fw_vec3(-.016f, -.067f, .081f);
   if (handle)
   {
      const wk_node_t *barrel = wk_socket(&p, "barrel");
      if (barrel)
         hold = fw_lerp(hold, fw_vec3(0, -.033f, .265f), ease(.17f, .49f, barrel->size.z));
      if (fore)
         hold = fw_lerp(hold, middle(fore, .51f), fore->visibility);
      if (pump)
         hold = fw_lerp(hold, middle(pump, .52f), pump->visibility);
      const wk_node_t *shroud = wk_socket(&p, "shroud");
      if (shroud)
         hold = fw_lerp(hold, fw_vec3(0, -.045f, .348f), shroud->visibility);
   }
   else if (melee)
      hold = middle(wk_socket(&p, "haft"), .42f);
   else
      hold = fw_vec3(-.093f, -.061f, .07f);
   fw_vec3_t feed = mag ? middle(mag, .61f) : drum ? middle(cylinder, .48f) : fw_vec3(-.018f, -.046f, .118f);
   feed = fw_add(feed, fw_vec3(-.029f, -.041f, 0));
   if (!mag)
      feed = fw_add(feed, fw_vec3(-.115f * extract, -.202f * extract, -.04f * extract));
   if (!strcmp(action, "break_open"))
      feed = fw_add(feed, fw_vec3(-.007f, .095f * reach, 0));
   hold = fw_lerp(hold, feed, reach);
   hold.x -= .037f * sinf(reload * 3.14159f);
   if (!melee || wk_socket(&p, "haft")->size.z > .43f)
   {
      fw_part_pose_t left = glove(
          &basis,
          point(&basis, origin, fw_scale(hold, size)),
          size,
          (melee ? wk_socket(&p, "haft")->pitch : 0) - .41f * reach);
      add(b, &n, a->hands[CRADLE], poses, left);
      add(b, &n, a->hands[SLEEVE], poses, sleeve(v, fw_part_point(left, fw_vec3(-.046f, -.067f, .083f)), -1));
      if (!mag && !thrown && reload > .39f && reload < .71f)
      {
         fw_part_pose_t round = left;
         round.origin = fw_part_point(left, fw_vec3(0, -.011f, .02f));
         add(b, &n, a->hands[LOAD], poses, round);
      }
   }
   const wk_node_t *muzzle = wk_socket(&p, "muzzle");
   if (muzzle && shot < 3)
   {
      float flash = size * (1 - ease(0, 3, shot));
      if (flash > .002f)
         add(b,
             &n,
             a->hands[FLASH],
             poses,
             glove(&basis, point(&basis, origin, fw_scale(muzzle->tip, size)), flash, muzzle->pitch));
   }
   if (weapon.count)
      memcpy(b + n, weapon.batches, weapon.count * sizeof(*b));
   out->parts = (fw_parts_t){b, n + weapon.count};
   out->boxes = NULL;
   out->box_count = 0;
   panel(s, g, &result, reload);
}

void arsenal_world(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Station *s = ctx->state;
   const Charge *c = &s->arsenal.kit.charge;
   if (!c->active)
      return;
   uint64_t tick = s->shift.relay.encounter->run.time.game_ticks;
   wk_pose_t p;
   fw_parts_t parts;
   fw_view_t basis = *ctx->view;
   tilt(&basis, (tick - c->born + ctx->alpha) * .2f, 0);
   float size = c->detonate ? 1.6f + 2.8f * sinf(((tick - c->detonate) % 6 + ctx->alpha) * .52f) : 1;
   if (!wk_sample(&c->model, tick, ctx->alpha, &p) ||
       !wk_meshes(&p, &s->arsenal.art[THROWABLE], &basis, c->position, size, ctx->frame, &parts))
      return;
   unsigned n = scene->parts.count;
   fw_part_batch_t *all = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, n + parts.count);
   if (n)
      memcpy(all, scene->parts.batches, n * sizeof(*all));
   memcpy(all + n, parts.batches, parts.count * sizeof(*all));
   scene->parts = (fw_parts_t){all, n + parts.count};
}
