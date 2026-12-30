#pragma once
// Optional bindings for trusted Lua 5.2 games. All descriptors belong to
// the VM. The registry owns component values, event payloads and membership.
#include <fieldwork/game.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <float.h>
#include <stdio.h>
#include <string.h>

enum
{
   SCRIPT_TYPES = 32,
   SCRIPT_FIELDS = 64,
   SCRIPT_BYTES = SCRIPT_FIELDS * 16
};
typedef struct ScriptType
{
   fw_component_schema_t schema;
   fw_component_type_t component;
   fw_event_type_t event;
   bool is_event;
   _Alignas(8) unsigned char defaults[SCRIPT_BYTES];
   fw_component_field_t fields[];
} ScriptType;

typedef struct ScriptWorld
{
   fw_component_schema_t components[SCRIPT_TYPES];
   fw_event_schema_t events[SCRIPT_TYPES];
   ScriptType *types[SCRIPT_TYPES];
   unsigned component_count, event_count;
   fw_entity_registry_t *r;  // Non-null for the duration of one protected call.
   uint64_t epoch;
   bool sealed, published, readonly;
} ScriptWorld;

static ScriptWorld *script_world(lua_State *L)
{
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.world");
   ScriptWorld *w = lua_touserdata(L, -1);
   lua_pop(L, 1);
   return w;
}

static ScriptWorld *script_active(lua_State *L, bool write)
{
   ScriptWorld *w = script_world(L);
   if (!w->r || (write && w->readonly))
      luaL_error(L, "operation outside active simulation");
   return w;
}

static int script_bool(lua_State *L, bool value)
{
   lua_pushboolean(L, value);
   return 1;
}

static const char *script_string(lua_State *L, int i)
{
   luaL_checktype(L, i, LUA_TSTRING);
   size_t n;
   const char *s = lua_tolstring(L, i, &n);
   if (n != strlen(s))
      luaL_error(L, "embedded zero in name");
   return s;
}

static uint32_t script_uint(lua_State *L, int i)
{
   luaL_checktype(L, i, LUA_TNUMBER);
   double n = lua_tonumber(L, i);
   if (!(n >= 0 && n <= UINT32_MAX && floor(n) == n))
      luaL_error(L, "expected unsigned integer");
   return (uint32_t)n;
}

static fw_placement_id_t script_place(lua_State *L, int i)
{
   return (fw_placement_id_t){lua_isnoneornil(L, i) ? 0 : script_uint(L, i)};
}

// Intern the full eight bytes. Repeated query results can serve as table
// keys and the weak cache never keeps a retired actor alive.
static int script_push_id(lua_State *L, fw_entity_id_t id)
{
   if (!id.value)
   {
      lua_pushnil(L);
      return 1;
   }
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.ids");
   lua_pushlstring(L, (const char *)&id.value, sizeof(id.value));
   lua_pushvalue(L, -1);
   lua_rawget(L, -3);
   if (lua_isnil(L, -1))
   {
      lua_pop(L, 1);
      *(fw_entity_id_t *)lua_newuserdata(L, sizeof(id)) = id;
      luaL_setmetatable(L, "fw.id");
      lua_pushvalue(L, -2);
      lua_pushvalue(L, -2);
      lua_rawset(L, -5);
   }
   lua_replace(L, -3);
   lua_pop(L, 1);
   return 1;
}

static fw_entity_id_t script_id(lua_State *L, int i)
{
   return *(fw_entity_id_t *)luaL_checkudata(L, i, "fw.id");
}

static fw_vec3_t script_vec(lua_State *L, int i)
{
   i = lua_absindex(L, i);
   luaL_checktype(L, i, LUA_TTABLE);
   float v[3];
   for (int j = 0; j < 3; j++)
   {
      lua_rawgeti(L, i, j + 1);
      luaL_checktype(L, -1, LUA_TNUMBER);
      double n = lua_tonumber(L, -1);
      if (!(fabs(n) <= FLT_MAX))
         luaL_error(L, "invalid vector");
      v[j] = (float)n;
      lua_pop(L, 1);
   }
   return fw_vec3(v[0], v[1], v[2]);
}

static void script_push_vec(lua_State *L, fw_vec3_t v)
{
   lua_createtable(L, 3, 0);
   lua_pushnumber(L, v.x);
   lua_rawseti(L, -2, 1);
   lua_pushnumber(L, v.y);
   lua_rawseti(L, -2, 2);
   lua_pushnumber(L, v.z);
   lua_rawseti(L, -2, 3);
}

static void script_set_field(lua_State *L, const fw_component_field_t *f, unsigned char *bytes)
{
   unsigned char *p = bytes + f->offset;
   switch (f->kind)
   {
      case FW_FIELD_BOOL:
      {
         luaL_checktype(L, -1, LUA_TBOOLEAN);
         bool b = lua_toboolean(L, -1);
         memcpy(p, &b, sizeof(b));
         break;
      }
      case FW_FIELD_UINT:
      {
         uint32_t v = script_uint(L, -1);
         memcpy(p, &v, sizeof(v));
         break;
      }
      case FW_FIELD_ENUM:
      {
         const char *s = script_string(L, -1);
         uint32_t i = 0;
         while (i < f->choice_count && strcmp(s, f->choices[i]))
            ++i;
         if (i == f->choice_count)
            luaL_error(L, "invalid choice for %s", f->name);
         memcpy(p, &i, sizeof(i));
         break;
      }
      case FW_FIELD_FLOAT:
      {
         luaL_checktype(L, -1, LUA_TNUMBER);
         double n = lua_tonumber(L, -1);
         if (!(fabs(n) <= FLT_MAX))
            luaL_error(L, "invalid float");
         float v = (float)n;
         memcpy(p, &v, sizeof(v));
         break;
      }
      case FW_FIELD_VEC3:
      case FW_FIELD_COLOR:
      {
         fw_vec3_t v = script_vec(L, -1);
         memcpy(p, &v, sizeof(v));
         break;
      }
      case FW_FIELD_ENTITY:
      {
         fw_entity_id_t id = script_id(L, -1);
         memcpy(p, &id, sizeof(id));
         break;
      }
      case FW_FIELD_REFERENCE:
      {
         fw_authored_id_t uid;
         if (!fw_authored_id_parse(script_string(L, -1), &uid))
            luaL_error(L, "invalid authored ID");
         memcpy(p, &uid, sizeof(uid));
         break;
      }
   }
}

static void script_get_field(lua_State *L, const fw_component_field_t *f, const void *data)
{
   const unsigned char *p = (const unsigned char *)data + f->offset;
   switch (f->kind)
   {
      case FW_FIELD_BOOL:
         lua_pushboolean(L, *p);
         break;
      case FW_FIELD_UINT:
      case FW_FIELD_ENUM:
      {
         uint32_t v;
         memcpy(&v, p, sizeof(v));
         if (f->kind == FW_FIELD_UINT)
            lua_pushnumber(L, v);
         else if (v < f->choice_count)
            lua_pushstring(L, f->choices[v]);
         else
            luaL_error(L, "invalid enum value");
         break;
      }
      case FW_FIELD_FLOAT:
      {
         float v;
         memcpy(&v, p, sizeof(v));
         lua_pushnumber(L, v);
         break;
      }
      case FW_FIELD_VEC3:
      case FW_FIELD_COLOR:
      {
         fw_vec3_t v;
         memcpy(&v, p, sizeof(v));
         script_push_vec(L, v);
         break;
      }
      case FW_FIELD_ENTITY:
      {
         fw_entity_id_t v;
         memcpy(&v, p, sizeof(v));
         script_push_id(L, v);
         break;
      }
      case FW_FIELD_REFERENCE:
      {
         fw_authored_id_t uid;
         memcpy(&uid, p, sizeof(uid));
         char s[37];
         fw_authored_id_format(uid, s);
         lua_pushstring(L, s);
         break;
      }
   }
}

static void script_record(lua_State *L, const fw_component_schema_t *s, const void *data)
{
   lua_createtable(L, 0, s->field_count);
   for (unsigned i = 0; i < s->field_count; i++)
   {
      script_get_field(L, s->fields + i, data);
      lua_setfield(L, -2, s->fields[i].name);
   }
}

static const fw_component_field_t *script_field(lua_State *L, const fw_component_schema_t *s, int i)
{
   const char *key = script_string(L, i);
   for (unsigned j = 0; j < s->field_count; j++)
      if (!strcmp(key, s->fields[j].name))
         return s->fields + j;
   luaL_error(L, "unknown field %s in %s", key, s->key);
   return NULL;
}

// Validate a complete copy before changing the registry. Never expose
// writable pointers into a world to Lua or overwrite authored fields.
static void script_patch(lua_State *L, const fw_component_schema_t *s, int i, unsigned char *dst, bool edit)
{
   luaL_checktype(L, i, LUA_TTABLE);
   lua_pushnil(L);
   while (lua_next(L, i))
   {
      const fw_component_field_t *f = script_field(L, s, -2);
      if (edit && (f->flags & FW_FIELD_AUTHORED))
         luaL_error(L, "authored field %s is read-only", f->name);
      script_set_field(L, f, dst);
      lua_pop(L, 1);
   }
   // Attach and emit validate their inputs in Fieldwork. Direct edits
   // need the same check here before copying back the changed record.
   if (edit && !fw_component_valid(s, dst))
      luaL_error(L, "invalid value for %s", s->key);
}

// Pin descriptor strings and C arrays independently of the caller's tables.
static const char *script_label(lua_State *L, int i)
{
   const char *s = script_string(L, i);
   lua_pushvalue(L, i);
   luaL_ref(L, LUA_REGISTRYINDEX);
   return s;
}

static double script_bound(lua_State *L, const char *key, double fallback)
{
   lua_getfield(L, -1, key);
   double value = lua_isnil(L, -1) ? fallback : luaL_checknumber(L, -1);
   lua_pop(L, 1);
   return value;
}

static int script_declare(lua_State *L, bool event)
{
   ScriptWorld *w = script_world(L);
   unsigned n = w->component_count + w->event_count;
   if (w->sealed || n == SCRIPT_TYPES)
      return luaL_error(L, "declarations closed or limit reached");
   const char *key = script_label(L, 1);
   uint32_t version = script_uint(L, 2);
   luaL_checktype(L, 3, LUA_TTABLE);
   size_t count = lua_rawlen(L, 3);
   if (!count || count > SCRIPT_FIELDS)
      return luaL_error(L, "expected 1..64 fields");
   const unsigned capacity = event ? script_uint(L, 4) : 0;
   if (event && !capacity)
      return luaL_error(L, "empty event capacity");
   ScriptType *t = lua_newuserdata(L, sizeof(*t) + count * sizeof(*t->fields));
   memset(t, 0, sizeof(*t) + count * sizeof(*t->fields));
   t->schema = (fw_component_schema_t){
       .key = key, .version = version, .defaults = t->defaults, .fields = t->fields, .field_count = (unsigned)count};
   size_t size = 0, alignment = 1;
   for (unsigned i = 0; i < count; i++)
   {
      static const char *const kinds[] = {
          "bool", "float", "uint", "enum", "vec3", "color", "entity", "reference", NULL};
      static const unsigned sizes[] = {sizeof(bool), 4, 4, 4, 12, 12, 8, 16};
      static const unsigned alignments[] = {1, 4, 4, 4, 4, 4, 8, 8};
      lua_rawgeti(L, 3, i + 1);
      luaL_checktype(L, -1, LUA_TTABLE);
      fw_component_field_t *f = t->fields + i;
      lua_rawgeti(L, -1, 1);
      f->name = script_label(L, -1);
      lua_pop(L, 1);
      lua_rawgeti(L, -1, 2);
      f->kind = (fw_field_kind_t)luaL_checkoption(L, -1, NULL, kinds);
      lua_pop(L, 1);
      size_t a = alignments[f->kind];
      if (a > alignment)
         alignment = a;
      f->offset = (size + a - 1) / a * a;
      size = f->offset + sizes[f->kind];
      if (f->kind == FW_FIELD_ENUM)
      {
         lua_getfield(L, -1, "choices");
         luaL_checktype(L, -1, LUA_TTABLE);
         size_t len = lua_rawlen(L, -1);
         if (!len || len > 256)
            return luaL_error(L, "expected 1..256 choices");
         const char **names = lua_newuserdata(L, len * sizeof(*names));
         luaL_ref(L, LUA_REGISTRYINDEX);
         f->choices = names;
         f->choice_count = (unsigned)len;
         for (unsigned k = 0; k < len; k++)
         {
            lua_rawgeti(L, -1, k + 1);
            names[k] = script_label(L, -1);
            lua_pop(L, 1);
         }
         lua_pop(L, 1);
      }
      if (f->kind == FW_FIELD_FLOAT || f->kind == FW_FIELD_VEC3 || f->kind == FW_FIELD_COLOR ||
          f->kind == FW_FIELD_UINT)
      {
         f->min = script_bound(L, "min", f->kind == FW_FIELD_UINT ? 0 : -FLT_MAX);
         f->max = script_bound(L, "max", f->kind == FW_FIELD_UINT ? (double)UINT32_MAX : FLT_MAX);
      }
      lua_getfield(L, -1, "authored");
      if (lua_toboolean(L, -1))
         f->flags = FW_FIELD_AUTHORED;
      lua_pop(L, 1);
      lua_getfield(L, -1, "default");
      if (!lua_isnil(L, -1))
         script_set_field(L, f, t->defaults);
      lua_pop(L, 2);
   }
   t->schema.size = (size + alignment - 1) / alignment * alignment;
   if (!fw_component_valid(&t->schema, NULL))
      return luaL_error(L, "invalid schema %s", key);
   if (event)
      w->events[w->event_count++] = (fw_event_schema_t){t->schema, capacity};
   else
      w->components[w->component_count++] = t->schema;
   w->types[n] = t;
   t->is_event = event;
   luaL_setmetatable(L, event ? "fw.event" : "fw.component");
   lua_pushvalue(L, -1);
   luaL_ref(L, LUA_REGISTRYINDEX);
   return 1;
}

static int script_component(lua_State *L)
{
   return script_declare(L, false);
}
static int script_event(lua_State *L)
{
   return script_declare(L, true);
}

static void script_catalog(ScriptWorld *w, fw_game_module_t *m)
{
   w->sealed = true;
   m->components = (fw_component_catalog_t){w->components, w->component_count};
   m->events = (fw_event_catalog_t){w->events, w->event_count};
}

static bool script_bind(ScriptWorld *w, fw_entity_registry_t *r)
{
   for (unsigned i = 0; i < w->component_count + w->event_count; i++)
   {
      ScriptType *t = w->types[i];
      if (t->is_event)
      {
         t->event = fw_event_find(r, t->schema.key);
         if (!t->event.value)
            return false;
      }
      else
      {
         t->component = fw_component_register(r, &t->schema);
         if (!t->component.value)
            return false;
      }
   }
   return true;
}

// These generated entities own no data outside their components. Reuse
// the small world records only after the registry's destruction callback.
typedef struct ScriptRecord
{
   fw_entity_id_t id;
   fw_placement_id_t placement;
} ScriptRecord;

static void *script_root(fw_alloc_t *level)
{
   fw_pool_alloc_t *pool = fw_pool_alloc_create_with_alloc(level, sizeof(ScriptRecord));
   fw_world_set_root(level, pool);
   return pool;
}

static void script_release(fw_alloc_t *level, fw_entity_ref_t entity)
{
   if (entity.kind == 1)
      fw_pool_alloc_free_blk(fw_world_root(level), entity.object);
}

static int script_spawn(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   fw_placement_id_t place = script_place(L, 1);
   if (!fw_entity_registry_available(r))
      return luaL_error(L, "entity capacity reached");
   fw_pool_alloc_t *pool = fw_world_root(fw_entity_level(r));
   ScriptRecord *slot = fw_pool_alloc_get_blk(pool);
   *slot = (ScriptRecord){.id = fw_entity_register(r, slot, 1), .placement = place};
   if (!slot->id.value || (place.value && !fw_entity_bind_placement(r, slot->id, place)))
   {
      if (slot->id.value)
         fw_entity_unregister(r, slot->id);
      fw_pool_alloc_free_blk(pool, slot);
      return luaL_error(L, "spawn failed");
   }
   return script_push_id(L, slot->id);
}

static int script_destroy(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   return script_bool(L, fw_entity_request_destroy(r, script_id(L, 1)));
}

static int script_live(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   return script_bool(L, fw_entity_in_placement(r, script_id(L, 1), script_place(L, 2)));
}

static int script_resolve(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   fw_authored_id_t uid;
   if (!fw_authored_id_parse(script_string(L, 1), &uid))
      return luaL_error(L, "invalid authored ID");
   return script_push_id(L, fw_entity_find_authored(r, script_place(L, 2), uid));
}

static int script_tag(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   const char *name = script_string(L, 1);
   fw_tag_t tag = script_world(L)->readonly ? fw_tag_find(r, name) : fw_tag_intern(r, name);
   if (!tag.value)
      return luaL_error(L, "unknown or invalid tag %s", name);
   lua_pushinteger(L, tag.value);
   return 1;
}

static int script_add_tag(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   return script_bool(L, fw_entity_add_tag(r, script_id(L, 1), (fw_tag_t){script_uint(L, 2)}));
}

static int script_remove_tag(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   return script_bool(L, fw_entity_remove_tag(r, script_id(L, 1), (fw_tag_t){script_uint(L, 2)}));
}

static int script_has_tag(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   return script_bool(L, fw_has_tag(r, script_id(L, 1), (fw_tag_t){script_uint(L, 2)}));
}

static int script_attach(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   fw_entity_id_t id = script_id(L, 1);
   ScriptType *t = luaL_checkudata(L, 2, "fw.component");
   unsigned char data[SCRIPT_BYTES];
   memcpy(data, t->defaults, t->schema.size);
   if (!lua_isnoneornil(L, 3))
      script_patch(L, &t->schema, 3, data, false);
   return script_bool(L, fw_component_attach(r, id, &t->schema, data) == FW_COMPONENT_OK);
}

static int script_detach(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   ScriptType *t = luaL_checkudata(L, 2, "fw.component");
   return script_bool(L, fw_component_remove(r, script_id(L, 1), t->component) == FW_COMPONENT_OK);
}

static int script_has(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   ScriptType *t = luaL_checkudata(L, 2, "fw.component");
   return script_bool(L, fw_has_component(r, script_id(L, 1), t->component));
}

static int script_get(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   ScriptType *t = luaL_checkudata(L, 2, "fw.component");
   const void *data = fw_component_read(r, script_id(L, 1), t->component);
   if (!data)
      lua_pushnil(L);
   else if (lua_isnoneornil(L, 3))
      script_record(L, &t->schema, data);
   else
      script_get_field(L, script_field(L, &t->schema, 3), data);
   return 1;
}

static int script_write(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   ScriptType *t = luaL_checkudata(L, 2, "fw.component");
   void *dst = fw_component_edit(r, script_id(L, 1), t->component);
   if (!dst)
      return script_bool(L, false);
   unsigned char data[SCRIPT_BYTES];
   memcpy(data, dst, t->schema.size);
   script_patch(L, &t->schema, 3, data, true);
   memcpy(dst, data, t->schema.size);
   return script_bool(L, true);
}

static int script_box_center(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, false)->r;
   const fw_box_t *box = fw_box_get(r, script_id(L, 1));
   if (!box || !box->enabled)
      lua_pushnil(L);
   else
      script_push_vec(L, box->center);
   return 1;
}

static int script_attach_box(lua_State *L)
{
   fw_entity_registry_t *r = script_active(L, true)->r;
   return script_bool(L, fw_box_attach(r, script_id(L, 1), script_vec(L, 2), script_vec(L, 3)) == FW_COMPONENT_OK);
}

// Closures own their cursors. An old closure cannot dereference an abandoned
// registry, a new event batch or a previous fixed update's sample array.
typedef struct ScriptCursor
{
   uint64_t epoch;
   const fw_component_schema_t *schema;
   union
   {
      fw_query_t tags;
      fw_point_query_t points;
      fw_event_reader_t events;
   };
} ScriptCursor;

static ScriptCursor *script_cursor(lua_State *L)
{
   ScriptCursor *it = lua_touserdata(L, lua_upvalueindex(1));
   if (script_active(L, false)->epoch != it->epoch)
      luaL_error(L, "expired iterator");
   return it;
}

static int script_next_entity(lua_State *L)
{
   fw_entity_id_t id;
   return fw_query_next(&script_cursor(L)->tags, &id) ? script_push_id(L, id) : 0;
}

static int script_match(lua_State *L)
{
   ScriptWorld *w = script_active(L, false);
   fw_tag_t tag = {script_uint(L, 1)};
   fw_placement_id_t place = script_place(L, 3);
   ScriptType *type = lua_isnoneornil(L, 2) ? NULL : luaL_checkudata(L, 2, "fw.component");
   ScriptCursor *it = lua_newuserdata(L, sizeof(*it));
   it->epoch = w->epoch;
   it->tags = type ? fw_entities_tagged_with(w->r, place, tag, type->component) : fw_entities_tagged(w->r, place, tag);
   lua_pushcclosure(L, script_next_entity, 1);
   return 1;
}

typedef struct ScriptPoints
{
   uint64_t epoch;
   fw_point_set_t set;
   fw_entity_point_t samples[];
} ScriptPoints;

static int script_points(lua_State *L)
{
   ScriptWorld *w = script_active(L, false);
   luaL_checktype(L, 1, LUA_TTABLE);
   size_t n = lua_rawlen(L, 1);
   if (n > UINT32_MAX || n > (SIZE_MAX - sizeof(ScriptPoints)) / sizeof(fw_entity_point_t))
      return luaL_error(L, "too many points");
   fw_vec3_t origin = lua_isnoneornil(L, 2) ? (fw_vec3_t){0} : script_vec(L, 2);
   ScriptPoints *points = lua_newuserdata(L, sizeof(*points) + n * sizeof(fw_entity_point_t));
   points->epoch = w->epoch;
   points->set = (fw_point_set_t){.points = points->samples, .count = (unsigned)n, .origin = origin};
   luaL_setmetatable(L, "fw.points");
   for (unsigned i = 0; i < n; i++)
   {
      lua_rawgeti(L, 1, i + 1);
      luaL_checktype(L, -1, LUA_TTABLE);
      lua_rawgeti(L, -1, 1);
      lua_rawgeti(L, -2, 2);
      points->samples[i] = (fw_entity_point_t){script_id(L, -2), script_vec(L, -1)};
      lua_pop(L, 3);
   }
   return 1;
}

static int script_next_point(lua_State *L)
{
   fw_entity_id_t id;
   return fw_point_next(&script_cursor(L)->points, &id) ? script_push_id(L, id) : 0;
}

static int script_in_box(lua_State *L)
{
   ScriptWorld *w = script_active(L, false);
   ScriptPoints *points = luaL_checkudata(L, 2, "fw.points");
   if (points->epoch != w->epoch)
      return luaL_error(L, "expired point set");
   ScriptCursor *it = lua_newuserdata(L, sizeof(*it));
   it->epoch = w->epoch;
   it->points = fw_points_in_box(w->r, script_id(L, 1), &points->set);
   lua_pushvalue(L, 2);
   lua_pushcclosure(L, script_next_point, 2);
   return 1;
}

static int script_emit(lua_State *L)
{
   ScriptWorld *w = script_active(L, true);
   ScriptType *t = luaL_checkudata(L, 1, "fw.event");
   fw_entity_id_t scope = lua_isnoneornil(L, 3) ? (fw_entity_id_t){0} : script_id(L, 3);
   unsigned char payload[SCRIPT_BYTES];
   memcpy(payload, t->defaults, t->schema.size);
   script_patch(L, &t->schema, 2, payload, false);
   return script_bool(L, fw_event_emit(w->r, t->event, scope, payload, t->schema.size));
}

static int script_next_event(lua_State *L)
{
   ScriptCursor *it = script_cursor(L);
   const void *ev = fw_event_next(&it->events);
   if (!ev)
      return 0;
   script_record(L, it->schema, ev);
   lua_pushnumber(L, (lua_Number)it->events.tick);
   lua_pushnumber(L, it->events.sequence);
   script_push_id(L, it->events.scope);
   return 4;
}

static int script_each(lua_State *L)
{
   ScriptWorld *w = script_active(L, false);
   if (!w->published)
      return luaL_error(L, "read events only during publication");
   ScriptType *t = luaL_checkudata(L, 1, "fw.event");
   fw_entity_id_t scope = lua_isnoneornil(L, 2) ? (fw_entity_id_t){0} : script_id(L, 2);
   ScriptCursor *it = lua_newuserdata(L, sizeof(*it));
   it->epoch = w->epoch;
   it->schema = &t->schema;
   it->events = fw_events_read(w->r, t->event, scope);
   lua_pushcclosure(L, script_next_event, 1);
   return 1;
}

static int script_id_text(lua_State *L)
{
   char text[32];
   snprintf(text, sizeof(text), "%llu", (unsigned long long)script_id(L, 1).value);
   lua_pushstring(L, text);
   return 1;
}

static int script_api(lua_State *L)
{
   static const luaL_Reg api[] = {
       {"component", script_component},
       {"event", script_event},
       {"spawn", script_spawn},
       {"destroy", script_destroy},
       {"live", script_live},
       {"resolve", script_resolve},
       {"tag", script_tag},
       {"add_tag", script_add_tag},
       {"remove_tag", script_remove_tag},
       {"has_tag", script_has_tag},
       {"match", script_match},
       {"has", script_has},
       {"attach", script_attach},
       {"detach", script_detach},
       {"get", script_get},
       {"write", script_write},
       {"box_center", script_box_center},
       {"attach_box", script_attach_box},
       {"points", script_points},
       {"in_box", script_in_box},
       {"emit", script_emit},
       {"each", script_each},
       {NULL, NULL}};
   ScriptWorld *w = lua_newuserdata(L, sizeof(*w));
   *w = (ScriptWorld){0};
   lua_setfield(L, LUA_REGISTRYINDEX, "fw.world");
   luaL_newmetatable(L, "fw.id");
   lua_pushcfunction(L, script_id_text);
   lua_setfield(L, -2, "__tostring");
   lua_pop(L, 1);
   luaL_newmetatable(L, "fw.component");
   lua_pop(L, 1);
   luaL_newmetatable(L, "fw.event");
   lua_pop(L, 1);
   luaL_newmetatable(L, "fw.points");
   lua_pop(L, 1);
   lua_newtable(L);
   lua_newtable(L);
   lua_pushliteral(L, "v");
   lua_setfield(L, -2, "__mode");
   lua_setmetatable(L, -2);
   lua_setfield(L, LUA_REGISTRYINDEX, "fw.ids");
   luaL_newlib(L, api);
   return 1;
}
