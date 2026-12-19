// Fixed-tick hand dynamics. Only pose values cross into the renderer. Camera
// input, travel and recoil share a clock but have different response times.
#include "arsenal.h"
#include <string.h>

static float limit(float x, float m)
{
   return fminf(m, fmaxf(-m, x));
}

// Exact underdamped response over a tick, including velocity inherited from
// the previous step. A second shot adds momentum instead of resetting a clip.
static void follow(Spring *s, float goal, float omega, float damping)
{
   float k = omega * damping, f = omega * sqrtf(1 - damping * damping);
   float decay = expf(-k * FW_TICK_DT), c = cosf(f * FW_TICK_DT), b = sinf(f * FW_TICK_DT) / f;
   float x = s->x - goal, v = s->v;
   s->previous = s->x;
   s->x = goal + decay * (x * c + (v + k * x) * b);
   s->v = decay * (v * c - (omega * omega * x + k * v) * b);
}

void handling_tick(Loadout *k, const RelayRun *r, fw_vec3_t velocity, bool grounded, bool fired)
{
   Handling *h = &k->motion;
   const wk_state_t *gun = &k->weapons[k->slot].gun;
   wk_result_t result;
   wk_resolve(gun, &result);
   const char *action = wk_action(&result);
   bool pump = !strcmp(action, "pump"), heavy = pump || !strcmp(action, "break_open");
   float power = 30;
   wk_stat(&result, "damage", &power);
   float weight = (float[]){.75f, .87f, .94f, .37f, .18f, .89f, .43f, .15f}[k->slot];
   float turn = 0, look = 0;
   if (h->sampled)
   {
      turn = limit(remainderf(r->yaw - h->yaw, 6.283185f), .115f);
      look = limit(r->pitch - h->pitch, .105f);
      if (grounded && !k->grounded && h->vy < -1.15f)
         h->bounce.v -= fminf(1.93f, -h->vy * .32f);
      if (!grounded && k->grounded && velocity.y > 2)
         h->bounce.v -= .83f;
   }
   h->sampled = true;
   h->pitch = r->pitch;
   h->yaw = r->yaw;
   h->vy = velocity.y;
   k->grounded = grounded;
   float speed = fminf(1, hypotf(velocity.x, velocity.z) / 5.8f);
   float strafe = limit((velocity.x * cosf(r->yaw) + velocity.z * sinf(r->yaw)) / 5.8f, 1);
   h->previous_step = h->step;
   if (grounded)
      h->step += speed * FW_TICK_DT * 10.6f;
   if (h->step > 6.283185f)
   {
      h->step -= 6.283185f;
      h->previous_step -= 6.283185f;
   }
   follow(&h->walk, grounded ? speed : 0, 15, .87f);
   follow(&h->side, strafe, 15, .82f);
   follow(&h->pan, -turn * .42f, 22 - 5 * weight, .78f);
   follow(&h->look, -look * .54f, 21 - 5 * weight, .77f);
   follow(&h->air, grounded ? 0 : limit(velocity.y * .2f, 1), 16, .84f);
   follow(&h->bounce, 0, 23, .55f);

   if (fired && k->slot < MELEE)
   {
      float impulse = heavy ? 1.22f : !strcmp(action, "lever_cycle") ? 1.01f : .66f;
      impulse *= fminf(1.25f, .87f + power * .004f);
      // Long arms come back into the shoulder. Pistols pivot up at the wrist.
      h->rear.v += impulse * 3.42f;
      h->rise.v += impulse * (6.1f - 2.56f * weight);
      h->twist.v += impulse * (.66f + .36f * sinf(2.4f * r->shots));
   }
   follow(&h->rear, 0, 47, .65f);
   follow(&h->rise, 0, 27 - 5 * weight, .59f);
   follow(&h->twist, 0, 21, .62f);
}
