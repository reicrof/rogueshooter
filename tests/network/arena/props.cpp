#include "world.h"
#include <q3.h>

namespace relay
{
static q3Vec3 xyz(Vec3 v)
{
   return {v.x, v.y, v.z};
}

static q3Transform local(Vec3 center = {})
{
   q3Transform tx;
   q3Identity(tx);
   tx.position = xyz(center);
   return tx;
}

// Keep a fast ball's travel per substep below half its radius.
constexpr int SUBSTEPS = 2;
constexpr float DT = FW_TICK_DT / SUBSTEPS, CEILING = 50;
constexpr float MAX_SPEED = 16, MAX_SPIN = 20;
struct PropPhysics::Impl
{
   q3Scene scene{DT, {0, -16, 0}, 12};
   q3Body *bodies[MAX_PROPS]{}, *capsules[N]{};

   Impl()
   {
      auto *arena = scene.CreateBody(q3BodyDef{});
      auto box = [&](Vec3 center, Vec3 half)
      {
         q3ShapeDef shape;
         shape.SetBox(local(center), xyz(half) * 2);
         shape.SetRestitution(.1f);
         arena->AddShape(shape);
      };
      box({0, -1, 0}, {WALL, 1, WALL});
      box({0, CEILING + 1, 0}, {WALL, 1, WALL});
      for (float side : {-WALL - 1, WALL + 1})
      {
         box({side, CEILING / 2, 0}, {1, CEILING / 2, WALL});
         box({0, CEILING / 2, side}, {WALL, CEILING / 2, 1});
      }
      for (auto b : cover)
         box({b.x, b.h / 2, b.z}, {b.w, b.h / 2, b.d});
      box(DROP_CENTER, {DROP_HALF, DROP_HALF, DROP_HALF});
   }

   void movePlayer(int index, const Actor &player, V delta)
   {
      auto &body = capsules[index];
      if (!player.health)
      {
         if (body)
            scene.RemoveBody(body);
         body = nullptr;
         return;
      }

      // Integrate from the start of the move. Teleports and respawns impart no velocity.
      V start = player.pos - delta;
      q3Vec3 pos{start.x, 1, start.z};
      if (!body)
      {
         q3BodyDef def;
         def.bodyType = eKinematicBody;
         def.position = pos;
         body = scene.CreateBody(def);
         q3ShapeDef shape;
         shape.SetCapsule(local(), .36f, 2);
         shape.SetFriction(.08f);
         body->AddShape(shape);
      }
      else
         body->SetTransform(pos);
      body->SetLinearVelocity({delta.x / FW_TICK_DT, 0, delta.z / FW_TICK_DT});
   }
};

PropPhysics::PropPhysics() = default;
PropPhysics::~PropPhysics() = default;

void PropPhysics::reset(int index, const Pose &pose, Vec3 velocity)
{
   if (!impl)
      impl = std::make_unique<Impl>();
   auto &body = impl->bodies[index];
   if (body)
      impl->scene.RemoveBody(body); // Discard cached contacts when recycling a slot.
   q3BodyDef def;
   def.bodyType = eDynamicBody;
   def.position = xyz(pose.pos);
   def.axis = {pose.rot.x, pose.rot.y, pose.rot.z};
   def.angle = 2 * atan2f(q3Length(def.axis), pose.rot.w);
   def.linearVelocity = xyz(velocity);
   def.linearDamping = .28f;
   def.angularDamping = .6f;
   body = impl->scene.CreateBody(def);
   q3ShapeDef shape;
   const float e = propExtent(index);
   if (index < CRATES)
      shape.SetBox(local(), {2 * e, 2 * e, 2 * e});
   else
   {
      shape.SetSphere(local(), e);
      shape.SetRestitution(.58f);
   }
   body->AddShape(shape);
}

void PropPhysics::kick(int index, Vec3 direction, Vec3 offset)
{
   auto *body = impl->bodies[index];
   const float mass = body->GetMass();
   const q3Vec3 impulse = xyz(direction) * (mass * (index < CRATES ? 8 : 12));
   // Apply spin over one substep so even a new crate uses its solver-computed inertia.
   body->ApplyTorque(q3Cross(xyz(offset), impulse) / DT);
   body->ApplyLinearImpulse(impulse + q3Vec3(0, mass * 3.75f, 0));
}

void PropPhysics::step(Props &props, const Roster &players, const std::array<V, N> &movement)
{
   for (int i = 0; i < N; ++i)
      impl->movePlayer(i, players[i], movement[i]);

   for (int s = 0; s < SUBSTEPS; ++s)
   {
      impl->scene.Step();
      for (int i = 0; i < props.count(); ++i)
      {
         auto *body = impl->bodies[i];
         auto p = body->GetTransform().position;
         const auto v = body->GetLinearVelocity(), spin = body->GetAngularVelocity();
         // A player pinning a prop against a wall can generate a large impulse
         // during the solve. Limit displacement in that same substep.
         if (q3LengthSq(v) > MAX_SPEED * MAX_SPEED)
         {
            const auto capped = q3Normalize(v) * MAX_SPEED;
            body->SetLinearVelocity(capped);
            p = xyz(props.poses[i].pos) + capped * DT;
            body->SetTransform(p);
         }
         if (q3LengthSq(spin) > MAX_SPIN * MAX_SPIN)
            body->SetAngularVelocity(q3Normalize(spin) * MAX_SPIN);
         const auto q = body->GetQuaternion();
         if (fabsf(p.x) <= WALL && fabsf(p.z) <= WALL && p.y >= 0 && p.y <= CEILING)
            props.poses[i] = {{p.x, p.y, p.z}, {q.x, q.y, q.z, q.w}};
         else
            reset(i, props.poses[i], {}); // Recover the last valid pose if crushed through a wall.
      }
   }
}
} // namespace relay
