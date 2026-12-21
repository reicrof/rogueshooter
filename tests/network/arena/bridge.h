#pragma once
#include "lz4_report.h"
#ifdef __cplusplus
extern "C" {
#endif
#include <fieldwork/network.h>

// Plain C records for Fieldwork's typed replication API. No pointers into
// gameplay vectors or native physics objects survive a publish.
typedef struct RelayActor
{
   float x, z, yaw, pitch;
   uint32_t shot, hit, hurt, shot_seq;
   uint16_t kills, deaths;
   uint8_t health, dead, shield, attacker, victim;
   bool active;
   uint32_t life;
} RelayActor;

typedef struct RelayProp
{
   float position[3], rotation[4];
   uint32_t generation;
} RelayProp;

typedef struct RelayInfo
{
   uint32_t spawns, last_drop;
   uint16_t count;
   uint8_t online;
   float ping[2];
} RelayInfo;

typedef struct RelayRegistry RelayRegistry;
typedef struct RelayOptions
{
   unsigned limit, prediction_ms;
   unsigned interval_ticks, join_boost_ms, freshness_ms;
   float radius;
   bool compact, adaptive;
   Lz4Report *report;
} RelayOptions;
bool relay_enable(fw_net_t *session, RelayOptions options);
bool relay_due(const fw_net_t *host, uint32_t tick);
double relay_render_tick(const fw_net_t *client);
RelayRegistry *relay_create(unsigned limit);
void relay_destroy(RelayRegistry *registry);
bool relay_focus(RelayRegistry *registry, fw_net_t *host, fw_peer_t peer, unsigned index, uint32_t ack);
bool relay_publish(RelayRegistry *registry, fw_net_t *host, uint32_t tick, const RelayInfo *info,
                   const RelayActor *actors, const RelayProp *props);
bool relay_info(fw_net_t *client, RelayInfo *info);
uint64_t relay_actor(fw_net_t *client, unsigned index, RelayActor *actor, uint64_t *ack);
// Drain changes to the whole registry, yielding only zero-based prop indices.
bool relay_poll_changed_prop(fw_net_t *client, unsigned *index);
uint64_t relay_prop(fw_net_t *client, unsigned index, RelayProp *prop);
bool relay_sample_prop(const fw_net_t *client, unsigned index, double tick, RelayProp *prop);
#ifdef __cplusplus
}
#endif
