#include "network_state.h"
#include <fieldwork/snapshot.h>
#include "fieldwork_snapshots.h"

static unsigned room_index(const RelayEncounter *e, const RelayRoom *room)
{
   if (!room) return UINT32_MAX;
   for (unsigned i = 0; i < e->level.room_count; ++i)
      if (room == &e->level.rooms[i]) return i;
   return UINT32_MAX;
}
#define RECORD(w, T, key, data) \
   (fw_snapshot_record(w, key, FW_SNAPSHOT_##T##_BYTES) && fw_snapshot_##T(data, fw_snapshot_write, w))
bool station_network_snapshot(const fw_game_t *game, fw_snapshot_writer_t *w)
{
   const Station *s = game->state;
   const RelayEncounter *e = s->shift.relay.encounter;
   if (!e || !s->habitat) return false;
   const RelayRun *r = &e->run;
   RogueState state = {.scenery = s->shift.scenery, .inventory = s->arsenal.kit,
      .tickets = s->shift.tickets, .phone = s->shift.phone, .shots = s->shift.shots,
      .notice_until = s->shift.notice_until, .pacified = s->pacified};
   state.run.room = room_index(e, r->room);
#define COPY(member) state.run.member = r->member
   COPY(player); COPY(shot_target); COPY(time); COPY(phase); COPY(upgrade); COPY(health);
   COPY(shots); COPY(hits); COPY(next_shot); COPY(last_shot); COPY(hurt_until);
   COPY(yaw); COPY(pitch); COPY(jump); COPY(pending_shot);
#undef COPY
   if (!fw_game_snapshot_engine(game, w) || !RECORD(w, RogueState, "rogue.state", &state)) return false;
   for (unsigned i = 0; i < e->level.room_count; ++i)
      if (!RECORD(w, RelayRoom, "rogue.room", e->level.rooms + i)) return false;
   for (unsigned i = 0; i < e->level.warden_count; ++i)
   {
      const Warden *src = e->level.wardens + i;
      RogueWarden value = {.id = src->id, .room = room_index(e, src->room), .spawn = src->spawn,
                          .health = src->health, .flash_until = src->flash_until};
      if (!RECORD(w, RogueWarden, "rogue.warden", &value)) return false;
   }
   for (unsigned i = 0; i < ROOSTS; ++i)
   {
      const Minion *src = s->habitat->animals + i;
      RogueMinion value = {.room = room_index(e, src->room)};
#define COPY(member) value.member = src->member
      COPY(behavior); COPY(from_behavior); COPY(previous); COPY(velocity); COPY(since); COPY(ready);
      COPY(from_since); COPY(bit); COPY(id); COPY(breed); COPY(feet); COPY(impact); COPY(yaw);
      COPY(previous_yaw); COPY(stride); COPY(previous_stride); COPY(flight); COPY(previous_flight);
      COPY(wing); COPY(previous_wing); COPY(struck); COPY(released);
#undef COPY
      if (!RECORD(w, RogueMinion, "rogue.minion", &value)) return false;
      const FragmentBurst *burst = s->habitat->effects + i;
      if (burst->active)
      {
         const GibBurst *v = &burst->visual;
         if (v->count > GIB_CAPACITY) return false;
         // Physics fragments use -INFINITY for no artificial floor. Encode the
         // optional plane explicitly; the canonical float codec stays finite.
         bool has_ground = v->ground != -INFINITY;
         RogueBurst head = {.owner = i, .variant = v->variant, .tick = v->tick,
                            .count = v->count, .has_ground = has_ground,
                            .ground = has_ground ? v->ground : 0};
         if (!RECORD(w, RogueBurst, "rogue.fragment-burst", &head)) return false;
         for (unsigned j = 0; j < v->count; ++j)
            if (!RECORD(w, Gib, "rogue.fragment", v->pieces + j)) return false;
      }
   }
   for (unsigned i = 0; i < s->habitat->freight.count; ++i)
      if (!RECORD(w, Cargo, "rogue.freight", s->habitat->freight.items + i)) return false;
   return true;
}
bool station_network_sample(const fw_game_t *game, fw_game_network_sample_t *out)
{
   fw_snapshot_writer_t w;
   fw_snapshot_begin(&w, fw_game_completed_ticks(game));
   return station_network_snapshot(game, &w) && fw_snapshot_finish(&w, out);
}
