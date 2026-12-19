#include "fragments.h"
#include "fieldwork/map.h"
#include "q3.h"
#include <vector>

// Fieldwork's player boxes lock rotation. A separate qu3e scene gives debris
// all six degrees of freedom without affecting the threaded gameplay world.
// Scale lengths so contact tolerances are small relative to a 4 cm fang.
static constexpr float units = 16;
static q3Vec3 to_q(fw_vec3_t v, float scale = units)
{
   return q3Vec3(v.x * scale, v.y * scale, v.z * scale);
}
static fw_vec3_t from_q(q3Vec3 v, float scale = 1 / units)
{
   return fw_vec3(v.x * scale, v.y * scale, v.z * scale);
}

struct Debris
{
   GibBurst *burst;
   const q3Shape *shapes[GIB_COUNT];
};
struct FragmentWorld
{
   fw_vec3_t gravity;
   q3Scene scene;
   std::vector<Debris> active;

   FragmentWorld(fw_vec3_t g) : gravity(g), scene(1.f / GIB_HZ, to_q(g), 10)
   {
   }
};

FragmentWorld *fragments_create(const fw_map_collider_t *map, fw_vec3_t gravity)
{
   auto *w = new FragmentWorld(gravity);
   for (auto *c = map; c; c = c->next)
   {
      q3BodyDef body;
      body.layers = -1;
      body.position = to_q(c->center);
      q3Transform local;
      q3Identity(local);
      local.rotation = q3Mat3(to_q(c->axes[0], 1), to_q(c->axes[1], 1), to_q(c->axes[2], 1));
      q3ShapeDef shape;
      shape.SetBox(local, to_q(c->size));
      shape.SetFriction(.63f);
      shape.SetRestitution(0);
      w->scene.CreateBody(body)->AddShape(shape);
   }
   return w;
}

void fragments_destroy(FragmentWorld *w)
{
   delete w;
}

void fragments_clear(FragmentWorld *w)
{
   for (auto &set : w->active)
      for (auto *shape : set.shapes)
         if (shape)
            w->scene.RemoveBody(shape->body);
   w->active.clear();
}

void fragments_release(FragmentWorld *w, GibBurst *burst, float yaw)
{
   Debris set = {burst, {}};
   // No implicit floor under the spawn point. Spray can fall over a ledge.
   burst->ground = -INFINITY;
   for (unsigned i = 0; i < GIB_COUNT; i++)
   {
      const Gib &g = burst->pieces[i];
      q3BodyDef body;
      body.bodyType = eDynamicBody;
      body.position = to_q(g.pose.origin);
      body.axis.Set(0, 1, 0);
      body.angle = yaw;
      body.linearVelocity = to_q(g.velocity);
      body.angularVelocity = to_q(g.axis, g.spin);
      body.angularDamping = .68f;
      // The closed shell overlaps the eye and legs. Let them separate
      // briefly before enabling mutual contacts. Scenery is always solid.
      body.layers = 1 << (i + 1);
      fw_vec3_t size;
      bool round = gib_bounds(burst->variant, i, &size);
      size = fw_scale(size, g.size);
      q3ShapeDef shape;
      q3Transform local;
      q3Identity(local);
      if (round)
         shape.SetSphere(local, size.x * .5f * units);
      else
         shape.SetBox(local, to_q(size, units * .87f));
      shape.SetRestitution(round ? .55f : .32f);
      shape.SetFriction(round ? .36f : .75f);
      set.shapes[i] = w->scene.CreateBody(body)->AddShape(shape);
   }
   w->active.push_back(set);
}

// Sweep the spray through the same broad phase as the solids. Retain only
// the nearest stationary surface so a stain can never stick in midair.
struct SurfaceRay : q3QueryCallback
{
   q3RaycastData ray;
   float distance = INFINITY;
   fw_vec3_t hit{}, normal{};
   bool ReportShape(q3Shape *shape) override
   {
      if (shape->body->IsStatic() && ray.toi < distance)
      {
         distance = ray.toi;
         hit = from_q(ray.GetImpactPoint());
         normal = from_q(ray.normal, 1);
      }
      return true;
   }
};
static bool sweep(void *world, fw_vec3_t from, fw_vec3_t to, fw_vec3_t *hit, fw_vec3_t *normal)
{
   SurfaceRay trace;
   q3Vec3 delta = to_q(fw_sub(to, from));
   float length = q3Length(delta);
   if (length < 1e-7f)
      return false;
   trace.ray.Set(to_q(from), delta / length, length);
   static_cast<FragmentWorld *>(world)->scene.RayCast(&trace, trace.ray);
   if (!isfinite(trace.distance))
      return false;
   *hit = trace.hit;
   *normal = trace.normal;
   return true;
}

void fragments_step(FragmentWorld *w)
{
   if (w->active.empty())
      return;
   w->scene.Step();
   for (auto it = w->active.begin(); it != w->active.end();)
   {
      GibBurst &burst = *it->burst;
      gibs_step_spray(&burst, w->gravity, sweep, w);
      for (unsigned i = 0; i < GIB_COUNT; i++)
      {
         const q3Shape *&shape = it->shapes[i];
         if (!shape)
            continue;
         q3Body *body = shape->body;
         Gib &g = burst.pieces[i];
         if (burst.tick >= g.lifetime * GIB_HZ)
         {
            w->scene.RemoveBody(body);
            shape = nullptr;
            continue;
         }
         if (burst.tick == GIB_HZ / 10)
            body->SetLayers(1);
         g.pose.origin = from_q(body->GetTransform().position);
         g.pose.x = from_q(body->GetWorldVector(q3Vec3(1, 0, 0)), 1);
         g.pose.y = from_q(body->GetWorldVector(q3Vec3(0, 1, 0)), 1);
         g.pose.z = from_q(body->GetWorldVector(q3Vec3(0, 0, 1)), 1);
         g.velocity = from_q(body->GetLinearVelocity());
      }
      if (burst.tick >= 2 * GIB_HZ)
         it = w->active.erase(it);
      else
         ++it;
   }
}

bool fragment_collider(const FragmentWorld *w, const GibBurst *burst, unsigned piece, FragmentCollider *out)
{
   if (piece >= GIB_COUNT)
      return false;
   for (const auto &set : w->active)
   {
      if (set.burst != burst || !set.shapes[piece])
         continue;
      const q3Shape *shape = set.shapes[piece];
      q3Transform tx = q3Mul(shape->body->GetTransform(), shape->local);
      out->pose = fw_part_identity();
      out->pose.origin = from_q(tx.position);
      out->pose.x = from_q(tx.rotation.ex, 1);
      out->pose.y = from_q(tx.rotation.ey, 1);
      out->pose.z = from_q(tx.rotation.ez, 1);
      out->half_size = from_q(shape->e);
      out->sphere = shape->type == eSphereShape;
      return true;
   }
   return false;
}
