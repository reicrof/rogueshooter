// Discrete models with independent moving mechanisms. Nothing is blended
// between stages. Origin and contacts are authored together in courier.py.
#include "courier.h"
#include <stdio.h>

static const FrameSpec specs[COURIER_FRAMES] = {
    [WREN] = {"Wren", "Compensator", 7, 4, 1, 17, 58, 4.8f, .16f, 1},
    [KESTREL] = {"Kestrel", "Reflex sight", 15, 5, 1, 11, 59, 3.2f, .25f, .78f},
    [SHRIKE] = {"Shrike", "Brake", 25, 10, 1, 6, 68, 2.3f, .66f, .64f},
    [OSPREY] = {"Osprey", "Prism scope", 36, 12, 2, 6, 71, 1.4f, .88f, .58f},
};

FrameSpec courier_spec(WeaponBuild c)
{
   FrameSpec v = specs[c.stage];
   if (c.fitted & CAPACITY_FITTING)
      v.rounds += v.extra;
   if (c.fitted & LONG_BARREL)
      v.spread *= .69f;
   if (c.fitted & FITTING)
   {
      if (c.stage == WREN || c.stage == SHRIKE)
      {
         v.recoil *= .64f;
         --v.cycle;
      }
      else
         v.spread *= .54f;
   }
   return v;
}

const fw_part_t *frame_piece(const fw_part_library_t *lib, const char *name, const char *suffix)
{
   char label[64];
   snprintf(label, sizeof label, "%s%s", name, suffix);
   return fw_part_find(lib, label);
}

bool frame_contact(const fw_part_t *part, const char *suffix, fw_vec3_t *out)
{
   if (!part)
      return false;
   char label[96];
   snprintf(label, sizeof label, "%s%s", fw_part_colliders(part)->name, suffix);
   fw_part_pose_t socket;
   if (!fw_part_socket(part, label, &socket))
      return false;
   *out = socket.origin;
   return true;
}

bool courier_bind(CourierArt frames[COURIER_FRAMES], fw_renderer_t *renderer)
{
   const fw_part_library_t *lib = fw_renderer_load_parts(renderer, "assets/courier.glb");
   if (!lib)
      return false;
   for (unsigned i = 0; i < COURIER_FRAMES; i++)
   {
      const char *name = specs[i].name;
      CourierArt *a = frames + i;
      a->body = frame_piece(lib, name, "Body");
      a->action = frame_piece(lib, name, "Action");
      a->kit = frame_piece(lib, name, "Kit");
      if (!a->action || !a->kit || !frame_contact(a->body, "Grip", &a->grip) ||
          !frame_contact(a->body, "Support", &a->support))
         return false;
      if ((i == WREN || i == SHRIKE) && !frame_contact(a->kit, "Exit", &a->exit))
         return false;
      for (int j = 0; j < 2; j++)
      {
         a->mag[j] = frame_piece(lib, name, j ? "LongMag" : "Mag");
         a->tube[j] = frame_piece(lib, name, j ? "LongTube" : "Tube");
         if (!frame_contact(a->mag[j], "Hold", &a->hold[j]) || !frame_contact(a->tube[j], "Tip", &a->tip[j]))
            return false;
      }
   }
   return true;
}

CourierPose courier_pose(
    const CourierArt *art,
    WeaponBuild c,
    fw_part_pose_t root,
    float rack,
    float pull,
    float arc,
    fw_alloc_t *frame)
{
   const CourierArt *a = art + c.stage;
   unsigned mag = !!(c.fitted & CAPACITY_FITTING), tube = !!(c.fitted & LONG_BARREL);
   unsigned count = (c.fitted & FITTING) ? 5 : 4;
   fw_part_batch_t *batch = fw_alloc_push_struct_array(frame, fw_part_batch_t, count);
   fw_part_pose_t *pose = fw_alloc_push_struct_array(frame, fw_part_pose_t, count);
   fw_vec3_t cycle = fw_vec3(0, 0, rack * (float[]){.026f, .033f, .041f, .048f}[c.stage]);
   fw_vec3_t extract = fw_vec3(.072f * arc, -.335f * pull, (c.stage == SHRIKE ? -.016f : .036f) * pull + .025f * arc);
   fw_vec3_t tip = a->tip[tube];
   fw_vec3_t accessory = {0};
   if (c.fitted & FITTING)
   {
      if (c.stage == WREN || c.stage == SHRIKE)
      {
         accessory = tip;
         tip = fw_add(tip, a->exit);
      }
      else if (c.stage == KESTREL)
         accessory = cycle;
   }
   const fw_part_t *pieces[] = {a->body, a->action, a->tube[tube], a->mag[mag], a->kit};
   fw_vec3_t offsets[] = {{0, 0, 0}, cycle, {0, 0, 0}, extract, accessory};
   for (unsigned i = 0; i < count; i++)
   {
      pose[i] = root;
      pose[i].origin = fw_part_point(root, offsets[i]);
      batch[i] = (fw_part_batch_t){.part = pieces[i], .poses = pose + i, .count = 1};
   }
   return (CourierPose){
       .parts = {batch, count},
       .grip = fw_part_point(root, a->grip),
       .support = fw_part_point(root, a->support),
       .mag = fw_part_point(root, fw_add(a->hold[mag], extract)),
       .muzzle = fw_part_point(root, tip)};
}
