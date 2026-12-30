#include "frontier.h"
#include <math.h>
#include <stdio.h>

// Fixed-tick game tuning. Each capacity rank installs one more chamber.
FrameSpec frontier_spec(WeaponBuild c)
{
   static const FrameSpec frames[FRONTIER_FRAMES] = {
       [PILGRIM] = {"Pilgrim", "Grip scales", 3, 2, 2, 35, 86, 3.65f, .33f, 1.36f},
       [MARSHAL] = {"Marshal", "Target sight", 6, 2, 2, 20, 74, 2.56f, .5f, 1.18f},
       [OUTRIDER] = {"Outrider", "Optic", 9, 3, 4, 31, GATE_IN + GATE_OUT, 1.14f, .92f, .94f}};
   FrameSpec v = frames[c.stage];
   v.rounds += cylinder_rank(c);
   if (c.fitted & LONG_BARREL)
      v.spread *= .70f;
   if (c.fitted & FITTING)
   {
      if (c.stage == PILGRIM)
      {
         v.recoil *= .70f;
         v.cycle -= 4;
      }
      else
         v.spread *= c.stage == OUTRIDER ? .4f : .63f;
   }
   return v;
}

bool frontier_bind(FrontierArt frames[FRONTIER_FRAMES], fw_renderer_t *renderer)
{
   const fw_part_library_t *lib = fw_renderer_load_parts(renderer, "assets/frontier.glb");
   if (!lib)
      return false;
   for (unsigned i = 0; i < FRONTIER_FRAMES; ++i)
   {
      FrontierArt *a = frames + i;
      FrameSpec spec = frontier_spec((WeaponBuild){.stage = i});
      const char *name = spec.name;
      a->spent = fw_part_find(lib, "Spent");
      a->body = frame_piece(lib, name, "Body");
      a->action = frame_piece(lib, name, "Action");
      a->hammer = frame_piece(lib, name, "Hammer");
      a->trigger = frame_piece(lib, name, "Trigger");
      a->kit = frame_piece(lib, name, "Kit");
      if (!a->spent || !a->action || !a->hammer || !a->trigger || !a->kit ||
          !frame_contact(a->body, "Grip", &a->grip) || !frame_contact(a->body, "Support", &a->support) ||
          !frame_contact(a->body, "Hammer", &a->hammer_pin) || !frame_contact(a->body, "Trigger", &a->trigger_pin))
         return false;
      for (int j = 0; j < 2; ++j)
      {
         a->tube[j] = frame_piece(lib, name, j ? "LongTube" : "Tube");
         if (!frame_contact(a->tube[j], "Tip", &a->tip[j]))
            return false;
      }
      if (spec.extra >= MAX_CYLINDERS)
         return false;
      for (unsigned j = 0; j <= spec.extra; ++j)
      {
         char suffix[24];
         unsigned n = spec.rounds + j;
         snprintf(suffix, sizeof suffix, "Drum%u", n);
         a->drum[j] = frame_piece(lib, name, suffix);
         if (!frame_contact(a->drum[j], "Chamber", &a->chamber[j]) || !frame_contact(a->drum[j], "Axis", &a->axis[j]))
            return false;
         if (i != OUTRIDER)
         {
            snprintf(suffix, sizeof suffix, "Loader%u", n);
            a->loader[j] = frame_piece(lib, name, suffix);
            snprintf(suffix, sizeof suffix, "Rounds%u", n);
            a->rounds[j] = frame_piece(lib, name, suffix);
            if (!a->loader[j] || !frame_contact(a->rounds[j], "Hold", &a->hold[j]))
               return false;
         }
      }
      if (i == OUTRIDER)
      {
         a->lever = frame_piece(lib, name, "Lever");
         a->gate = frame_piece(lib, name, "Gate");
         a->round = frame_piece(lib, name, "Round");
         if (!a->lever || !a->gate || !frame_contact(a->body, "Lever", &a->lever_pin) ||
             !frame_contact(a->body, "Gate", &a->port) || !frame_contact(a->body, "Eject", &a->eject) ||
             !frame_contact(a->round, "Hold", &a->round_hold))
            return false;
      }
      else
      {
         a->crane = frame_piece(lib, name, "Crane");
         if (!a->crane || !frame_contact(a->body, "Hinge", &a->hinge))
            return false;
      }
   }
   return true;
}

static float ramp(float t, float begin, float end)
{
   float u = fmaxf(0, fminf(1, (t - begin) / (end - begin)));
   return u * u * (3 - 2 * u);
}

// Rotate in the receiver's local coordinates, keeping the pivot in place.
static fw_part_pose_t pivot(fw_part_pose_t p, fw_vec3_t pin, float angle, bool roll)
{
   fw_vec3_t center = fw_part_point(p, pin);
   fw_vec3_t *u = roll ? &p.x : &p.y, *v = roll ? &p.y : &p.z;
   fw_vec3_t start = *u;
   float c = cosf(angle), s = sinf(angle);
   *u = fw_add(fw_scale(start, c), fw_scale(*v, s));
   *v = fw_sub(fw_scale(*v, c), fw_scale(start, s));
   p.origin = fw_sub(center, fw_sub(fw_part_point(p, pin), p.origin));
   return p;
}

// Compress entry and exit once. Repeat only the hand-to-gate motion.
float frontier_feed_phase(float elapsed, float duration)
{
   if (elapsed < GATE_IN)
      return .28f * elapsed / GATE_IN;
   if (elapsed >= duration - GATE_OUT)
      return 1 - .44f * (duration - elapsed) / GATE_OUT;
   return .28f + .28f * fmodf(elapsed - GATE_IN, GATE_FEED) / GATE_FEED;
}

static FrontierPose
rifle_pose(const FrontierArt *a, WeaponBuild c, fw_part_pose_t root, unsigned ammo, float t, float r, fw_alloc_t *frame)
{
   unsigned tube = !!(c.fitted & LONG_BARREL);
   float stroke = (ramp(t, .17f, .45f) - ramp(t, .49f, .73f)) * (1 - ramp(r, 0, .14f));
   float hammer = fmaxf(1 - ramp(t, 0, .064f), ramp(t, .18f, .37f));
   float squeeze = ramp(t, 0, .043f) - ramp(t, .11f, .24f);
   fw_part_pose_t lever = pivot(root, a->lever_pin, 1.09f * stroke, false);
   // The lever indexes one chamber on the downstroke. Bring the nearest
   // empty chamber to the gate while the support hand collects a round.
   unsigned rank = cylinder_rank(c), capacity = frontier_spec(c).rounds;
   float angle = 6.2831853f / capacity;
   float enter = ramp(r, 0, .28f) - ramp(r, .56f, 1);
   float step = (r - .28f) / .28f;
   float seated = (float)GATE_SEAT / GATE_FEED;
   float index = (1 - ramp(t, .31f, .59f)) * (1 - ramp(r, 0, .12f));
   // On the seating tick, ammo has already increased. Hold the drum at
   // its old angle, then turn to the next empty chamber as the hand leaves.
   bool inserted = r >= .28f + .28f * GATE_SEAT / GATE_FEED;
   float back = inserted ? 1 - ramp(step, seated, 1) : 0;
   float rotation = angle * (capacity - ammo - index + back) + (1.5707963f - angle) * enter;
   fw_part_pose_t drum = pivot(root, a->axis[rank], rotation, true);
   fw_part_pose_t empty = root;
   float d = ramp(t, .32f, .83f);
   empty.origin =
       fw_part_point(root, fw_add(a->eject, fw_vec3(-.214f * d, .162f * d * (1.75f - 2.35f * d), .121f * d)));
   empty = pivot(empty, fw_vec3(0, 0, 0), d * 6.45f, false);

   float seat = ramp(step, .12f, seated);
   float away = 1 - ramp(step, 0, .39f) + ramp(step, .69f, 1);
   fw_part_pose_t gate = pivot(root, a->port, -.83f * enter, false);
   fw_part_pose_t cartridge = root;
   fw_vec3_t travel = fw_vec3(
       -.028f * (1 - seat) * (1 - away) - .117f * away,
       -.248f * away * away,
       (.065f - .066f * seat) * (1 - away) + .12f * away);
   cartridge.origin = fw_part_point(root, fw_add(a->port, travel));
   fw_vec3_t load = fw_part_point(cartridge, a->round_hold);
   const fw_part_t *pieces[] = {
       a->body,
       a->action,
       a->tube[tube],
       a->drum[rank],
       a->gate,
       a->hammer,
       a->trigger,
       a->lever,
       c.fitted & FITTING ? a->kit : NULL,
       t > .32f && t < .83f && !r ? a->spent : NULL,
       step > 0 && !inserted ? a->round : NULL};
   fw_part_pose_t poses[] = {
       root,
       root,
       root,
       drum,
       gate,
       pivot(root, a->hammer_pin, .978f * hammer, false),
       pivot(root, a->trigger_pin, -.24f * squeeze, false),
       lever,
       root,
       empty,
       cartridge};
   unsigned count = sizeof pieces / sizeof *pieces;
   fw_part_batch_t *b = fw_alloc_push_struct_array(frame, fw_part_batch_t, count + 1);
   fw_part_pose_t *p = fw_alloc_push_struct_array(frame, fw_part_pose_t, count + ammo);
   unsigned n = 0;
   for (unsigned j = 0; j < count; ++j)
      if (pieces[j])
      {
         p[n] = poses[j];
         b[n] = (fw_part_batch_t){.part = pieces[j], .poses = p + n, .count = 1};
         ++n;
      }
   if (ammo)
   {
      b[n] = (fw_part_batch_t){.part = a->round, .poses = p + n, .count = ammo};
      for (unsigned j = 0; j < ammo; ++j)
      {
         fw_part_pose_t loaded = pivot(drum, a->axis[rank], -(float)(capacity - ammo + j) * angle, true);
         loaded.origin = fw_part_point(loaded, a->chamber[rank]);
         p[n + j] = loaded;
      }
      ++n;
   }
   fw_part_pose_t hand = lever;
   hand.origin = fw_part_point(lever, a->grip);
   return (FrontierPose){
       .parts = {b, n},
       .hand = hand,
       .support = fw_part_point(root, a->support),
       .load = load,
       .muzzle = fw_part_point(root, a->tip[tube]),
       .stroke = stroke};
}

FrontierPose frontier_pose(
    const FrontierArt *art,
    WeaponBuild c,
    fw_part_pose_t root,
    unsigned ammo,
    float t,
    float r,
    float inspect_open,
    fw_alloc_t *frame)
{
   const FrontierArt *a = art + c.stage;
   if (c.stage == OUTRIDER)
      return rifle_pose(a, c, root, ammo, t, r, frame);
   unsigned drum = cylinder_rank(c), tube = !!(c.fitted & LONG_BARREL);
   unsigned capacity = frontier_spec(c).rounds;
   bool single = c.stage == PILGRIM;
   float open = ramp(r, .085f, .245f) - ramp(r, .703f, .855f);
   open = fmaxf(open, inspect_open);
   float live = 1 - ramp(r, 0, .095f);
   float index = single ? ramp(t, .34f, .68f) : ramp(t, .08f, .32f);
   // The thumb resets the single-action hammer.
   // The double action rebounds briefly, then rests down between shots.
   float hammer = single ? fmaxf(1 - ramp(t, 0, .072f), index) * live * (1 - inspect_open) + ramp(r, .824f, .982f)
                         : (ramp(t, .02f, .105f) - ramp(t, .11f, .245f)) * .22f * live;
   float trigger = (ramp(t, 0, .055f) - ramp(t, .19f, .39f)) * live;
   // The cylinder, ejector and rounds follow the swing-out crane.
   fw_part_pose_t swing = pivot(root, a->hinge, 1.61f * open, true);
   float steps = (float)capacity - ammo - (1 - index) * live;
   fw_part_pose_t wheel = pivot(swing, a->axis[drum], steps * 6.2831853f / capacity, true);
   // Extract axially, then let gravity carry each case down. The full
   // loader enters from below the left wrist and separates after seating.
   float in = 1 - ramp(r, .445f, .673f);
   fw_part_pose_t fresh = wheel;
   fw_vec3_t approach = fw_vec3(-.149f * in * in, -.51f * in * in, .009f * in);
   fresh.origin = fw_part_point(root, approach);
   fresh.origin = fw_add(fw_sub(fresh.origin, root.origin), fw_part_point(wheel, fw_vec3(0, 0, .067f * in)));
   fw_part_pose_t cases = r < .27f ? wheel : fresh;
   float release = ramp(r, .675f, .81f);
   fw_part_pose_t loader = fresh;
   loader.origin = fw_part_point(fresh, fw_vec3(0, 0, .069f * release));
   loader.origin = fw_add(
       loader.origin,
       fw_sub(fw_part_point(root, fw_vec3(-.145f * release, -.51f * release * release, 0)), root.origin));
   const fw_part_t *pieces[] = {
       a->body,
       a->action,
       a->tube[tube],
       a->drum[drum],
       a->rounds[drum],
       a->hammer,
       a->trigger,
       a->crane,
       c.fitted & FITTING ? a->kit : NULL,
       r > .44f && r < .815f ? a->loader[drum] : NULL};
   fw_part_pose_t poses[] = {
       root,
       root,
       root,
       wheel,
       cases,
       pivot(root, a->hammer_pin, .39f * hammer, false),
       pivot(root, a->trigger_pin, -.25f * trigger, false),
       swing,
       root,
       loader};
   unsigned n = 0;
   bool eject = r >= .27f && r < .555f;
   unsigned size = sizeof pieces / sizeof *pieces;
   unsigned count = size + (eject ? capacity : 0);
   fw_part_batch_t *b = fw_alloc_push_struct_array(frame, fw_part_batch_t, count);
   fw_part_pose_t *p = fw_alloc_push_struct_array(frame, fw_part_pose_t, count);
   for (unsigned j = 0; j < size; j++)
      if (pieces[j])
      {
         p[n] = poses[j];
         b[n] = (fw_part_batch_t){.part = pieces[j], .poses = p + n, .count = 1};
         ++n;
      }
   if (eject)
   {
      unsigned first = n;
      for (unsigned j = 0; j < capacity; ++j)
      {
         float spin = 6.2831853f * j / capacity;
         float d = fmaxf(0, (r - .27f - .004f * (j % 4)) / .23f);
         fw_part_pose_t chamber = pivot(wheel, a->axis[drum], spin, true);
         fw_vec3_t at = a->chamber[drum];
         at.z += .103f * d;
         chamber.origin = fw_part_point(chamber, at);
         float fall = fmaxf(0, d - .21f);
         fw_vec3_t offset =
             fw_vec3((-.103f + .069f * cosf(spin)) * fall, (.074f * sinf(spin) - .52f * fall) * fall, .064f * fall);
         chamber.origin = fw_add(chamber.origin, fw_sub(fw_part_point(root, offset), root.origin));
         p[n++] = pivot(chamber, fw_vec3(0, 0, 0), fall * (4.3f + 2.1f * cosf(spin)), false);
      }
      b[first] = (fw_part_batch_t){.part = a->spent, .poses = p + first, .count = capacity};
      n = first + 1;
   }
   fw_part_pose_t hand = root;
   hand.origin = fw_part_point(root, a->grip);
   return (FrontierPose){
       .parts = {b, n},
       .hand = hand,
       .support = fw_part_point(root, a->support),
       .load = fw_part_point(loader, a->hold[drum]),
       .muzzle = fw_part_point(root, a->tip[tube]),
       .cock = single ? (ramp(t, .156f, .35f) - ramp(t, .675f, .90f)) * live : 0};
}
