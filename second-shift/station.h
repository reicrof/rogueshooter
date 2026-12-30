#pragma once
#include "arsenal.h"
#include "sound.h"
#include "fragments.h"
#include "freight.h"
#include "backdrop.h"

enum
{
   STATION_MINION = 200,
   BURRLINGS = 4,
   RAGWING = BURRLINGS,
   MINION_TYPES,
   ROOSTS = 9,
   BURR_SCALE = 4,
   WING_SCALE = 2
};
typedef enum
{
   WATCHING,
   CHASING,
   WINDUP,
   VAULT,
   LEAP,
   RECOVER,
   BEHAVIORS
} Behavior;
void pursuit_step(fw_game_t *game);
typedef struct
{
   float lock, bank, dive;
} WingMotion;

typedef struct
{
   Behavior behavior, from_behavior;
   const RelayRoom *room;
   fw_vec3_t previous, velocity;
   uint64_t since, ready, from_since;
   bool bit;
   fw_entity_id_t id;
   unsigned breed;
   fw_vec3_t feet, impact;
   float yaw, previous_yaw;
   float stride, previous_stride, flight, previous_flight;
   WingMotion wing, previous_wing;
   uint64_t struck;
   bool released;
} Minion;

static inline float minion_scale(unsigned breed)
{
   return breed == RAGWING ? WING_SCALE : BURR_SCALE;
}

static inline fw_vec3_t minion_center(const Minion *b)
{
   return fw_add(b->feet, fw_vec3(0, .115f * minion_scale(b->breed), 0));
}

typedef struct
{
   unsigned breed;
   fw_vec3_t feet;
   float yaw;
   char room[48];
} Roost;

typedef struct
{
   const char *name, *slug, *path;
} Destination;
extern const Destination destinations[DISTRICTS];

typedef struct
{
   Scenery scenery;
   Freight freight;
   Roost roosts[ROOSTS];
   fw_debris_t *physics;
   FragmentBurst effects[ROOSTS];
   Minion *animals;
   fw_world_ref_t animal_records;
   fw_acoustics_t acoustics;
   SoundBank *sounds;
   fw_alloc_t *level;
} Habitat;

// Host-owned so replacing the live map never loses the return point.
typedef struct
{
   District district;
   RelayRun run;
   unsigned room, tickets, phone, rooms, wardens;
   bool paused, menu, colliders, quiet_use;
   fw_vec3_t position, velocity;
   Loadout kit;
   struct
   {
      bool visited, gate, reward;
   } doors[RELAY_ENTITY_CAPACITY];
   struct
   {
      int health;
      fw_vec3_t at, velocity;
      uint64_t flash;
   } guards[RELAY_ENTITY_CAPACITY];
   Minion pack[ROOSTS];
   CargoSave cargo[FREIGHT_MAX];
   unsigned cargo_count;
} ReturnPoint;

typedef struct
{
   ReturnPoint saved;
   bool active, hidden, tuning, returning;
   fw_ui_nav_t sliders;
   unsigned row, choice[6], map, formation;
   unsigned rings, bulls;
   float distance;
   const char *notice;
} Workshop;

bool workshop_enter(fw_game_t *g, bool tuning);
bool workshop_event(fw_game_t *g, const fw_game_event_t *ev);
bool workshop_score(fw_game_t *g, fw_vec3_t eye, fw_vec3_t dir);
void workshop_overlay(fw_game_t *g);
void workshop_setup(fw_game_t *g);
#define SHED_MAP "assets/maps/test-shed.glb"

// Fieldwork keys follow USB HID. F1 belongs to the game.
enum
{
   TEST_KEY = 58
};
typedef struct
{
   const char *label;
   int min, max;
} GrainSlider;
extern const GrainSlider sliders[GRAIN_COUNT];
void grain_step(PrintGrain *grain, int i, int step);
void grain_drag(PrintGrain *grain, int i, fw_ui_rect_t box, float x);
void grain_draw(fw_ui_canvas_t *ui, PrintGrain grain, int focus, const fw_ui_rect_t boxes[]);

typedef enum
{
   HOME,
   DEVELOPER,
   CONTROLS,
   QUIT_PROMPT
} MenuPage;
typedef struct
{
   bool title;
   MenuPage page;
   fw_ui_nav_t nav;
   fw_ui_tween_t reveal;
   fw_ui_button_motion_t buttons[6];
   PrintGrain before;
   MenuBackdrop backdrop;
} GameMenu;
bool menu_title(fw_game_t *g);
bool menu_event(fw_game_t *g, fw_game_event_t *ev);
void menu_draw(fw_game_t *g, fw_frame_overlay_t *out);
void menu_home(GameMenu *m);

typedef struct
{
   Shift shift;
   GameMenu menu;
   Workshop lab;
   District selection;
   Habitat *habitat;
   Arsenal arsenal;
   bool show_colliders, pacified;
   SoundBank sounds;
   const fw_part_t *stock[STOCK_TYPES];
   GibRig rigs[MINION_TYPES];
   const fw_animated_model_t *model[BURRLINGS];
   const fw_animation_clip_t *motion[BURRLINGS][BEHAVIORS];
   const fw_part_t *parts[MINION_TYPES][GIB_MESHES];
} Station;

fw_game_config_t station_config(const char *map);
fw_game_module_t station_module(void);
bool station_network_sample(const fw_game_t *game, fw_game_network_sample_t *out);
struct fw_snapshot_writer_t;
bool station_network_snapshot(const fw_game_t *game, struct fw_snapshot_writer_t *writer);
void atmosphere_prepare(Habitat *habitat, const RelayEncounter *encounter);
void atmosphere_draw(const fw_scene_context_t *ctx, fw_scene_draw_t *scene);
void impact_mark(fw_game_t *game, const fw_scene_hit_t *hit, unsigned sprite, float radius);
void spray_marks(fw_game_t *game);

void ragwing_step(Station *s, Minion *b, fw_vec3_t player, unsigned index);
void ragwing_burst(const Station *s, const Minion *b, unsigned index, float scale, GibBurst *burst);
void ragwing_pose(
    const Station *s,
    const Minion *b,
    unsigned index,
    uint64_t tick,
    float alpha,
    fw_vec3_t feet,
    float yaw,
    float scale,
    fw_part_pose_t out[GIB_COUNT]);
void minion_bite(RelayRun *r, int damage);
