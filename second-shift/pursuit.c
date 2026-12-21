#include "station.h"

// Surface-following agents use the map's fixed colliders. Their pick volumes
// never obstruct the player, one another, or the threaded character solver.
static fw_vec3_t up(float y)
{
   return fw_vec3(0, y, 0);
}

static float length_xz(fw_vec3_t v)
{
   return hypotf(v.x, v.z);
}

static bool sight(const RelayEncounter *e, fw_vec3_t a, fw_vec3_t b)
{
   fw_vec3_t d = fw_sub(b, a);
   float n = sqrtf(fw_dot(d, d));
   return n < .01f || !fw_physics_ray_fixed(e->world, a, fw_scale(d, 1 / n), n).body;
}

static bool blocked(const RelayEncounter *e, fw_vec3_t p, fw_vec3_t d, float h, float range)
{
   for (int i = -1; i <= 1; i++)
   {
      fw_vec3_t start = fw_add(p, fw_vec3(d.z * i * .35f, h, -d.x * i * .35f));
      fw_ray_hit_t hit = fw_physics_ray_fixed(e->world, start, d, range);
      if (hit.body && hit.normal.y < .63f)
         return true;
   }
   return false;
}

static void change(Minion *b, Behavior state, uint64_t tick)
{
   if (b->since != tick)
   {
      b->from_behavior = b->behavior;
      b->from_since = b->since;
   }
   b->behavior = state;
   b->since = tick;
}

static void tick_one(Station *s, Minion *b, fw_vec3_t player, unsigned index)
{
   RelayEncounter *e = s->shift.relay.encounter;
   RelayRun *r = &e->run;
   uint64_t now = r->time.game_ticks;
   unsigned age = now - b->since;
   b->previous = b->feet;
   b->previous_yaw = b->yaw;
   b->previous_stride = b->stride;
   b->previous_flight = b->flight;
   fw_vec3_t d = fw_sub(player, b->feet);
   float distance = length_xz(d);
   d.y = 0;
   d = distance > .001f ? fw_scale(d, 1 / distance) : fw_vec3(0, 0, 1);
   bool visible = sight(e, fw_add(b->feet, up(.68f)), player);
   bool flying = b->behavior == VAULT || b->behavior == LEAP;
   if (!flying)
   {
      float turn = remainderf(atan2f(d.x, d.z) - b->yaw, 6.2831853f);
      b->yaw += fminf(.153f, fmaxf(-.153f, turn * .29f));
      if (b->behavior == WATCHING)
      {
         if (now < b->ready || distance > 10 || !visible)
            return;
         change(b, CHASING, now);
      }
      if (b->behavior == RECOVER)
      {
         if (age < 48 + index * 3)
            return;
         change(b, CHASING, now);
      }
      if (b->behavior == CHASING)
      {
         if (distance > 16)
         {
            change(b, WATCHING, now);
            return;
         }
         if (fabsf(b->velocity.y) < .01f && visible && distance < 2.05f && fabsf(player.y - b->feet.y - .9f) < 1.05f)
         {
            change(b, WINDUP, now);
            return;
         }
         // Give the pack a little elbow room when closing on the same target.
         for (unsigned i = 0; i < ROOSTS; i++)
         {
            Minion *other = &s->habitat->animals[i];
            if (other == b || other->breed == RAGWING || other->struck || other->released)
               continue;
            fw_vec3_t away = fw_sub(b->feet, other->feet);
            float n = length_xz(away);
            if (n < 1.32f && n > .001f && fabsf(away.y) < .94f)
            {
               away.y = 0;
               d = fw_add(d, fw_scale(away, (1.32f - n) * 1.65f / n));
            }
         }
         d = fw_scale(d, 1 / fmaxf(.1f, length_xz(d)));
         float speed = 2.16f + .13f * b->breed;
         float vy = b->velocity.y;
         b->velocity = fw_scale(d, speed);
         b->velocity.y = vy;
         if (blocked(e, b->feet, d, .105f, .65f))
         {
            fw_vec3_t landing = fw_add(fw_add(b->feet, fw_scale(d, 1.45f)), up(.78f));
            bool clear = !blocked(e, b->feet, d, .67f, 1.5f) && !blocked(e, b->feet, d, 1.5f, 1.5f) &&
                         sight(e, fw_add(b->feet, up(.05f)), fw_add(b->feet, up(1.6f))) &&
                         fw_physics_ray_fixed(e->world, landing, up(-1), 1.8f).body;
            if (clear && fabsf(vy) < .01f && now >= b->ready)
            {
               change(b, VAULT, now);
               b->velocity = fw_scale(d, 3.35f);
               b->velocity.y = 5.4f;
               b->ready = now + 54;
            }
            else
            {
               // Slide around the nearer end of a tall obstruction.
               fw_vec3_t side = fw_vec3(d.z, 0, -d.x);
               if (index % 2)
                  side = fw_scale(side, -1);
               if (blocked(e, b->feet, side, .15f, .55f))
                  side = fw_scale(side, -1);
               b->velocity = fw_scale(side, speed);
               b->velocity.y = vy;
            }
         }
      }
      else if (b->behavior == WINDUP)
      {
         if (age < 21)
            return;
         // Commit to a trajectory. The player can sidestep once the eye flashes.
         b->velocity = fw_scale(d, fminf(5.8f, fmaxf(0, distance - .65f) * 2.55f));
         b->velocity.y = 5.05f;
         b->bit = false;
         change(b, LEAP, now);
      }
   }
   float dt = FW_TICK_DT;
   fw_vec3_t move = b->velocity;
   move.y = 0;
   float speed = length_xz(move);
   if (speed > .001f)
   {
      fw_vec3_t heading = fw_scale(move, 1 / speed);
      float look = .43f + dt * speed;
      fw_vec3_t next = fw_add(b->feet, fw_scale(move, dt));
      fw_ray_hit_t floor = fw_physics_ray_fixed(e->world, fw_add(next, up(.12f)), up(-1), 2.2f);
      if (floor.body && !blocked(e, b->feet, heading, .095f, look) && !blocked(e, b->feet, heading, .79f, look))
         b->feet = next;
   }
   b->velocity.y += fw_physics_gravity(e->world).y * dt;
   if (b->velocity.y > 0 && !sight(e, fw_add(b->feet, up(.82f)), fw_add(b->feet, up(.90f + b->velocity.y * dt))))
      b->velocity.y = 0;
   fw_ray_hit_t floor =
       fw_physics_ray_fixed(e->world, fw_add(b->feet, up(.13f)), up(-1), .16f + fabsf(b->velocity.y) * dt);
   if (b->velocity.y <= 0 && floor.body && floor.normal.y > .63f)
   {
      b->feet.y += .13f - floor.distance;
      b->velocity.y = 0;
      if (b->behavior == VAULT)
         change(b, CHASING, now);
      if (b->behavior == LEAP)
         change(b, RECOVER, now);
   }
   else
      b->feet.y += b->velocity.y * dt;
   if (b->behavior == LEAP && !b->bit && distance < 1.08f && fabsf(player.y - b->feet.y - .46f) < .8f && visible)
   {
      b->bit = true;
      minion_bite(r, 10);
   }
}

void minion_bite(RelayRun *r, int damage)
{
   uint64_t now = r->time.game_ticks;
   if (now < r->hurt_until)
      return;
   r->health -= damage;
   r->hurt_until = now + FW_TICKS_MS(750);
   if (r->health <= 0)
   {
      r->health = 0;
      r->phase = DOWN;
   }
}

void pursuit_step(fw_game_t *game)
{
   Station *s = game->state;
   RelayEncounter *e = s->shift.relay.encounter;
   RelayRun *r = &e->run;
   if (s->pacified || fw_game_paused(game))
      return;
   fw_vec3_t player = fw_entity_position(game->entities, r->player);
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      Minion *b = &s->habitat->animals[i];
      if (b->struck || b->released || b->room != r->room)
         continue;
      if (b->breed == RAGWING)
         ragwing_step(s, b, player, i);
      else
      {
         tick_one(s, b, player, i);
         if (b->behavior == CHASING)
         {
            // The planted tripod in movement.py travels 292 mm per cycle
            // before the export scale and the station's model scale.
            b->stride += length_xz(fw_sub(b->feet, b->previous)) / (.292f * .69f * BURR_SCALE);
            if (b->stride >= 1)
            {
               b->stride -= 1;
               b->previous_stride -= 1;
            }
         }
         if (b->behavior == VAULT || b->behavior == LEAP)
         {
            float speed = b->behavior == VAULT ? 5.4f : 5.05f;
            if (b->since == r->time.game_ticks)
               b->previous_flight = 0;
            b->flight = fminf(1, fmaxf(0, .5f - .5f * b->velocity.y / speed));
         }
      }
      if (r->phase == DOWN)
      {
         fw_game_set_paused(game, true);
         fw_window_capture(game->window, false);
         break;
      }
   }
}
