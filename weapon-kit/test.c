#include "weapon.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static float stat(const wk_result_t *r, const char *name)
{
   float f;
   assert(wk_stat(r, name, &f));
   return f;
}
static wk_result_t result(const wk_state_t *s)
{
   wk_result_t r;
   assert(wk_resolve(s, &r));
   return r;
}
static bool near(fw_vec3_t a, fw_vec3_t b)
{
   fw_vec3_t d = fw_sub(a, b);
   return fw_dot(d, d) < 1e-10f;
}
static void same(const wk_pose_t *a, const wk_pose_t *b)
{
   assert(a->recipe == b->recipe && a->count == b->count);
   for (unsigned i = 0; i < a->count; i++)
   {
      const wk_node_t *x = a->nodes + i, *y = b->nodes + i;
      assert(near(x->base, y->base) && near(x->tip, y->tip) && near(x->size, y->size));
      assert(fabsf(x->pitch - y->pitch) < 1e-6f && fabsf(x->visibility - y->visibility) < 1e-6f);
      for (unsigned k = 0; k < FW_PART_WEIGHTS; ++k)
         assert(fabsf(x->keys[k] - y->keys[k]) < 1e-6f);
   }
}
static void check_pose(const wk_pose_t *p)
{
   assert(p->count > 0 && p->count <= WK_NODES);
   for (unsigned i = 0; i < p->count; i++)
   {
      const wk_node_t *n = &p->nodes[i];
      assert(isfinite(n->pitch) && isfinite(fw_dot(n->base, n->base)) && isfinite(fw_dot(n->tip, n->tip)));
      assert(n->visibility >= 0 && n->visibility <= 1);
      assert(n->size.x >= 0 && n->size.y >= 0 && n->size.z >= 0);
      fw_vec3_t d = fw_sub(n->base, n->tip);
      assert(fabsf(fw_dot(d, d) - n->size.z * n->size.z) < .00001f);
   }
}
// A socket moving inside a hidden part is insufficient. At least one
// drawable box must differ in size or placement on every upgrade.
static bool changes_geometry(const wk_pose_t *a, const wk_pose_t *b)
{
   for (unsigned i = 0; i < a->count; i++)
   {
      const wk_node_t *x = a->nodes + i, *y = b->nodes + i;
      if (x->size.z <= 0 && y->size.z <= 0)
         continue;
      if (!near(x->base, y->base) || !near(x->tip, y->tip) || !near(x->size, y->size))
         return true;
   }
   return false;
}
static void inventory(void)
{
   unsigned all = 0, edges = 0;
   for (unsigned r = 0; r < wk_count(); r++)
   {
      const char *name = wk_name(r);
      wk_state_t s;
      assert(wk_equip(&s, name, (wk_levels_t){0}));
      unsigned n = 1;
      for (unsigned i = 0; wk_axis(s.recipe, i); i++)
         n *= 6;
      for (unsigned code = 0; code < n; code++)
      {
         wk_levels_t a = {0};
         for (unsigned i = 0, k = code; i < WK_INPUTS; i++, k /= 6)
            a.rank[i] = k % 6;
         wk_state_t end;
         assert(wk_equip(&end, name, a));
         const uint64_t start = 1000u + (uint64_t)code * 200000u;
         assert(wk_retarget(&s, a, start));
         wk_result_t stats = result(&s);
         assert(wk_action(&stats) && wk_form(&stats) && stat(&stats, "use_ticks") > 0);
         wk_pose_t p, q;
         for (unsigned k = 0; k <= 32; k += 4)
         {
            assert(wk_sample(&s, start + k, .5f, &p));
            check_pose(&p);
         }
         assert(wk_sample(&s, start + 65536, 0, &p) && wk_sample(&end, 0, 0, &q));
         same(&p, &q);
         for (unsigned i = 0; wk_axis(s.recipe, i); i++)
         {
            if (!a.rank[i])
               continue;
            wk_levels_t lower = a;
            lower.rank[i]--;
            wk_state_t prior;
            assert(wk_equip(&prior, name, lower) && wk_sample(&prior, 0, 0, &q));
            if (!changes_geometry(&p, &q))
            {
               fprintf(stderr, "No geometry change on %s / %s at build %u\n", name, wk_axis(s.recipe, i), code);
               assert(0);
            }
            edges++;
         }
         wk_result_t e;
         assert(wk_begin(&s, start + 65537, &e));
         assert(!wk_begin(&s, start + 65537, &e));
         wk_state_t copy;
         memcpy(&copy, &s, sizeof s);
         for (unsigned k = 0; k <= 4; k++)
         {
            float t = k * .25f * s.action_ticks;
            assert(wk_sample(&s, s.action_start + (unsigned)t, t - floorf(t), &p));
            assert(wk_sample(&copy, s.action_start + (unsigned)t, t - floorf(t), &q));
            check_pose(&p);
            same(&p, &q);
         }
         assert(!memcmp(&copy, &s, sizeof s));
         assert(wk_begin(&copy, s.action_start + s.action_ticks, &e));
      }
      all += n;
      printf("%s  %u builds\n", name, n);
   }
   printf("Checked %u builds and %u single-rank upgrades\n", all, edges);
}
static void stages(void)
{
   wk_state_t s;
   wk_pose_t a, b;
   assert(wk_equip(&s, "shotgun", (wk_levels_t){0}));
   assert(wk_retarget(&s, (wk_levels_t){{5, 5}}, 0));
   wk_result_t r = result(&s);
   assert(!strcmp(wk_action(&r), "self_load"));
   assert(wk_sample(&s, 4, 0, &a));
   assert(wk_socket(&a, "muzzle")->base.y > 0 && !wk_socket(&a, "cap")->visibility);
   assert(wk_sample(&s, 11, 0, &a));
   assert(fabsf(wk_socket(&a, "cap")->visibility - .5f) < .0001f && !wk_socket(&a, "shroud")->visibility);
   assert(wk_sample(&s, 18, 0, &a));
   assert(wk_socket(&a, "shroud")->visibility > 0 && !wk_socket(&a, "secondary")->visibility);
   // Full reverse visits the same intermediate poses in reverse order.
   wk_state_t reverse = s;
   assert(wk_retarget(&reverse, (wk_levels_t){0}, 22));
   for (unsigned i = 0; i <= 22; i++)
   {
      assert(wk_sample(&s, i, 0, &a) && wk_sample(&reverse, 44 - i, 0, &b));
      same(&a, &b);
   }
   // Reversing while a stage is half open must be continuous.
   assert(wk_sample(&s, 11, 0, &a) && wk_retarget(&s, (wk_levels_t){0}, 11));
   assert(wk_sample(&s, 11, 0, &b));
   same(&a, &b);
}
static void action_and_morph(void)
{
   wk_state_t s;
   wk_pose_t a, b;
   wk_result_t shot;
   assert(wk_equip(&s, "shotgun", (wk_levels_t){{3, 2}}));
   assert(wk_begin(&s, 10, &shot));
   assert(!strcmp(wk_action(&shot), "pump") && stat(&shot, "shells") == 5);
   assert(wk_sample(&s, 10, 0, &a) && wk_sample(&s, 31, .5f, &b));
   assert(wk_socket(&b, "fore")->base.z < wk_socket(&a, "fore")->base.z - .07f);
   assert(wk_retarget(&s, (wk_levels_t){{5, 5}}, 32));
   wk_result_t now = result(&s);
   assert(!strcmp(wk_action(&now), "self_load") && stat(&now, "shells") == 8);
   assert(!strcmp(wk_action(&shot), "pump") && s.action_ticks == 43);
   assert(wk_sample(&s, 39, 0, &a));
   assert(wk_retarget(&s, (wk_levels_t){{1, 3}}, 39));
   assert(wk_sample(&s, 39, 0, &b));
   same(&a, &b);
   assert(near(wk_socket(&b, "muzzle")->base, wk_socket(&b, "upper")->tip));
   assert(!wk_retarget(&s, (wk_levels_t){{1, 6}}, 40));
   assert(!wk_equip(&s, "bad_recipe", (wk_levels_t){0}));
   assert(wk_equip(&s, "patrol", (wk_levels_t){{5, 5}}));
   now = result(&s);
   assert(stat(&now, "shells") == 7 && stat(&now, "pellets") == 6);
   assert(wk_sample(&s, 0, 0, &a) && wk_socket(&a, "stripe") && !wk_socket(&a, "indicator_7")->visibility);
   for (int c = 0; c <= 5; c++)
      for (int r = 0; r <= 5; r++)
      {
         assert(wk_equip(&s, "shotgun", (wk_levels_t){{c, r}}));
         now = result(&s);
         assert(!strcmp(wk_action(&now), c >= 4 && r >= 4 ? "self_load" : c ? "pump" : "break_open"));
      }
   assert(wk_equip(&s, "revolver", (wk_levels_t){{0, 0, 0}}) && wk_sample(&s, 0, 0, &a));
   assert(near(
       fw_scale(fw_add(wk_socket(&a, "chamber_0")->base, wk_socket(&a, "chamber_2")->base), .5f),
       wk_socket(&a, "cylinder")->base));
   assert(wk_equip(&s, "melee", (wk_levels_t){{5, 0, 5, 5}}) && wk_sample(&s, 0, 0, &a));
   now = result(&s);
   assert(!strcmp(wk_form(&now), "halberd"));
   assert(fabsf(wk_socket(&a, "tip")->base.z - stat(&now, "reach")) < .0001f);
   assert(wk_equip(&s, "throwable", (wk_levels_t){{2, 3, 5, 5}}));
   now = result(&s);
   assert(!strcmp(wk_form(&now), "gravity_swarm") && stat(&now, "pulses") == 6);
}
static void meridian(void)
{
   wk_state_t s;
   wk_pose_t a, b;
   wk_result_t shot;
   for (unsigned c = 0; c <= WK_RANK; c++)
      for (unsigned d = 0; d <= WK_RANK; d++)
         for (unsigned p = 0; p <= WK_RANK; p++)
         {
            assert(wk_equip(&s, "lever", (wk_levels_t){{c, 1, d, p}}));
            wk_result_t r = result(&s);
            bool scope = c && p >= 3, sniper = c && p >= 4 && d >= 4;
            const char *form = !c ? "single_shot" : sniper ? "sniper" : scope ? "marksman" : "lever_action";
            assert(!strcmp(wk_form(&r), form));
            assert(!strcmp(wk_action(&r), c ? "lever_cycle" : "break_open"));
            assert(wk_sample(&s, 0, 0, &a));
            assert(wk_socket(&a, "loop")->visibility == !!c);
            assert(wk_socket(&a, "optic")->visibility == scope);
            assert(wk_socket(&a, "bipod")->visibility == sniper);
            assert(wk_socket(&a, "muzzle")->visibility == 1);
            assert(near(wk_socket(&a, "muzzle")->base, wk_socket(&a, "brake")->tip));
         }

   assert(wk_equip(&s, "lever", (wk_levels_t){0}));
   assert(wk_begin(&s, 0, &shot) && stat(&shot, "rounds") == 1);
   assert(wk_sample(&s, 0, 0, &a) && wk_sample(&s, 58, .5f, &b));
   assert(wk_socket(&b, "barrel")->pitch < -.44f && !wk_socket(&b, "loop")->visibility);
   assert(near(wk_socket(&a, "hinge")->base, wk_socket(&b, "hinge")->base));

   // Grip before loop, then scope before muzzle brake, including a direct jump.
   assert(wk_retarget(&s, (wk_levels_t){{5, 5, 5, 5}}, 80));
   assert(wk_sample(&s, 88, 0, &a));
   assert(wk_socket(&a, "handle")->keys[0] == 1 && !wk_socket(&a, "loop")->visibility);
   assert(wk_sample(&s, 96, 0, &a));
   assert(wk_socket(&a, "loop")->visibility == 1 && !wk_socket(&a, "optic")->visibility);
   assert(wk_sample(&s, 104, 0, &a));
   assert(wk_socket(&a, "optic")->visibility == 1 && !wk_socket(&a, "brake")->visibility);
   assert(wk_sample(&s, 112, 0, &a));
   assert(wk_socket(&a, "brake")->visibility == 1);

   assert(wk_begin(&s, 112, &shot) && stat(&shot, "rounds") == 8 && stat(&shot, "damage") == 126);
   assert(wk_sample(&s, 130, 0, &b));
   assert(near(wk_socket(&a, "lever")->base, wk_socket(&b, "lever")->base));
   assert(wk_socket(&b, "loop")->tip.y < wk_socket(&a, "loop")->tip.y - .1f);
   assert(wk_socket(&b, "bolt")->base.z < wk_socket(&a, "bolt")->base.z - .05f);
   assert(wk_sample(&s, 148, 0, &b));
   same(&a, &b);
   assert(wk_retarget(&s, (wk_levels_t){0}, 149));
   for (unsigned i = 0; i <= 32; i++)
   {
      assert(wk_sample(&s, 149 + i, 0, &a));
      assert(near(wk_socket(&a, "muzzle")->base, wk_socket(&a, "brake")->tip));
      wk_state_t interrupted = s;
      assert(wk_retarget(&interrupted, (wk_levels_t){{1, 0, 2, 3}}, 149 + i));
      assert(wk_sample(&interrupted, 149 + i, 0, &b));
      same(&a, &b);
   }
}
static void forge(void)
{
   wk_state_t s;
   wk_pose_t a, b;
   wk_result_t shot;
   assert(wk_equip(&s, "forge", (wk_levels_t){0}));
   const uint32_t frame = s.recipe;
   // On the compact path the cylinder and lower rib emerge together.
   // The slide retreats continuously and stays behind the end of the barrel.
   float last_slide = 1;
   for (int i = 0; i <= 100; i++)
   {
      float t = i / 100.f;
      assert(wk_drive(&s, (float[]){1 + 2 * t, 1, 1 + t, 1}) && wk_sample(&s, 0, 0, &a));
      const wk_node_t *slide = wk_socket(&a, "slide_shell");
      const wk_node_t *rib = wk_socket(&a, "underlug");
      assert(slide && rib && slide->size.z < wk_socket(&a, "barrel")->size.z);
      assert(rib->visibility == wk_socket(&a, "cylinder")->visibility);
      assert(slide->visibility <= last_slide && last_slide - slide->visibility < .03f);
      assert(i || slide->visibility == 1);
      last_slide = slide->visibility;
   }
   assert(last_slide == 0);
   const float pump[] = {5, 2, 4, 0}, sniper[] = {5, 1, 2, 5}, mid[] = {5, 1.5f, 3, 2.5f};
   assert(wk_drive(&s, pump) && wk_begin(&s, 1, &shot));
   assert(!strcmp(wk_action(&shot), "pump") && s.action_ticks == 30);
   assert(wk_drive(&s, mid));
   wk_result_t v = result(&s);
   assert(!strcmp(wk_form(&v), "slug_rifle") && stat(&v, "rounds") == 10 && stat(&v, "use_ticks") == 37);
   assert(stat(&v, "spread") == 1.5f && !wk_begin(&s, 30, &v) && s.action_ticks == 30);
   assert(wk_sample(&s, 31, 0, &a));
   assert(wk_socket(&a, "loop")->visibility > .5f && wk_socket(&a, "pump")->visibility > 0);
   assert(fabsf(wk_socket(&a, "optic")->visibility - .475f) < 1e-5f);
   assert(wk_drive(&s, sniper));
   v = result(&s);
   assert(!strcmp(wk_form(&v), "sniper") && stat(&v, "rounds") == 6);
   assert(!strcmp(wk_action(&shot), "pump") && stat(&shot, "rounds") == 18);
   // Scrubbing from the opposite direction produces exactly the same hybrid.
   assert(wk_drive(&s, mid) && wk_sample(&s, 31, 0, &b));
   same(&a, &b);
   wk_state_t copy = s;
   assert(!wk_drive(&s, (float[]){0, 0, NAN, 0}) && !wk_drive(&s, (float[]){1, 2, 3, 5.1f}));
   assert(!wk_drive(&s, (float[]){-.1f, 0, 0, 0}) && !memcmp(&s, &copy, sizeof s));
   // A normal integer upgrade can interrupt direct input, even to the same floor ranks.
   assert(wk_retarget(&s, s.levels, 31) && wk_sample(&s, 31, 0, &b));
   same(&a, &b);
   assert(wk_sample(&s, 80, 0, &b) && changes_geometry(&a, &b));
   for (int i = 0; i <= 500; i++)
   {
      float t = i / 500.f;
      assert(wk_drive(&s, (float[]){5, 2 - t, 4 - 2 * t, 5 * t}) && wk_sample(&s, 81, 0, &b));
      check_pose(&b);
      assert(b.recipe == frame && near(wk_socket(&b, "muzzle")->base, wk_socket(&b, "brake")->tip));
      if (i)
         for (unsigned k = 0; k < a.count; k++)
            assert(fabsf(a.nodes[k].visibility - b.nodes[k].visibility) < .05f);
      a = b;
   }
   assert(wk_equip(&s, "shotgun", (wk_levels_t){0}) && !wk_drive(&s, mid));
}

static void fieldwork(void)
{
   fw_alloc_t *frame = fw_alloc_create("weapon_test", 1u << 20, 1u << 16);
   assert(frame);
   fw_view_t v =
       fw_view_prepare((fw_camera_t){.eye = {5, 2, -3}, .yaw = .7f, .pitch = .31f}, (fw_viewport_t){1280, 720, 0});
   for (unsigned i = 0; i < wk_count(); i++)
   {
      wk_state_t s;
      assert(wk_equip(&s, wk_name(i), (wk_levels_t){0}));
      for (unsigned j = 0; wk_axis(s.recipe, j); j++)
         s.levels.rank[j] = 5;
      wk_pose_t p;
      assert(wk_sample(&s, 65536, 0, &p));
      fw_instance_t first = {.size = {1, 1, 1}};
      fw_frame_overlay_t overlay = {.boxes = &first, .box_count = 1};
      assert(wk_overlay(&p, &v, fw_vec3(.13f, -.15f, .54f), .5f, frame, &overlay));
      assert(overlay.box_count > 1 && overlay.box_count <= p.count + 1 && overlay.boxes[0].size.y == 1);
      fw_rigid_batch_t batch;
      assert(wk_world_batch(&p, fw_vec3(1, 2, 3), .65f, 1, frame, &batch));
      assert(batch.count + 1 == overlay.box_count && batch.flags == FW_RIGID_DRAW);
      for (unsigned j = 1; j < overlay.box_count; j++)
      {
         const fw_instance_t *box = overlay.boxes + j;
         assert(box->size.x > 0 && box->size.y > 0 && box->size.z > 0 && isfinite(box->tilt));
      }
      fw_alloc_reset(frame);
   }
   fw_alloc_release(frame);
}
int main(void)
{
   inventory();
   stages();
   action_and_morph();
   meridian();
   forge();
   fieldwork();
   puts("Resolvers, interrupted transitions, action timing and Fieldwork submissions passed.");
}
