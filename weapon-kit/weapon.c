#include "weapon.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Immutable compiler output is owned by the module. None of its addresses
// enter an inventory record or an action snapshot.
typedef struct
{
   const char *name;
   unsigned axes;
   float keys[WK_INPUTS][WK_RANK + 1];
} curve_t;
typedef struct
{
   float x, y, z, w, h, d, pitch, turn, show;
} change_t;
typedef struct
{
   unsigned channel;
   change_t delta;
} binding_t;
typedef struct
{
   const char *name;
   int parent, repeat;
   bool end, ring;
   unsigned slot;
   fw_vec3_t tint;
   change_t base;
   unsigned first, count;
   const char *mesh, *mount;
   fw_vec3_t finish;
   const char *keys[FW_PART_WEIGHTS];
   uint8_t channels[FW_PART_WEIGHTS];
} part_t;
typedef struct
{
   const char *name, *action;
   uint8_t min[WK_INPUTS];
   float set[WK_CHANNELS];
   const float (*tracks)[5];
   unsigned track_count;
} form_t;
typedef struct
{
   const char *name;
   uint32_t id;
   const char *axes[WK_INPUTS];
   unsigned n_axes, ticks, n_stats, n_shapes, n_parts, n_forms, motion;
   const curve_t *stats, *shapes;
   const part_t *parts;
   const binding_t *bindings;
   const form_t *forms;
   unsigned n_stages;
   uint8_t stages[WK_CHANNELS];
   const char *library;
} recipe_t;

#include "catalog.inc"

unsigned wk_count(void)
{
   return sizeof catalog / sizeof *catalog;
}
const char *wk_name(unsigned index)
{
   return index < wk_count() ? catalog[index].name : NULL;
}
static const recipe_t *lookup(uint32_t id)
{
   for (unsigned i = 0; i < wk_count(); ++i)
      if (catalog[i].id == id)
         return catalog + i;
   return NULL;
}
const char *wk_axis(uint32_t id, unsigned i)
{
   const recipe_t *r = lookup(id);
   return r && i < r->n_axes ? r->axes[i] : NULL;
}
const char *wk_stat_name(uint32_t id, unsigned i)
{
   const recipe_t *r = lookup(id);
   return r && i < r->n_stats ? r->stats[i].name : NULL;
}
static bool valid(const recipe_t *r, wk_levels_t a)
{
   if (!r)
      return false;
   for (unsigned i = 0; i < WK_INPUTS; i++)
      if (a.rank[i] > (i < r->n_axes ? WK_RANK : 0))
         return false;
   return true;
}
static unsigned form_index(const recipe_t *r, wk_levels_t levels)
{
   for (unsigned j = 0; j < r->n_forms; j++)
   {
      unsigned i = 0;
      while (i < r->n_axes && levels.rank[i] >= r->forms[j].min[i])
         i++;
      if (i == r->n_axes)
         return j;
   }
   return r->n_forms - 1;  // Compiler requires a final unconditional form.
}
static float curve(const curve_t *c, const wk_state_t *s)
{
   float value = 1;
   for (unsigned i = 0; i < WK_INPUTS; ++i)
   {
      if (!(c->axes & (1u << i)))
         continue;
      unsigned rank = s->levels.rank[i];
      float v = c->keys[i][rank];
      if (rank < WK_RANK && s->fraction[i] > 0)
         v += s->fraction[i] * (c->keys[i][rank + 1] - v);
      value *= v;
   }
   return value;
}
static void target(const recipe_t *r, const wk_state_t *s, float *values)
{
   const form_t *f = &r->forms[form_index(r, s->levels)];
   memcpy(values, f->set, sizeof f->set);
   for (unsigned i = 0; i < r->n_shapes; i++)
      values[i] = curve(r->shapes + i, s);
}

bool wk_drive(wk_state_t *s, const float ranks[WK_INPUTS])
{
   const recipe_t *r = s ? lookup(s->recipe) : NULL;
   if (!r || !ranks)
      return false;
   for (unsigned i = 0; i < WK_INPUTS; i++)
      if (!(ranks[i] >= 0 && ranks[i] <= (i < r->n_axes ? WK_RANK : 0)))
         return false;
   for (unsigned i = 0; i < WK_INPUTS; i++)
   {
      s->levels.rank[i] = (uint8_t)ranks[i];
      s->fraction[i] = ranks[i] - s->levels.rank[i];
   }
   target(r, s, s->from);
   return true;
}

bool wk_equip(wk_state_t *out, const char *name, wk_levels_t levels)
{
   if (!out || !name)
      return false;
   for (unsigned i = 0; i < wk_count(); i++)
   {
      const recipe_t *r = catalog + i;
      if (strcmp(r->name, name) || !valid(r, levels))
         continue;
      *out = (wk_state_t){.recipe = r->id, .levels = levels};
      target(r, out, out->from);
      return true;
   }
   return false;
}
bool wk_resolve(const wk_state_t *s, wk_result_t *out)
{
   const recipe_t *r = s ? lookup(s->recipe) : NULL;
   if (!out || !r || !valid(r, s->levels))
      return false;
   *out = (wk_result_t){.recipe = r->id, .form = form_index(r, s->levels)};
   for (unsigned i = 0; i < r->n_stats; i++)
   {
      const curve_t *c = r->stats + i;
      float value = curve(c, s);
      out->stats[i] = !strcmp(c->name, "use_ticks") || !strcmp(c->name, "rounds") ? roundf(value) : value;
   }
   return true;
}
static const form_t *resolved(const wk_result_t *v)
{
   const recipe_t *r = v ? lookup(v->recipe) : NULL;
   return r && v->form < r->n_forms ? r->forms + v->form : NULL;
}
const char *wk_form(const wk_result_t *v)
{
   const form_t *f = resolved(v);
   return f ? f->name : NULL;
}
const char *wk_action(const wk_result_t *v)
{
   const form_t *f = resolved(v);
   return f ? f->action : NULL;
}
bool wk_stat(const wk_result_t *v, const char *name, float *out)
{
   const recipe_t *r = v ? lookup(v->recipe) : NULL;
   if (!r || !out || !name)
      return false;
   for (unsigned i = 0; i < r->n_stats; ++i)
      if (!strcmp(name, r->stats[i].name))
      {
         *out = v->stats[i];
         return true;
      }
   return false;
}
static float unit(float x)
{
   return fminf(1, fmaxf(0, x));
}
static float progress(uint64_t tick, float alpha, uint64_t start, unsigned duration)
{
   if (tick < start)
      return 0;
   if (tick - start >= duration)
      return 1;
   return unit(((float)(tick - start) + alpha) / duration);
}
static void shape(const recipe_t *r, const wk_state_t *s, uint64_t tick, float alpha, float *values)
{
   target(r, s, values);
   float t = progress(tick, alpha, s->morph_start, r->ticks);
   if (t >= 1)
      return;
   float phase[WK_CHANNELS];
   for (unsigned i = 0; i < r->motion; i++)
      phase[i] = t;

   // Allocate time only to stages that still need to move. Retract in reverse
   // order before deploying new parts. Other channels evolve throughout.
   float distance = 0;
   for (unsigned j = 0; j < r->n_stages; j++)
   {
      unsigned i = r->stages[j];
      distance += fabsf(values[i] - s->from[i]);
   }
   float cursor = t * distance;
   for (unsigned j = 0; j < 2 * r->n_stages; j++)
   {
      bool retract = j < r->n_stages;
      unsigned i = r->stages[retract ? r->n_stages - 1 - j : j - r->n_stages];
      float step = retract ? s->from[i] - values[i] : values[i] - s->from[i];
      if (step <= 0)
         continue;
      phase[i] = unit(cursor / step);
      cursor -= step;
   }
   for (unsigned i = 0; i < r->motion; i++)
   {
      float u = phase[i];
      u = u * u * (3 - 2 * u);
      values[i] = s->from[i] + u * (values[i] - s->from[i]);
   }
}
bool wk_retarget(wk_state_t *s, wk_levels_t levels, uint64_t tick)
{
   const recipe_t *r = s ? lookup(s->recipe) : NULL;
   if (!r || !valid(r, levels) || !valid(r, s->levels) || tick < s->morph_start)
      return false;
   const float zero[WK_INPUTS] = {0};
   if (!memcmp(s->levels.rank, levels.rank, sizeof levels.rank) && !memcmp(s->fraction, zero, sizeof zero))
      return true;
   float values[WK_CHANNELS];
   shape(r, s, tick, 0, values);
   memcpy(s->from, values, sizeof values);
   s->levels = levels;
   memset(s->fraction, 0, sizeof s->fraction);
   s->morph_start = tick;
   return true;
}
bool wk_begin(wk_state_t *s, uint64_t tick, wk_result_t *event)
{
   if (!s || !event || tick < s->morph_start || tick < s->action_start || tick - s->action_start < s->action_ticks)
      return false;
   wk_result_t v;
   float length;
   if (!wk_resolve(s, &v) || !wk_stat(&v, "use_ticks", &length))
      return false;
   s->action_ticks = (uint16_t)length;
   s->action_form = v.form;
   s->action_start = tick;
   *event = v;
   return true;
}
static void motion(const recipe_t *r, const wk_state_t *s, uint64_t tick, float alpha, float *values)
{
   if (!s->action_ticks || tick < s->action_start)
      return;
   float t = progress(tick, alpha, s->action_start, s->action_ticks);
   if (t >= 1)
      return;
   const form_t *f = r->forms + s->action_form;
   float phase = t * 4;
   unsigned j = (unsigned)phase;
   for (unsigned i = 0; i < f->track_count; i++)
   {
      const float *k = f->tracks[i];
      values[r->motion + i] = k[j] + (k[j + 1] - k[j]) * (phase - j);
   }
}
static fw_vec3_t pitch(fw_vec3_t p, float a)
{
   const float c = cosf(a), s = sinf(a);
   return fw_vec3(p.x, c * p.y + s * p.z, c * p.z - s * p.y);
}
static fw_vec3_t turn(fw_vec3_t p, float a)
{
   const float c = cosf(a), s = sinf(a);
   return fw_vec3(c * p.x - s * p.y, s * p.x + c * p.y, p.z);
}
static void add(change_t *v, change_t d, float k)
{
   v->x += k * d.x;
   v->y += k * d.y;
   v->z += k * d.z;
   v->w += k * d.w;
   v->h += k * d.h;
   v->d += k * d.d;
   v->pitch += k * d.pitch;
   v->turn += k * d.turn;
   v->show += k * d.show;
}
bool wk_sample(const wk_state_t *s, uint64_t tick, float alpha, wk_pose_t *out)
{
   const recipe_t *r = s ? lookup(s->recipe) : NULL;
   if (!out || !r || !valid(r, s->levels) || s->action_form >= r->n_forms || !(0 <= alpha && alpha <= 1))
      return false;
   float values[WK_CHANNELS];
   shape(r, s, tick, alpha, values);
   motion(r, s, tick, alpha, values);
   out->recipe = r->id;
   out->count = r->n_parts;
   const float radians = .01745329252f;
   for (unsigned i = 0; i < r->n_parts; i++)
   {
      const part_t *p = &r->parts[i];
      change_t v = p->base;
      for (unsigned j = 0; j < p->count; j++)
      {
         const binding_t *b = &r->bindings[p->first + j];
         add(&v, b->delta, values[b->channel]);
      }
      const wk_node_t *parent = p->parent < 0 ? NULL : &out->nodes[p->parent];
      fw_vec3_t origin = parent ? (p->end ? parent->tip : parent->base) : fw_vec3(0, 0, 0);
      float inherited = parent ? parent->pitch : 0;
      float k = unit(v.show) * (parent ? parent->visibility : 1);
      if (p->repeat >= 0)
         k *= unit(values[p->repeat] - p->slot);
      if (p->ring)
         v.turn += 360.f * (float)p->slot / fmaxf(1.f, values[p->repeat]);
      fw_vec3_t offset = turn(fw_vec3(v.x, v.y, v.z), v.turn * radians);
      if (parent)
         offset = fw_scale(offset, parent->visibility);
      fw_vec3_t base = fw_add(origin, pitch(offset, inherited));
      float a = v.pitch * radians + inherited;
      fw_vec3_t size = fw_scale(fw_vec3(v.w, v.h, v.d), k);
      fw_vec3_t tip = fw_add(base, pitch(fw_vec3(0, 0, size.z), a));
      out->nodes[i] = (wk_node_t){base, tip, size, a, k, {0}};
      for (unsigned j = 0; j < FW_PART_WEIGHTS && p->keys[j]; j++)
         out->nodes[i].keys[j] = unit(values[p->channels[j]]);
   }
   return true;
}
const wk_node_t *wk_socket(const wk_pose_t *p, const char *name)
{
   const recipe_t *r = p ? lookup(p->recipe) : NULL;
   if (!r || !name || p->count != r->n_parts)
      return NULL;
   for (unsigned i = 0; i < p->count; i++)
      if (!strcmp(r->parts[i].name, name))
         return p->nodes + i;
   return NULL;
}
static unsigned
boxes(const recipe_t *r, const wk_pose_t *p, const fw_view_t *v, fw_vec3_t origin, float scale, fw_instance_t *dst)
{
   unsigned count = 0;
   for (unsigned i = 0; i < p->count; i++)
   {
      const wk_node_t *n = p->nodes + i;
      if (n->visibility <= .0001f || n->size.z == 0)
         continue;
      fw_vec3_t local = fw_scale(fw_lerp(n->base, n->tip, .5f), scale);
      fw_vec3_t c = fw_add(
          origin, fw_add(fw_scale(v->right, local.x), fw_add(fw_scale(v->up, local.y), fw_scale(v->forward, local.z))));
      dst[count++] = (fw_instance_t){
          .center = c,
          .size = fw_scale(n->size, scale),
          .tilt = v->camera.pitch + n->pitch,
          .yaw = -v->camera.yaw,
          .tint = r->parts[i].tint,
          .tile = FW_PANEL};
   }
   return count;
}
bool wk_overlay(
    const wk_pose_t *p,
    const fw_view_t *v,
    fw_vec3_t hand,
    float scale,
    fw_alloc_t *frame,
    fw_frame_overlay_t *out)
{
   const recipe_t *r = p ? lookup(p->recipe) : NULL;
   if (!r || p->count != r->n_parts || !v || !frame || !out || !(scale > 0) || out->box_count > UINT32_MAX - p->count ||
       (out->box_count && !out->boxes))
      return false;
   fw_vec3_t origin = fw_add(
       v->camera.eye,
       fw_add(fw_scale(v->right, hand.x), fw_add(fw_scale(v->up, hand.y), fw_scale(v->forward, hand.z))));
   fw_instance_t *dst = fw_alloc_push_struct_array(frame, fw_instance_t, out->box_count + p->count);
   if (out->box_count)
      memcpy(dst, out->boxes, sizeof(*dst) * out->box_count);
   out->box_count += boxes(r, p, v, origin, scale, dst + out->box_count);
   out->boxes = dst;
   return true;
}
bool wk_world_batch(
    const wk_pose_t *p,
    fw_vec3_t origin,
    float heading,
    float scale,
    fw_alloc_t *frame,
    fw_rigid_batch_t *out)
{
   const recipe_t *r = p ? lookup(p->recipe) : NULL;
   if (!r || p->count != r->n_parts || !frame || !out || !(scale > 0))
      return false;
   fw_view_t v = fw_view_prepare((fw_camera_t){.yaw = heading}, (fw_viewport_t){1, 1, 1});
   fw_instance_t *dst = fw_alloc_push_struct_array(frame, fw_instance_t, p->count);
   unsigned n = boxes(r, p, &v, origin, scale, dst);
   *out = fw_rigid_boxes(dst, n);
   return true;
}

const char *wk_library(uint32_t recipe)
{
   const recipe_t *r = lookup(recipe);
   return r ? r->library : NULL;
}
bool wk_bind(wk_art_t *art, uint32_t recipe, const fw_part_library_t *library)
{
   const recipe_t *r = lookup(recipe);
   if (!r || !art || !library || !r->library)
      return false;
   *art = (wk_art_t){0};
   for (unsigned i = 0; i < r->n_parts; i++)
   {
      const part_t *p = r->parts + i;
      if (!p->mesh)
         continue;
      const fw_part_t *m = fw_part_find(library, p->mesh);
      if (!m)
      {
         fprintf(stderr, "%s / %s needs mesh %s in %s\n", r->name, p->name, p->mesh, r->library);
         return false;
      }
      art->meshes[i] = m;
      for (unsigned j = 0; j < FW_PART_WEIGHTS && p->keys[j]; j++)
      {
         art->slots[i][j] = fw_part_weight(m, p->keys[j]);
         if (art->slots[i][j] < 0)
         {
            fprintf(stderr, "%s / %s needs shape key %s\n", r->name, p->mesh, p->keys[j]);
            return false;
         }
      }
      if (p->mount && !fw_part_socket(art->meshes[p->parent], p->mount, art->mounts + i))
      {
         fprintf(stderr, "%s / %s needs mount %s\n", r->name, p->name, p->mount);
         return false;
      }
   }
   art->recipe = recipe;
   return true;
}

static fw_vec3_t direction(const fw_part_pose_t *m, fw_vec3_t v)
{
   return fw_add(fw_scale(m->x, v.x), fw_add(fw_scale(m->y, v.y), fw_scale(m->z, v.z)));
}
bool wk_meshes(
    const wk_pose_t *pose,
    const wk_art_t *art,
    const fw_view_t *v,
    fw_vec3_t origin,
    float scale,
    fw_alloc_t *frame,
    fw_parts_t *out)
{
   const recipe_t *r = pose ? lookup(pose->recipe) : NULL;
   if (!r || !art || art->recipe != pose->recipe || pose->count != r->n_parts || !v || !frame || !out || !(scale > 0))
      return false;
   fw_part_pose_t *poses = fw_alloc_push_struct_array(frame, fw_part_pose_t, r->n_parts);
   fw_part_batch_t *batches = fw_alloc_push_struct_array(frame, fw_part_batch_t, r->n_parts);
   // Game forward maps to glTF -Z. Dimensions are relative to the mesh at rest.
   fw_part_pose_t grip = {
       .origin = origin, .x = fw_scale(v->right, scale), .y = fw_scale(v->up, scale), .z = fw_scale(v->forward, scale)};
   unsigned count = 0;
   for (unsigned i = 0; i < r->n_parts; i++)
   {
      const part_t *p = r->parts + i;
      const wk_node_t *n = pose->nodes + i;
      if (!p->mesh || n->visibility <= .0001f)
         continue;
      fw_part_pose_t *m = poses + i;
      fw_vec3_t x = grip.x, y = direction(&grip, pitch(fw_vec3(0, 1, 0), n->pitch)),
                z = direction(&grip, pitch(fw_vec3(0, 0, -1), n->pitch));
      m->origin = fw_part_point(grip, n->base);
      if (p->mount)
      {
         const fw_part_pose_t *parent = poses + p->parent, *anchor = art->mounts + i;
         m->origin = fw_part_point(*parent, anchor->origin);
         x = direction(parent, anchor->x);
         y = direction(parent, anchor->y);
         z = direction(parent, anchor->z);
         // Parent visibility has already been accumulated into n->size.
         float inv = 1 / pose->nodes[p->parent].visibility;
         x = fw_scale(x, inv);
         y = fw_scale(y, inv);
         z = fw_scale(z, inv);
      }
      m->x = fw_scale(x, n->size.x / p->base.w);
      m->y = fw_scale(y, n->size.y / p->base.h);
      m->z = fw_scale(z, n->size.z / p->base.d);
      for (unsigned j = 0; j < FW_PART_WEIGHTS && p->keys[j]; j++)
         m->weights[art->slots[i][j]] = n->keys[j];
      fw_part_batch_t *last = count ? batches + count - 1 : NULL;
      if (last && last->poses + last->count == m && last->part == art->meshes[i] &&
          !memcmp(&last->tint, &p->finish, sizeof p->finish))
         last->count++;
      else
         batches[count++] = (fw_part_batch_t){.part = art->meshes[i], .poses = m, .count = 1, .tint = p->finish};
   }
   *out = (fw_parts_t){batches, count};
   return true;
}
