// Relay rooms use a shared reference. Prefer a room from the open map.
#define RELAY(kind, label) ENTITY(Relay, label) PROP(relay_kind, id, #kind) PROP(relay_room, ref, "Platform 12")
RELAY(player, "Player start")
RELAY(warden, "Warden")
RELAY(entry, "Room entry")
RELAY(gate, "Gate")
RELAY(core, "Power core")
RELAY(exit, "Extraction")
#undef RELAY

#define STOCK(type, name) ENTITY(Freight, #name) PROP(freight, id, #name)
#include "freight.inc"
#undef STOCK

NAMED(Station, "District", "District") PROP(district, text, "saltworks") PROP(seed, number, "4")
NAMED(Station, "Night Call", "Night Call")
NAMED(Station, "Repair", "Repair")
NAMED(Station, "High line", "High line")
#define ROOST(n, creature) NAMED(Station, "Roost " #n, "Roost " #n) \
   PROP(breed, text, #creature) PROP(room, ref, "Platform 12")
ROOST(0, Briar)
ROOST(1, Ripsaw)
ROOST(2, Hoarfrost)
ROOST(3, Nightbloom)
ROOST(4, Hoarfrost)
ROOST(5, Ripsaw)
ROOST(6, Ragwing)
ROOST(7, Ragwing)
ROOST(8, Ragwing)
#undef ROOST
