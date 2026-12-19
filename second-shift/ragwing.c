// Ragwing shares combat, picking and debris with the ground pack. Flight is
// steered in 3D and the live rig is assembled from the actual fracture meshes.
#include "station.h"

enum
{
   LOCK_TICKS = 26,
   PASS_TICKS = 37,
   CLIMB_TICKS = 67
};

static float ease(float x)
{
   x = fmaxf(0, fminf(1, x));
   return x * x * (3 - 2 * x);
}

static float length(fw_vec3_t v)
{
   return sqrtf(fw_dot(v, v));
}

static fw_vec3_t unit(fw_vec3_t v)
{
   return fw_scale(v, 1 / fmaxf(.001f, length(v)));
}

static bool busy(const Station *s, const Minion *self, uint64_t now)
{
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      const Minion *b = &s->habitat->animals[i];
      if (b == self || b->breed != RAGWING || b->room != self->room || b->released || b->struck)
         continue;
      if (b->behavior == WINDUP || b->behavior == LEAP || (b->behavior == RECOVER && now - b->since < 19))
         return true;
   }
   return false;
}

static void climb(Minion *b, uint64_t now, fw_vec3_t toward, float side)
{
   b->behavior = RECOVER;
   b->since = now;
   b->velocity = fw_vec3(-toward.x * 2.6f + side * toward.z, 2.8f, -toward.z * 2.6f - side * toward.x);
}

// Probe the body and both shoulders. A blocked attack is spent, never a
// teleport through a post. Outside a dive, slide along the obstruction.
static bool fly(Minion *b, const RelayEncounter *e, fw_vec3_t across)
{
   float distance = length(b->velocity) * FW_TICK_DT;
   if (distance < .00001f)
      return true;
   fw_vec3_t dir = unit(b->velocity);
   fw_vec3_t chest = fw_add(b->feet, fw_vec3(0, .19f, 0));
   for (int j = -1; j <= 1; j++)
   {
      fw_vec3_t start = fw_add(chest, fw_scale(across, j * .164f));
      fw_ray_hit_t hit = fw_physics_ray_fixed(e->world, start, dir, distance + .218f);
      if (!hit.body)
         continue;
      float approach = fw_dot(b->velocity, hit.normal);
      if (approach < 0)
         b->velocity = fw_sub(b->velocity, fw_scale(hit.normal, approach * 1.1f));
      return false;
   }
   b->feet = fw_add(b->feet, fw_scale(b->velocity, FW_TICK_DT));
   return true;
}

void ragwing_step(Station *s, Minion *b, fw_vec3_t player, unsigned index)
{
   RelayEncounter *e = s->shift.relay.encounter;
   uint64_t now = e->run.time.game_ticks;
   unsigned age = now - b->since;
   b->previous = b->feet;
   b->previous_yaw = b->yaw;
   b->previous_wing = b->wing;
   float phase = now * FW_TICK_DT * 2.3f + index * 2.4f;
   float side = index % 2 ? -1 : 1;
   // Aim at chest height. The body center is 19 cm above its rig origin.
   fw_vec3_t offset = fw_sub(fw_add(player, fw_vec3(0, .17f, 0)), b->feet);
   float distance = length(offset);
   fw_vec3_t direction = unit(offset);
   fw_vec3_t towards = unit(fw_vec3(offset.x, 0, offset.z));
   fw_vec3_t across = fw_vec3(towards.z, 0, -towards.x);
   bool clear = distance < .001f ||
                !fw_physics_ray_fixed(e->world, fw_add(b->feet, fw_vec3(0, .19f, 0)), direction, distance).body;
   if (b->behavior != LEAP)
   {
      float turn = remainderf(atan2f(offset.x, offset.z) - b->yaw, 6.2831853f);
      b->yaw += fmaxf(-.12f, fminf(.12f, turn * .21f));
   }
   if (b->behavior == WATCHING)
   {
      if (now < b->ready || distance > 10.5f || !clear)
         return;
      b->behavior = CHASING;
      b->since = now;
      age = 0;
   }

   fw_vec3_t goal = {0};
   if (b->behavior == CHASING)
   {
      // Close from above, moving across the sightline. Surround a stationary
      // player without stacking all the moths on the same approach.
      float approach = fmaxf(-2.4f, fminf(3.8f, (distance - 2.96f) * 1.9f));
      goal = fw_add(fw_scale(towards, approach), fw_scale(across, side * (.9f + .54f * sinf(phase))));
      goal.y = fmaxf(-2, fminf(2, 3 * (offset.y + .82f + .20f * cosf(phase))));
      for (unsigned i = 0; i < ROOSTS; i++)
      {
         const Minion *other = s->habitat->animals + i;
         if (other == b || other->room != b->room || other->breed != RAGWING || other->struck || other->released)
            continue;
         fw_vec3_t away = fw_sub(b->feet, other->feet);
         goal = fw_add(goal, fw_scale(unit(away), fmaxf(0, 1.55f - length(away)) * 2.2f));
      }
      if (age >= 37 && distance < 4.25f && clear && !busy(s, b, now))
      {
         b->behavior = WINDUP;
         b->since = now;
         age = 0;
      }
   }
   if (b->behavior == WINDUP)
   {
      // A short backward check buys time to see the still wings and fangs.
      goal = fw_scale(direction, -1.6f * (1 - ease(age / 17.f)));
      if (!clear)
         climb(b, now, towards, side);
      else if (age >= LOCK_TICKS)
      {
         b->behavior = LEAP;
         b->since = now;
         age = 0;
         b->velocity = fw_scale(direction, 9.6f);
      }
   }
   if (b->behavior == RECOVER)
   {
      age = now - b->since;
      goal = fw_add(fw_scale(towards, -2.42f), fw_scale(across, side * 1.85f));
      goal.y = 3 * (offset.y + 1.14f);
      if (age >= CLIMB_TICKS)
      {
         b->behavior = CHASING;
         b->since = now;
      }
   }
   // Once committed, never steer towards a dodging player.
   bool diving = b->behavior == LEAP;
   if (!diving)
      b->velocity = fw_lerp(b->velocity, goal, b->behavior == WINDUP ? .27f : .105f);
   bool moved = fly(b, e, across);
   if (diving)
   {
      if (clear && moved && length(fw_sub(offset, fw_sub(b->feet, b->previous))) < .80f)
      {
         minion_bite(&e->run, 14);
         climb(b, now, towards, side);
      }
      else if (!moved || !clear || age >= PASS_TICKS || fw_dot(offset, b->velocity) < 0)
         climb(b, now, towards, side);
   }
   // Filter the wing lock and bank instead of snapping to a new pose on a state change.
   float glide = b->behavior == WINDUP || b->behavior == LEAP ? 1 : 0;
   b->wing.dive += ((diving ? 1.f : 0.f) - b->wing.dive) * (diving ? .37f : .23f);
   b->wing.lock += (glide - b->wing.lock) * (glide ? .23f : .14f);
   b->wing.bank += (fminf(.52f, fmaxf(-.52f, fw_dot(across, b->velocity) * .17f)) - b->wing.bank) * .13f;
}

static void rotate(fw_vec3_t *a, fw_vec3_t *b, float angle)
{
   fw_vec3_t x = *a, y = *b;
   *a = fw_add(fw_scale(x, cosf(angle)), fw_scale(y, sinf(angle)));
   *b = fw_sub(fw_scale(y, cosf(angle)), fw_scale(x, sinf(angle)));
}

// Rotate about an anatomical attachment, not about the piece's center of mass.
static void joint(fw_part_pose_t *p, fw_vec3_t pivot, fw_vec3_t hinge, float roll, float pitch, float sweep)
{
   fw_vec3_t fixed = fw_part_point(*p, hinge);
   rotate(&p->x, &p->z, sweep);
   rotate(&p->x, &p->y, roll);
   rotate(&p->z, &p->y, pitch);
   p->origin = fixed;
   p->origin = fw_part_point(*p, fw_sub(pivot, hinge));
}

void ragwing_pose(
    const Station *s,
    const Minion *b,
    unsigned index,
    uint64_t tick,
    float alpha,
    fw_vec3_t feet,
    float yaw,
    float scale,
    fw_part_pose_t out[GIB_COUNT])
{
   float t = (tick + alpha) * FW_TICK_DT;
   float phase = 6.2831853f * 5 * t + index * 1.83f + .23f * sinf(7 * t);
   float lock = b->previous_wing.lock + (b->wing.lock - b->previous_wing.lock) * alpha;
   float bank = b->previous_wing.bank + (b->wing.bank - b->previous_wing.bank) * alpha;
   float dive = b->previous_wing.dive + (b->wing.dive - b->previous_wing.dive) * alpha;
   float flap = (1 - lock) * (.71f * sinf(phase) - .09f * cosf(2 * phase));
   float gape = fminf(1, .09f + .078f * sinf(9 * t) + .83f * lock);
   fw_part_pose_t body = fw_part_identity();
   body.origin = fw_add(feet, fw_vec3(0, scale * (.095f + .009f * sinf(4.1f * t + index) - .005f * flap), 0));
   rotate(&body.z, &body.x, yaw);
   rotate(&body.x, &body.y, -bank);
   rotate(&body.z, &body.y, -.053f - .19f * lock + .32f * dive);
   body.x = fw_scale(body.x, scale);
   body.y = fw_scale(body.y, scale);
   body.z = fw_scale(body.z, scale);
   body.origin = fw_part_point(body, fw_vec3(0, -.095f, 0));
   for (unsigned j = 0; j < GIB_COUNT; j++)
   {
      fw_part_pose_t p = body;
      fw_vec3_t pivot = s->rigs[RAGWING].pivot[j];
      float side = (j == SAIL_L || j == MAW_L || j == SICKLE_L) ? -1 : 1;
      if (j == SAIL_L || j == SAIL_R)
      {
         float stroke = flap - .26f + .56f * lock - .51f * dive;
         joint(
             &p,
             pivot,
             fw_vec3(side * .042f, .113f, .025f),
             side * stroke,
             .08f * flap,
             -side * (.10f + .29f * dive + .065f * cosf(phase)));
         p.weights[0] = (1 - lock) * (.5f + .48f * cosf(phase - .47f)) + .84f * dive * lock;
      }
      else if (j == MAW_L || j == MAW_R)
      {
         p.origin = fw_part_point(body, pivot);
         p.weights[0] = gape;
      }
      else if (j == SICKLE_L || j == SICKLE_R)
         joint(
             &p,
             pivot,
             fw_vec3(side * .032f, .112f, .025f),
             side * (.39f * gape + .058f * sinf(phase - .97f)),
             .14f + .7f * dive,
             -side * .34f * gape);
      else if (j == ABDOMEN)
      {
         joint(&p, pivot, fw_vec3(0, .11f, 0), 0, .18f * sinf(6 * t), .15f * cosf(4 * t + index));
         p.weights[0] = .45f + .4f * sinf(7 * t - 1.2f);
      }
      else
      {
         p.origin = fw_part_point(body, pivot);
         if (j == WING_HEART)
         {
            float pulse = 1 + .15f * lock;
            p.x = fw_scale(p.x, pulse);
            p.y = fw_scale(p.y, pulse);
            p.z = fw_scale(p.z, pulse);
         }
      }
      out[j] = p;
   }
}

// The live mesh and debris use the same local pivots. Carry the pose at the
// end of the last flight tick directly into the nine independent bodies.
void ragwing_burst(const Station *s, const Minion *b, unsigned index, float scale, GibBurst *burst)
{
   fw_part_pose_t pose[GIB_COUNT];
   ragwing_pose(s, b, index, b->struck - 1, 1, b->feet, b->yaw, scale, pose);
   fw_vec3_t carry = fw_scale(b->velocity, .32f);
   fw_vec3_t center = pose[WING_HEART].origin;
   for (unsigned j = 0; j < burst->count; j++)
   {
      Gib *g = &burst->pieces[j];
      g->velocity = fw_add(g->velocity, carry);
      if (j >= GIB_COUNT)
      {
         // Heavy drops follow the shot, with a faster sheet breaking off across it.
         g->velocity = fw_add(g->velocity, fw_scale(g->axis, 1.85f));
         g->size *= 1.34f;
         continue;
      }
      g->pose = pose[j];
      g->size = length(g->pose.x);
      g->pose.x = fw_scale(g->pose.x, 1 / g->size);
      g->pose.y = fw_scale(g->pose.y, 1 / g->size);
      g->pose.z = fw_scale(g->pose.z, 1 / g->size);
      if (j == WING_HEART)
         continue;
      bool sail = j == SAIL_L || j == SAIL_R;
      fw_vec3_t outward = unit(fw_sub(g->pose.origin, center));
      g->velocity = fw_add(g->velocity, fw_scale(outward, sail ? 3.5f : 2.15f));
      if (sail)
         g->spin *= .58f;
   }
}
