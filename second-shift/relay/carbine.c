#include "carbine.h"

// Mount each carbine part in camera space, including its recoil along the view direction.
static fw_instance_t gun_part(const fw_view_t *view, fw_vec3_t offset, fw_vec3_t size, fw_vec3_t tint, fw_surface_t tile, float kick)
{
   fw_camera_t c = view->camera;
   fw_vec3_t center = fw_add(c.eye, fw_add(fw_scale(view->right, offset.x),
                                fw_add(fw_scale(view->up, offset.y), fw_scale(view->forward, offset.z - kick))));
   fw_instance_t part = {.center = center, .size = size, .tint = tint, .tile = tile};
   part.yaw = -c.yaw;
   part.tilt = c.pitch;
   return part;
}

void carbine_draw(bool upgraded, uint64_t age, fw_alloc_t *frame, const fw_view_t *view, fw_frame_overlay_t *out)
{
   fw_instance_t *boxes = fw_alloc_push_struct_array(frame, fw_instance_t, 4);
   unsigned n = 0;
   float kick = age < FW_TICKS_MS(100) ? .08f * (1.f - (float)age / FW_TICKS_MS(100)) : 0;
   fw_vec3_t metal = {.19f, .25f, .30f}, accent = upgraded ? fw_vec3(.26f, 1.2f, .98f) : fw_vec3(.95f, .56f, .21f);
   boxes[n++] = gun_part(view, fw_vec3(.23f, -.24f, .51f), fw_vec3(.15f, .15f, .41f), metal, FW_PANEL, kick);
   boxes[n++] = gun_part(view, fw_vec3(.23f, -.22f, .82f), fw_vec3(.094f, .094f, .26f), metal, FW_PANEL, kick);
   boxes[n++] = gun_part(view, fw_vec3(.23f, -.158f, .53f), fw_vec3(.06f, .025f, .23f), accent, FW_SIGNAL, kick);
   if (age < FW_TICKS_MS(50))
      boxes[n++] = gun_part(view, fw_vec3(.23f, -.22f, 1), fw_vec3(.085f, .085f, .13f), fw_vec3(2, 1.5f, .7f), FW_SIGNAL, kick);
   out->boxes = boxes;
   out->box_count = n;
}
