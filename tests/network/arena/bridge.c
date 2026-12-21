#include "bridge.h"
#include <fieldwork/replication.h>
#include <string.h>

enum { INFO = 1, ACTOR, PROP, FIRST_PROP = 1 + FW_NET_PLAYERS };
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
static const fw_property_t info_fields[] = {
    FW_PROPERTY(RelayInfo, spawns), FW_PROPERTY(RelayInfo, last_drop), FW_PROPERTY(RelayInfo, count),
    FW_PROPERTY(RelayInfo, online), FW_PROPERTY(RelayInfo, ping[0]), FW_PROPERTY(RelayInfo, ping[1])};
static const fw_property_t actor_fields[] = {
    FW_PROPERTY(RelayActor, x), FW_PROPERTY(RelayActor, z), FW_PROPERTY(RelayActor, yaw),
    FW_PROPERTY(RelayActor, pitch), FW_PROPERTY(RelayActor, shot), FW_PROPERTY(RelayActor, hit),
    FW_PROPERTY(RelayActor, hurt), FW_PROPERTY(RelayActor, shot_seq), FW_PROPERTY(RelayActor, kills),
    FW_PROPERTY(RelayActor, deaths), FW_PROPERTY(RelayActor, health), FW_PROPERTY(RelayActor, dead),
    FW_PROPERTY(RelayActor, shield), FW_PROPERTY(RelayActor, attacker), FW_PROPERTY(RelayActor, victim),
    FW_PROPERTY(RelayActor, active), FW_PROPERTY_RESET(RelayActor, life)};
static const fw_property_t prop_fields[] = {
    {.offset = offsetof(RelayProp, position), .type = FW_PROP_POSITION},
    {.offset = offsetof(RelayProp, rotation), .type = FW_PROP_ROTATION},
    FW_PROPERTY_RESET(RelayProp, generation)};
static const fw_replication_type_t types[] = {
    {INFO, sizeof(RelayInfo), info_fields, COUNT(info_fields)},
    {ACTOR, sizeof(RelayActor), actor_fields, COUNT(actor_fields)},
    {PROP, sizeof(RelayProp), prop_fields, COUNT(prop_fields)}};

// Props already declare FW_PROP_POSITION. Players use two planar scalars.
static bool actor_position(void *user, fw_entity_id_t id, fw_entity_ref_t ref, fw_vec3_t *out)
{
   (void)user;
   (void)id;
   if (ref.kind != ACTOR)
      return false;
   const RelayActor *a = ref.object;
   *out = (fw_vec3_t){a->x, 0, a->z};
   return true;
}

bool relay_enable(fw_net_t *session, RelayOptions options)
{
   fw_replication_config_t config = {.capacity = FIRST_PROP + options.limit,
                                     .types = types,
                                     .type_count = COUNT(types),
                                     .priority_slots = FIRST_PROP,
                                     .nearby_radius = options.radius,
                                     .adaptive_priority = options.adaptive,
                                     .interval_ticks = options.interval_ticks,
                                     .join_boost_ms = options.join_boost_ms,
                                     .freshness_ms = options.freshness_ms,
                                     .prediction_ms = options.prediction_ms,
                                     .position = actor_position,
                                     .compact_poses = options.compact,
                                     .observe_packet = options.report ? lz4_record : NULL,
                                     .user = options.report};
   return fw_replication_enable(session, &config);
}

bool relay_due(const fw_net_t *host, uint32_t tick)
{
   return fw_replication_due(host, tick);
}

double relay_render_tick(const fw_net_t *client)
{
   return fw_replication_render_tick(client);
}

struct RelayRegistry
{
   fw_alloc_t *arena;
   fw_entity_registry_t *entities;
   fw_entity_id_t ids[FW_NET_PLAYERS];
   RelayInfo info;
   RelayActor actors[FW_NET_PLAYERS];
   unsigned limit, registered;
   RelayProp *props;
};

// Relay never removes slots. Dropping a new ball at capacity changes its
// occupant generation. Check the contiguous layout on registration.
RelayRegistry *relay_create(unsigned limit)
{
   fw_alloc_t *arena = fw_alloc_create("Relay entities", 8u << 20, 0);
   RelayRegistry *r = fw_alloc_push_struct(arena, RelayRegistry);
   r->arena = arena;
   r->limit = limit;
   r->props = fw_alloc_push_struct_array(arena, RelayProp, limit);
   r->entities = fw_entity_registry_create(arena, FIRST_PROP + limit);
   if ((uint32_t)fw_entity_register(r->entities, &r->info, INFO).value != 1)
      goto failure;
   for (unsigned i = 0; i < FW_NET_PLAYERS; ++i)
   {
      r->ids[i] = fw_entity_register(r->entities, &r->actors[i], ACTOR);
      if ((uint32_t)r->ids[i].value != i + 2)
         goto failure;
   }
   return r;
failure:
   fw_alloc_release(arena);
   return NULL;
}
void relay_destroy(RelayRegistry *r)
{
   fw_alloc_release(r->arena);
}
bool relay_focus(RelayRegistry *r, fw_net_t *host, fw_peer_t peer, unsigned index, uint32_t ack)
{
   return index < FW_NET_PLAYERS && fw_replication_focus(host, peer, r->ids[index], ack);
}
bool relay_publish(RelayRegistry *r, fw_net_t *host, uint32_t tick, const RelayInfo *info,
                   const RelayActor *actors, const RelayProp *props)
{
   if (info->count > r->limit || info->count < r->registered)
      return false;
   r->info = *info;
   memcpy(r->actors, actors, sizeof(r->actors));
   memcpy(r->props, props, info->count * sizeof(*props));
   while (r->registered < info->count)
   {
      unsigned i = r->registered;
      fw_entity_id_t id = fw_entity_register(r->entities, &r->props[i], PROP);
      if ((uint32_t)id.value != FIRST_PROP + i + 1)
         return false;
      ++r->registered;
   }
   return fw_replication_publish(host, r->entities, tick);
}

bool relay_info(fw_net_t *client, RelayInfo *info)
{
   const fw_replica_t *v = fw_replica_at(client, 0);
   if (!v || v->kind != INFO)
      return false;
   memcpy(info, v->object, sizeof(*info));
   return true;
}
uint64_t relay_actor(fw_net_t *client, unsigned index, RelayActor *actor, uint64_t *ack)
{
   const fw_replica_t *v = fw_replica_at(client, 1 + index);
   if (!v || v->kind != ACTOR)
      return 0;
   memcpy(actor, v->object, sizeof(*actor));
   *ack = v->acknowledged;
   return v->tick;
}
bool relay_poll_changed_prop(fw_net_t *client, unsigned *index)
{
   unsigned slot;
   while (fw_replica_poll_changed(client, &slot))
   {
      if (slot < FIRST_PROP)
         continue;
      *index = slot - FIRST_PROP;
      return true;
   }
   return false;
}
uint64_t relay_prop(fw_net_t *client, unsigned index, RelayProp *prop)
{
   const fw_replica_t *v = fw_replica_at(client, FIRST_PROP + index);
   if (!v || v->kind != PROP)
      return 0;
   memcpy(prop, v->object, sizeof(*prop));
   return v->tick;
}

bool relay_sample_prop(const fw_net_t *client, unsigned index, double tick, RelayProp *prop)
{
   const fw_replica_t *v = fw_replica_at(client, FIRST_PROP + index);
   if (!v || v->kind != PROP)
      return false;
   fw_body_pose_t pose = fw_replica_pose_at(client, v->id, tick);
   memcpy(prop->position, &pose.position, sizeof(prop->position));
   memcpy(prop->rotation, pose.rotation, sizeof(prop->rotation));
   prop->generation = ((const RelayProp *)v->object)->generation;
   return true;
}
