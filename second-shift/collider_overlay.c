#include "collider_overlay.h"
#include "station.h"
#include <string.h>

// std140 layout in colliders.frag. Store projected corners once per frame.
// A sphere reuses the same space for its centre, radius and local axes.
typedef struct
{
   float x, y, z, w;
} Vec4;
typedef struct
{
   Vec4 bounds, corners[8];
} Wire;
typedef struct
{
   Vec4 camera;
   Wire shapes[ROOSTS * GIB_COUNT];
} Wires;
_Static_assert(ROOSTS *GIB_COUNT == 54, "match colliders.frag");

static Vec4 view_vector(const fw_view_t *v, fw_vec3_t d, float w)
{
   return (Vec4){fw_dot(d, v->right), fw_dot(d, v->up), fw_dot(d, v->forward), w};
}

static bool project(const fw_view_t *v, const FragmentCollider *c, Wire *w)
{
   fw_vec3_t center = fw_sub(c->pose.origin, v->camera.eye);
   fw_vec3_t toward = v->orthographic ? v->forward : center;
   fw_vec3_t axes[3] = {c->pose.x, c->pose.y, c->pose.z};
   float half[3] = {c->half_size.x, c->half_size.y, c->half_size.z};
   Vec4 bounds = {1, 1, 0, 0};
   for (int i = 0; i < 8; i++)
   {
      fw_vec3_t p = c->pose.origin;
      int front = 0;
      for (int j = 0; j < 3; j++)
      {
         float sign = i & (1 << j) ? 1 : -1;
         p = fw_add(p, fw_scale(axes[j], sign * half[j]));
         if (sign * fw_dot(axes[j], toward) < (v->orthographic ? 0 : -half[j]))
            front |= 1 << j;
      }
      fw_vec3_t screen;
      if (!fw_view_project(v, p, &screen))
         return false;
      float x = screen.x / v->viewport.width, y = screen.y / v->viewport.height;
      bounds.x = fminf(bounds.x, x);
      bounds.y = fminf(bounds.y, y);
      bounds.z = fmaxf(bounds.z, x);
      bounds.w = fmaxf(bounds.w, y);
      w->corners[i] = (Vec4){x, y, front, 0};
   }
   w->bounds = bounds;
   if (c->sphere)
   {
      w->corners[0] = view_vector(v, center, c->half_size.x);
      for (int j = 0; j < 3; ++j)
         w->corners[j + 1] = view_vector(v, axes[j], 0);
   }
   return bounds.x < bounds.z && bounds.y < bounds.w;
}

void collider_overlay(fw_game_t *g, const fw_view_t *v, fw_frame_overlay_t *out)
{
   Station *s = g->state;
   Habitat *h = s->habitat;
   Wires *data = fw_alloc_push_struct(g->frame, Wires);
   unsigned count = 0;
   for (unsigned i = 0; i < ROOSTS; i++)
      for (unsigned j = 0; j < GIB_COUNT; j++)
      {
         FragmentCollider c;
         if (fragment_collider(h->physics, &h->animals[i].burst, j, &c) && project(v, &c, &data->shapes[count]))
            count++;
      }
   if (!count)
      return;
   data->camera = (Vec4){v->half_width, v->half_height, v->orthographic, count};
   if (!s->collider_shader)
      s->collider_shader = fw_renderer_load_post_shader(g->renderer, "colliders.frag", sizeof(Wires));
   if (!s->collider_shader)
   {
      s->show_colliders = false;
      return;
   }
   unsigned n = out->post.count;
   fw_post_pass_t *chain = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, n + 1);
   memcpy(chain, out->post.passes, n * sizeof(*chain));
   chain[n] = (fw_post_pass_t){s->collider_shader, data};
   out->post = (fw_post_chain_t){chain, n + 1};
}
