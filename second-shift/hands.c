#include "station.h"
#include <stdio.h>
#include <string.h>

static float ease(float a, float b, float x)
{
   float t = fminf(1, fmaxf(0, (x - a) / (b - a)));
   return t * t * (3 - 2 * t);
}

static fw_vec3_t unit(fw_vec3_t v)
{
   return fw_scale(v, 1 / fmaxf(.00001f, sqrtf(fw_dot(v, v))));
}
static fw_vec3_t cross(fw_vec3_t a, fw_vec3_t b)
{
   return fw_vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static fw_vec3_t blend(fw_vec3_t a, fw_vec3_t b, float t)
{
   return fw_add(fw_scale(a, cosf(t)), fw_scale(b, sinf(t)));
}
static void tilt(fw_view_t *v, float pitch, float roll)
{
   fw_vec3_t up = v->up;
   v->up = blend(up, v->forward, -pitch);
   v->forward = blend(v->forward, up, pitch);
   up = v->up;
   v->up = blend(up, v->right, -roll);
   v->right = blend(v->right, up, roll);
}
static void pan_hand(fw_view_t *b, float yaw)
{
   fw_vec3_t right = b->right;
   b->right = blend(right, b->forward, -yaw);
   b->forward = blend(b->forward, right, yaw);
}

static fw_vec3_t point(const fw_view_t *v, fw_vec3_t origin, fw_vec3_t p)
{
   return fw_add(origin, fw_add(fw_scale(v->right, p.x), fw_add(fw_scale(v->up, p.y), fw_scale(v->forward, p.z))));
}

static fw_part_pose_t glove(const fw_view_t *v, fw_vec3_t where, float size, float angle)
{
   fw_view_t basis = *v;
   tilt(&basis, angle, 0);
   return (fw_part_pose_t){
       .origin = where,
       .x = fw_scale(basis.right, size),
       .y = fw_scale(basis.up, size),
       .z = fw_scale(basis.forward, -size)};
}

static void add(fw_part_batch_t *b, unsigned *n, const fw_part_t *mesh, fw_part_pose_t *poses, fw_part_pose_t p)
{
   poses[*n] = p;
   b[*n] = (fw_part_batch_t){.part = mesh, .poses = poses + *n, .count = 1};
   ++*n;
}

static fw_vec3_t middle(const wk_node_t *n, float t)
{
   return fw_lerp(n->base, n->tip, t);
}
static void slide(wk_pose_t *pose, const char *name, fw_vec3_t d)
{
   const wk_node_t *node = wk_socket(pose, name);
   if (!node)
      return;
   wk_node_t *n = pose->nodes + (node - pose->nodes);
   n->base = fw_add(n->base, d);
   n->tip = fw_add(n->tip, d);
}

static fw_vec3_t hinge(fw_vec3_t p, fw_vec3_t pivot, float a)
{
   fw_vec3_t d = fw_sub(p, pivot);
   return fw_add(pivot, fw_vec3(d.x, d.y * cosf(a) + d.z * sinf(a), d.z * cosf(a) - d.y * sinf(a)));
}

static void pivot(wk_node_t *n, fw_vec3_t axis, float angle)
{
   n->base = hinge(n->base, axis, angle);
   n->tip = hinge(n->tip, axis, angle);
   n->pitch += angle;
}

// Animate just the sampled copy. Morph tracks and the next shot stay independent.
static void open_breech(wk_pose_t *p, float a)
{
   const wk_node_t *body = wk_socket(p, "body");
   if (!body)
      return;
   fw_vec3_t pin = fw_add(body->tip, fw_vec3(0, -.053f, .092f));
   for (unsigned i = 0; i < p->count; i++)
   {
      wk_node_t *n = p->nodes + i;
      if (n->base.z < body->tip.z - .002f || n == body)
         continue;
      pivot(n, pin, a);
   }
}

static void panel(Station *s, fw_game_t *g, const wk_result_t *result, float progress)
{
   if (fw_game_paused(g))
      return;
   Loadout *k = &s->arsenal.kit;
   Weapon *w = &k->weapons[k->slot];
   fw_ui_canvas_t *ui = &s->shift.relay.hud;
   float x = ui->width - 278, y = ui->height - 72;
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){x - 1, y - 1, 258, 52}, 5, 0x241f32ff);
   char text[100];
   snprintf(text, sizeof text, "%u   %s   /   %s", 1 + k->slot, weapon_names[k->slot], wk_form(result));
   for (char *c = text; *c; c++)
      if (*c == '_')
         *c = ' ';
   fw_ui_text(ui, x + 12, y + 4, FW_UI_HEADING, 15, 0, 0xffedcfff, text);
   char ammo[30] = "Blade";
   if (k->reload_ticks)
      snprintf(ammo, sizeof ammo, "Loading");
   else if (k->slot != MELEE)
      snprintf(ammo, sizeof ammo, "%u / %u", w->ammo, weapon_capacity(&w->gun));
   snprintf(
       text,
       sizeof text,
       "%s    T  %s %u    Y  +1 (%u)",
       ammo,
       wk_axis(w->gun.recipe, k->axis),
       w->gun.levels.rank[k->axis],
       s->shift.tickets);
   fw_ui_text(ui, x + 12, y + 26, FW_UI_BODY, 14, 0, 0xffca87ff, text);
   if (k->reload_ticks)
      fw_ui_rect(ui, (fw_ui_rect_t){x, y + 47, 256 * progress, 3}, 0x73ffe1ff);
}

// The elbow is the intersection of a shoulder sphere and a wrist sphere.
// Keep the bend towards the outside of the body even as a hand crosses the chest.
static fw_part_pose_t sleeve(const fw_view_t *v, fw_vec3_t start, fw_vec3_t end, float scale)
{
   fw_vec3_t z = unit(fw_sub(start, end));
   fw_vec3_t ref = fabsf(fw_dot(z, v->right)) > .999f ? v->up : v->right;
   fw_vec3_t x = unit(fw_sub(ref, fw_scale(z, fw_dot(ref, z))));
   return (fw_part_pose_t){
       .origin = start,
       .x = fw_scale(x, .81f * scale),
       .y = fw_scale(cross(z, x), .81f * scale),
       .z = fw_scale(z, scale)};
}

static void arm(
    const Arsenal *a,
    fw_part_batch_t *b,
    unsigned *n,
    fw_part_pose_t *poses,
    const fw_view_t *v,
    fw_part_pose_t hand,
    float side)
{
   fw_vec3_t wrist = fw_part_point(hand, side > 0 ? fw_vec3(.037f, -.045f, .099f) : fw_vec3(-.042f, -.065f, .101f));
   fw_vec3_t shoulder = point(v, v->camera.eye, fw_vec3(side * .188f, -.214f, .041f));
   fw_vec3_t axis = fw_sub(wrist, shoulder);
   float d = sqrtf(fw_dot(axis, axis));
   axis = unit(axis);
   fw_vec3_t pole = point(v, fw_vec3(0, 0, 0), fw_vec3(side * .48f, -1, -.27f));
   pole = unit(fw_sub(pole, fw_scale(axis, fw_dot(axis, pole))));
   const float upper = .339f, fore = .305f;
   // Let the shoulder follow the reach just before full extension.
   d = fminf(upper + fore - .012f, fmaxf(d, .067f));
   float along = (fore * fore - upper * upper + d * d) / (2 * d);
   fw_vec3_t elbow = fw_add(fw_sub(wrist, fw_scale(axis, along)), fw_scale(pole, sqrtf(fore * fore - along * along)));
   add(b, n, a->hands[side > 0 ? GRIP : CRADLE], poses, hand);
   add(b, n, a->hands[SLEEVE], poses, sleeve(v, wrist, elbow, .90f));
   add(b, n, a->hands[UPPER], poses, sleeve(v, elbow, shoulder, 1));
}

static float sample(Spring s, float t)
{
   return s.previous + (s.x - s.previous) * t;
}
static float beat(float t, float start, float peak, float end)
{
   return ease(start, peak, t) - ease(peak, end, t);
}
typedef struct
{
   fw_view_t basis;
   fw_vec3_t origin;
   float size;
} Carry;

static fw_vec3_t locate(const Carry *c, fw_vec3_t p)
{
   return point(&c->basis, c->origin, fw_scale(p, c->size));
}

// One root for the weapon and both wrists. The reticle and simulation camera
// stay on target. Each action has an anticipation, contact and recovery.
static Carry carry(
    const Loadout *k,
    const fw_view_t *v,
    uint64_t tick,
    float alpha,
    Slot slot,
    const char *action,
    float t,
    float reload,
    Feed feed,
    float lower)
{
   const Handling *h = &k->motion;
   float phase = h->previous_step + (h->step - h->previous_step) * alpha;
   float walk = sample(h->walk, alpha), side = sample(h->side, alpha), pan = sample(h->pan, alpha),
         look = sample(h->look, alpha);
   float stride = walk * sinf(phase), weight = walk * cosf(2 * phase - .31f);
   float air = sample(h->air, alpha), land = sample(h->bounce, alpha);
   float breath = sinf((tick % 36000 + alpha) * .025f);
   float kick = sample(h->rise, alpha);
   float x = .147f + .014f * stride - .015f * side + .20f * pan;
   float y = -.122f + .0019f * breath - .006f * weight - .016f * walk - .012f * air + land + .11f * kick + .15f * look;
   float z = .406f - sample(h->rear, alpha) + .005f * walk * sinf(2 * phase) - .012f * walk;
   float yaw = -.174f + pan + .023f * walk * sinf(phase - .49f);
   float pitch = .034f + kick + look + .042f * air + .96f * land - .034f * walk - .015f * walk * cosf(2 * phase - .85f);
   float roll = .036f * stride + sample(h->twist, alpha) + .063f * side - .43f * pan;
   if (slot == MELEE)
   {
      bool thrust = !strcmp(action, "thrust"), chop = !strcmp(action, "chop"), sweep = !strcmp(action, "sweep");
      float wind = beat(t, 0, .23f, .43f), cut = beat(t, .22f, .54f, .96f), extend = beat(t, .24f, .41f, .72f);
      float exit = beat(t, .52f, .75f, 1);
      x += .053f * wind - (thrust ? .078f : chop ? .115f : .256f) * cut;
      y += chop ? .117f * wind - .085f * cut : .044f * wind - .046f * exit;
      z += .145f * extend - .068f * wind - .045f * exit;
      yaw += -.29f + .51f * wind - (thrust ? -.32f : chop ? .14f : .87f) * cut;
      pitch += .57f + (chop ? .91f : .41f) * wind - (sweep ? .35f : .79f) * cut - .18f * extend;
      roll += .26f - .43f * wind + (sweep ? .96f : .47f) * cut;
   }
   else if (slot == THROWABLE)
   {
      float wind = beat(t, .02f, .24f, .4f), reach = beat(t, .24f, .445f, .74f);
      float follow = beat(t, .39f, .559f, .77f);
      float fetch =
          fmaxf(ease(.48f, .70f, t) - ease(.78f, .99f, t), ease(.06f, .36f, reload) - ease(.55f, .92f, reload));
      x += .083f * wind - .099f * reach + .049f * fetch - .103f * follow;
      y += .115f * wind + .092f * reach - .235f * fetch - .061f * follow;
      z += -.105f * wind + .182f * reach - .052f * fetch;
      pitch += .67f + .60f * wind - .63f * reach - .3f * fetch;
      yaw += .31f * wind - .13f * reach;
      roll += .16f + .23f * wind - .52f * reach - .62f * follow;
   }
   else
   {
      float lift = ease(.01f, .25f, reload) - ease(.74f, .975f, reload);
      float rollIn = ease(.065f, .305f, reload) - ease(.70f, .94f, reload);
      float seat = beat(reload, .605f, .682f, .755f), shut = beat(reload, .748f, .813f, .92f);
      float settle = beat(reload, .218f, .465f, .69f);
      x -= .046f * lift + .009f * seat - .014f * settle;
      y += .039f * lift + .009f * seat - .012f * shut - .013f * settle;
      z -= .044f * lift - .011f * shut;
      yaw -= (feed == BREAK ? .62f : .32f) * lift - .052f * settle;
      roll += (feed == BREAK ? -.35f : feed == CYLINDER ? -.29f : -.83f) * rollIn + .071f * settle;
      pitch += (feed == BREAK ? .20f : .29f) * lift + .04f * seat - .052f * shut - .026f * beat(reload, .9f, .968f, 1);
      if (!strcmp(action, "pump") || !strcmp(action, "lever_cycle"))
      {
         float pull = beat(t, .22f, .5f, .78f);
         z -= .023f * pull;
         pitch -= .057f * pull - .021f * beat(t, .66f, .8f, 1);
         roll -= .088f * pull;
      }
   }
   x += .06f * lower;
   y -= (slot >= MELEE ? .31f : .187f) * lower;
   z -= .039f * lower;
   pitch -= (slot == MELEE ? 1.13f : .48f) * lower;
   roll -= .25f * lower;
   fw_view_t basis = *v;
   basis.forward = blend(v->forward, v->right, yaw);
   basis.right = blend(v->right, v->forward, -yaw);
   tilt(&basis, pitch, roll);
   return (Carry){basis, point(v, v->camera.eye, fw_vec3(x, y, z)), slot == MELEE ? .61f : .72f};
}

// Align the contact pose to the integer tick used by combat, even with Quick Cycle.
static float cycle_at(const wk_state_t *w, float age)
{
   float length = w->action_ticks;
   if (age >= length || length < 1)
      return 1;
   float impact = fmaxf(1, floorf(.4f * length));
   return age < impact ? .4f * age / impact : .4f + .6f * (age - impact) / (length - impact);
}

fw_vec3_t release_point(const Loadout *k, fw_view_t *basis, uint64_t tick)
{
   Carry c = carry(k, basis, tick, 1, THROWABLE, "throw", .4f, 0, POUCH, 0);
   *basis = c.basis;
   return c.origin;
}

static const wk_node_t *visible(const wk_pose_t *p, const char *name)
{
   const wk_node_t *n = wk_socket(p, name);
   return n && n->visibility > .42f ? n : NULL;
}
Feed weapon_feed(Slot slot, const wk_pose_t *p, const char *action, const wk_node_t **magazine)
{
   const wk_node_t *mag = visible(p, "magazine");
   if (!mag)
      mag = visible(p, "boxmag");
   if (!mag)
      mag = visible(p, "drum");
   if (magazine)
      *magazine = mag;
   return slot == MELEE                   ? NONE
          : slot == THROWABLE             ? POUCH
          : !strcmp(action, "break_open") ? BREAK
          : mag                           ? BOX
          : visible(p, "cylinder")        ? CYLINDER
                                          : TUBE;
}

// Offset only the presented joints. The kit still supplies all upgrade morphs.
static fw_vec3_t cycle_parts(wk_pose_t *p, const char *action, float stroke, float age, float t, Feed feed, float r)
{
   fw_vec3_t carrier = {0};
   bool lever = !strcmp(action, "lever_cycle"), pump = !strcmp(action, "pump");
   float rack = (pump || lever ? stroke : beat(age, 0, 1.75f, 6)) + beat(r, .72f, .79f, .87f);
   slide(p, "bolt", fw_vec3(0, 0, -.069f * rack));
   slide(p, "slide_shell", fw_vec3(0, 0, -.046f * rack));
   const wk_node_t *hammer = wk_socket(p, "hammer");
   if (hammer)
      pivot(p->nodes + (hammer - p->nodes), hammer->base, -.57f * beat(age, 0, 1.08f, 5));
   if (wk_socket(p, "magazine"))
   {
      // The pistol slide and its sight ride on the frame. Keep the grip,
      // barrel and magazine in place as the slide runs backwards.
      fw_vec3_t recoil = fw_vec3(0, 0, -.029f * rack);
      slide(p, "body", recoil);
      slide(p, "optic", recoil);
   }
   if (pump)
   {
      fw_vec3_t d = fw_vec3(0, 0, -.082f * stroke);
      if (wk_socket(p, "pump"))
         slide(p, "pump", d);
      else
      {
         slide(p, "fore", d);
         for (int i = 0; i < 5; i++)
         {
            char name[] = "ribs_0";
            name[5] += i;
            slide(p, name, d);
         }
      }
   }
   if (lever)
   {
      const wk_node_t *bar = wk_socket(p, "lever"), *loop = wk_socket(p, "loop");
      if (bar && loop)
      {
         pivot(p->nodes + (loop - p->nodes), bar->base, 1.05f * stroke);
         pivot(p->nodes + (bar - p->nodes), bar->base, 1.05f * stroke);
      }
   }
   if (feed == CYLINDER)
   {
      float out = ease(.055f, .19f, r) - ease(.747f, .83f, r);
      const wk_node_t *rotor = wk_socket(p, "cylinder");
      fw_vec3_t d = fw_vec3(-(.058f + .52f * rotor->size.x) * out, .012f * out, 0);
      slide(p, "cylinder", d);
      slide(p, "lever", fw_vec3(0, 0, -.034f * beat(t, .08f, .46f, .88f)));
      const wk_node_t *first = wk_socket(p, "chamber_0");
      if (first)
      {
         // Move the complete cartridge ring with the loader. Pull clear
         // of its axle before the hand moves back down towards the belt.
         float draw = ease(.196f, .31f, r) - ease(.57f, .674f, r);
         float dip = ease(.282f, .435f, r) - ease(.438f, .584f, r);
         carrier = fw_vec3(-.061f * dip, -.602f * dip, -.14f * draw + .21f * dip);
         unsigned count = 0;
         unsigned start = first - p->nodes, end = start + 12;
         if (end > p->count)
            end = p->count;
         for (unsigned i = start; i < end; i++)
            if (p->nodes[i].visibility > .5f)
               ++count;
         float angle = 6.283185f * ease(.12f, .69f, t) / fmaxf(1, count);
         for (unsigned i = start; i < end; i++)
         {
            wk_node_t *n = p->nodes + i;
            fw_vec3_t a = fw_sub(fw_add(n->base, d), rotor->base);
            fw_vec3_t move = fw_add(
                fw_add(carrier, d),
                fw_vec3(a.x * (cosf(angle) - 1) - a.y * sinf(angle), a.y * (cosf(angle) - 1) + a.x * sinf(angle), 0));
            n->base = fw_add(n->base, move);
            n->tip = fw_add(n->tip, move);
         }
      }
   }
   if (feed == BREAK)
      open_breech(p, -.61f * (ease(.07f, .245f, r) - ease(.71f, .817f, r)));
   if (feed == BOX)
   {
      float pull = ease(.18f, .435f, r) - ease(.456f, .67f, r);
      float arc = beat(r, .246f, .45f, .588f);
      fw_vec3_t d = fw_vec3(.084f * arc, -.423f * pull, .029f * pull - .051f * arc);
      slide(p, "boxmag", d);
      slide(p, "magazine", d);
      slide(p, "foot", d);
      slide(p, "drum", d);
   }
   return carrier;
}

static fw_vec3_t cradle(const wk_pose_t *p, float *angle)
{
   fw_vec3_t hold = fw_vec3(-.014f, -.066f, .093f);
   const wk_node_t *barrel = wk_socket(p, "barrel");
   if (barrel)
      hold = fw_lerp(hold, fw_vec3(0, -.031f, .265f), ease(.17f, .49f, barrel->size.z));
   const char *names[] = {"fore", "pump", "shroud"};
   for (unsigned i = 0; i < 3; i++)
   {
      const wk_node_t *n = wk_socket(p, names[i]);
      if (!n)
         continue;
      fw_vec3_t target = middle(n, .48f);
      if (i == 2)
         target.y -= .036f;
      hold = fw_lerp(hold, target, n->visibility);
      *angle += (n->pitch - *angle) * n->visibility;
   }
   return hold;
}

static void support(
    const Arsenal *a,
    fw_part_batch_t *b,
    unsigned *n,
    fw_part_pose_t *poses,
    const fw_view_t *v,
    const Carry *c,
    const wk_pose_t *p,
    Feed feed,
    const wk_node_t *mag,
    fw_vec3_t carrier,
    float t,
    float r)
{
   float angle = 0, open = 0, pinch = 0, turn = 0, counter = 0;
   fw_vec3_t hold = cradle(p, &angle);
   if (feed == NONE)
   {
      const wk_node_t *haft = wk_socket(p, "haft");
      float reach = ease(.31f, .49f, haft->size.z);
      if (reach <= 0)
         return;
      // Slide along the pole during a thrust instead of reaching past
      // both arm lengths on the high-reach variants.
      float span = fminf(haft->size.z * .48f, .39f);
      hold = middle(haft, span * (1 - .35f * beat(t, .22f, .43f, .70f)) / haft->size.z);
      hold.y -= .86f * (1 - reach);
      angle = haft->pitch;
      open = 1 - reach;
   }
   else if (feed == POUCH)
   {
      float leave = fmaxf(ease(.02f, .20f, t) - ease(.83f, 1, t), ease(.03f, .26f, r) - ease(.68f, .96f, r));
      hold = fw_vec3(-.045f - .22f * leave, -.038f - .38f * leave, .106f - .09f * leave);
      open = .72f * leave;
      counter = leave;
   }
   else if (feed == CYLINDER && wk_socket(p, "chamber_0"))
   {
      const wk_node_t *rotor = wk_socket(p, "cylinder");
      fw_vec3_t cap = fw_add(rotor->base, carrier);
      fw_part_pose_t loader = glove(&c->basis, locate(c, cap), c->size, 0);
      float radius = rotor->size.x / .118f;
      loader.x = fw_scale(loader.x, radius);
      loader.y = fw_scale(loader.y, radius);
      add(b, n, a->hands[CARRIER], poses, loader);
      float grasp = ease(.002f, .19f, r) - ease(.688f, .945f, r);
      open = beat(r, 0, .086f, .193f) + beat(r, .664f, .753f, .942f);
      pinch = (1 - open) * grasp;
      hold = fw_lerp(hold, fw_add(cap, fw_vec3(-.007f, -.009f, -.062f)), grasp);
      hold.x -= .11f * open;
      hold.y -= .076f * open;
      hold.z -= .069f * open;
      turn = .58f * grasp;
      angle = .16f * grasp;
   }
   else if (feed == BOX)
   {
      float take = ease(.018f, .178f, r) - ease(.696f, .905f, r);
      fw_vec3_t grip = middle(mag, .77f);
      grip.y -= .009f;
      hold = fw_lerp(hold, grip, take);
      open = beat(r, 0, .096f, .185f) + beat(r, .67f, .76f, .933f);
      hold.x -= .104f * open;
      hold.y -= .061f * open;
      angle -= .14f * take;
   }
   else if (r > 0)
   {
      // Take the hand below the belt, bring the shell up behind its socket,
      // push it home along the bore, then uncurl before returning to the fore-end.
      bool twin = feed == BREAK && wk_socket(p, "upper");
      const wk_node_t *port = feed == CYLINDER ? wk_socket(p, "cylinder")
                              : twin           ? wk_socket(p, "upper")
                                               : wk_socket(p, "barrel");
      fw_vec3_t mouth = feed == TUBE ? fw_vec3(-.014f, -.057f, .132f) : port->base;
      float slope = feed == BREAK ? port->pitch : feed == TUBE ? .24f : 0;
      float lift = ease(.006f, .264f, r) - ease(.278f, .535f, r);
      float reach = ease(.12f, .33f, r) - ease(.685f, .963f, r);
      float push = ease(.514f, .67f, r);
      float away = beat(r, .677f, .76f, .929f);
      open = beat(r, .005f, .085f, .248f) + away;
      pinch = (ease(.218f, .331f, r) - ease(.647f, .756f, r)) * (1 - open);
      if (twin)
         mouth.x = 0;
      fw_vec3_t hand = hinge(fw_vec3(0, -.014f, -.124f + .112f * push), fw_vec3(0, 0, 0), slope);
      hold = fw_lerp(hold, fw_add(mouth, hand), reach);
      // Keep the pocket fixed on the player while the weapon rolls.
      fw_vec3_t pocket = fw_sub(point(v, v->camera.eye, fw_vec3(-.125f, -.368f, .405f)), c->origin);
      fw_vec3_t local =
          fw_vec3(fw_dot(pocket, c->basis.right), fw_dot(pocket, c->basis.up), fw_dot(pocket, c->basis.forward));
      hold = fw_lerp(hold, fw_scale(local, 1 / c->size), lift);
      hold.y -= .108f * away;
      hold.x -= .093f * open + .086f * beat(r, .295f, .422f, .546f);
      angle += (slope + .51f - angle) * reach - .21f * away;
      turn = .70f * reach;
      if (r > .27f && r < .67f)
      {
         for (int i = 0; i < (twin ? 2 : 1); i++)
         {
            fw_vec3_t shell =
                fw_add(hold, hinge(fw_vec3(twin ? (i ? .034f : -.034f) : 0, .014f, .013f), fw_vec3(0, 0, 0), slope));
            add(b, n, a->hands[LOAD], poses, glove(&c->basis, locate(c, shell), c->size, slope));
         }
      }
   }
   fw_view_t leftBasis = c->basis;
   pan_hand(&leftBasis, turn);
   fw_part_pose_t left = glove(&leftBasis, locate(c, hold), c->size, angle);
   if (counter > 0)
   {
      // The off hand balances the throw from the chest. Once free of
      // the grenade it no longer mirrors the throwing arm's entire arc.
      fw_vec3_t brace =
          fw_vec3(-.199f - .04f * beat(t, .17f, .43f, .72f), -.182f - .16f * beat(t, .31f, .67f, .915f), .481f);
      left.origin = fw_lerp(left.origin, point(v, v->camera.eye, brace), counter);
   }
   left.weights[a->release] = open;
   left.weights[a->pinch] = pinch;
   arm(a, b, n, poses, v, left, -1);
}

void arsenal_overlay(fw_game_t *g, const fw_view_t *v, fw_frame_overlay_t *out)
{
   Station *s = g->state;
   Arsenal *a = &s->arsenal;
   Loadout *k = &a->kit;
   uint64_t tick = s->shift.relay.encounter->run.time.game_ticks;
   float alpha = fw_game_alpha(g);
   float draw = k->draw ? (float)((int64_t)tick - (int64_t)k->draw) + alpha : 20;
   bool outgoing = draw < 5.5f;
   float lower = outgoing ? ease(0, 6.5f, draw) : 1 - ease(4.25f, 13, draw) - .039f * beat(draw, 11.5f, 13.3f, 17);
   Slot slot = outgoing ? k->stowed : k->slot;
   wk_state_t w = k->weapons[slot].gun;
   // At alpha == 1 the renderer shows the latest completed physics tick.
   // Keep contact and release on that tick, including fixed-frame captures.
   float age = w.action_ticks && tick >= w.action_start ? fmaxf(0, (float)(tick - w.action_start) + alpha - 1) : 1000;
   float t = cycle_at(&w, age);
   bool released = slot == THROWABLE && w.action_ticks && tick >= w.action_start + w.action_ticks * 2 / 5;
   if (released)
      t = fmaxf(t, .4f);
   float r = outgoing ? k->stowed_reload : k->reload_ticks ? (tick - k->reload + alpha) / k->reload_ticks : 0;
   wk_pose_t p;
   wk_result_t result;
   // Shape and mechanism share a skeleton, but there must only be one recoil.
   w.action_ticks = 0;
   if (!wk_sample(&w, tick, alpha, &p) || !wk_resolve(&w, &result))
      return;
   const char *action = wk_action(&result);
   const wk_node_t *mag = NULL;
   Feed feed = weapon_feed(slot, &p, action, &mag);
   float stroke = ease(.19f, .452f, t) - ease(.527f, .792f, t);
   fw_vec3_t carrier = cycle_parts(&p, action, stroke, age, t, feed, r);
   Carry c = carry(k, v, tick, alpha, slot, action, t, r, feed, lower);
   fw_parts_t weapon = {0};
   if (!released || t >= .74f)
      wk_meshes(&p, &a->art[slot], &c.basis, c.origin, c.size, g->frame, &weapon);
   enum
   {
      EXTRAS = 2 * 3 + 2 + 1
   };  // two arms, two shells and flash
   fw_part_batch_t *b = fw_alloc_push_struct_array(g->frame, fw_part_batch_t, weapon.count + EXTRAS);
   fw_part_pose_t *poses = fw_alloc_push_struct_array(g->frame, fw_part_pose_t, EXTRAS);
   unsigned n = 0;
   const wk_node_t *handle = wk_socket(&p, "handle");
   fw_vec3_t grip = handle          ? middle(handle, .38f)
                    : slot == MELEE ? fw_vec3(0, 0, .058f)
                                    : middle(wk_socket(&p, "core"), .47f);
   float angle = handle ? handle->pitch + 1.86f : slot == MELEE ? -1.55f : -.48f + .58f * beat(t, .342f, .5f, .724f);
   float lever = !strcmp(action, "lever_cycle") ? stroke : 0;
   grip.y -= .057f * lever;
   grip.z += .044f * lever;
   fw_view_t wrist = c.basis;
   tilt(&wrist, angle + .35f * lever, 0);
   pan_hand(&wrist, slot == MELEE ? -1.3f : slot == THROWABLE ? -.57f : -.18f);
   fw_part_pose_t right = glove(&wrist, locate(&c, grip), c.size, 0);
   float release = slot == THROWABLE ? ease(.326f, .43f, t) - ease(.67f, .783f, t) : .54f * lever;
   right.weights[a->open] = release;
   right.weights[a->fist] = slot >= MELEE ? 1 - release : 0;
   right.weights[a->pull] = slot < MELEE ? beat(age, -.75f, 1.52f, 7) * (1 - release) : 0;
   arm(a, b, &n, poses, v, right, 1);
   support(a, b, &n, poses, v, &c, &p, feed, mag, carrier, t, r);
   const wk_node_t *muzzle = wk_socket(&p, "muzzle");
   if (muzzle && age < 3)
   {
      float flash = c.size * (1 - ease(0, 3, age));
      if (flash > .002f)
         add(b, &n, a->hands[FLASH], poses, glove(&c.basis, locate(&c, muzzle->tip), flash, muzzle->pitch));
   }
   if (weapon.count)
      memcpy(b + n, weapon.batches, weapon.count * sizeof(*b));
   out->parts = (fw_parts_t){b, n + weapon.count};
   out->boxes = NULL;
   out->box_count = 0;
   if (outgoing)
      wk_resolve(&k->weapons[k->slot].gun, &result);
   panel(s, g, &result, outgoing ? 0 : r);
}
void arsenal_world(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Station *s = ctx->state;
   const Charge *c = &s->arsenal.kit.charge;
   if (!c->active)
      return;
   uint64_t tick = s->shift.relay.encounter->run.time.game_ticks;
   wk_pose_t p;
   fw_parts_t parts;
   fw_view_t basis = c->launch;
   float fraction = tick > c->born && !c->detonate ? ctx->alpha - 1 : 0;
   fw_vec3_t position = fw_add(c->position, fw_scale(c->velocity, fraction * FW_TICK_DT));
   tilt(&basis, (tick - c->born + fraction) * .2f, 0);
   float size = c->detonate ? 1.6f + 2.8f * sinf(((tick - c->detonate) % 6 + ctx->alpha) * .52f) : 1;
   if (!wk_sample(&c->model, tick, ctx->alpha, &p) ||
       !wk_meshes(&p, &s->arsenal.art[THROWABLE], &basis, position, size * .72f, ctx->frame, &parts))
      return;
   unsigned n = scene->parts.count;
   fw_part_batch_t *all = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, n + parts.count);
   if (n)
      memcpy(all, scene->parts.batches, n * sizeof(*all));
   memcpy(all + n, parts.batches, parts.count * sizeof(*all));
   scene->parts = (fw_parts_t){all, n + parts.count};
}
