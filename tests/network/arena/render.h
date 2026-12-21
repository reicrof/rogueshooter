#pragma once
#include "session.h"
#include "media.h"
#include <cstdarg>
#include <thread>

namespace relay
{
using Color = unsigned;
constexpr Color ink = 0x102532, steel = 0x354c55, white = 0xfff5d8, ice = 0x69fff1, orange = 0xff6037,
                gold = 0xffcc56, sand = 0xc7b898, slate = 0x627981;
inline void tint(Color c, float v = 1, float a = 1)
{
   glColor4f(((c >> 16) & 255) * v / 255, ((c >> 8) & 255) * v / 255, (c & 255) * v / 255, a);
}
inline void rect(float x, float y, float w, float h, Color c, float alpha = 1)
{
   tint(c, 1, alpha);
   glBegin(GL_QUADS);
   glVertex2f(x, y);
   glVertex2f(x + w, y);
   glVertex2f(x + w, y + h);
   glVertex2f(x, y + h);
   glEnd();
}
// A compact 5x7 stencil alphabet. Rows are stored from the top.
inline const uint8_t *glyph(char c)
{
   static constexpr uint8_t g[][7] = {
       {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {15, 16, 16, 16, 16, 16, 15},
       {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
       {15, 16, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
       {7, 2, 2, 2, 2, 18, 12},      {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
       {17, 27, 21, 21, 17, 17, 17}, {17, 25, 25, 21, 19, 19, 17}, {14, 17, 17, 17, 17, 17, 14},
       {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
       {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
       {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
       {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14},
       {4, 12, 4, 4, 4, 4, 14},      {30, 1, 1, 14, 16, 16, 31},   {30, 1, 1, 14, 1, 1, 30},
       {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
       {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
       {0, 0, 0, 0, 0, 6, 6},        {1, 2, 2, 4, 8, 8, 16},       {0, 0, 0, 31, 0, 0, 0},
       {0, 4, 4, 31, 4, 4, 0},       {0, 0, 0, 0, 0, 0, 0}};
   return g[c >= 'A' && c <= 'Z'   ? c - 'A'
            : c >= '0' && c <= '9' ? 26 + c - '0'
            : c == '.'             ? 36
            : c == '/'             ? 37
            : c == '-'             ? 38
            : c == '+'             ? 39
                                   : 40];
}
inline void label(float x, float y, float scale, Color c, const char *fmt, ...)
{
   char buf[144];
   va_list args;
   va_start(args, fmt);
   vsnprintf(buf, sizeof buf, fmt, args);
   va_end(args);
   if (x < 0)
      x = -x - (strlen(buf) * 6 - 1) * scale * .5f;
   tint(c);
   glBegin(GL_QUADS);
   for (char *s = buf; *s; s++, x += scale * 6)
   {
      const auto *g = glyph(*s);
      for (int j = 0; j < 7; j++)
         for (int i = 0; i < 5; i++)
            if (g[j] & (16 >> i))
            {
               float a = x + i * scale, b = y + j * scale;
               glVertex2f(a, b);
               glVertex2f(a + scale, b);
               glVertex2f(a + scale, b + scale);
               glVertex2f(a, b + scale);
            }
   }
   glEnd();
}
inline void box(float x, float y, float z, float w, float h, float d, Color c, float shade = 1)
{
   float l = x - w * .5f, r = x + w * .5f, b = y - h * .5f, t = y + h * .5f, n = z + d * .5f, f = z - d * .5f;
   glBegin(GL_QUADS);
   tint(c, shade);
   glVertex3f(l, t, n);
   glVertex3f(r, t, n);
   glVertex3f(r, t, f);
   glVertex3f(l, t, f);
   tint(c, .81f * shade);
   glVertex3f(l, b, n);
   glVertex3f(r, b, n);
   glVertex3f(r, t, n);
   glVertex3f(l, t, n);
   tint(c, .69f * shade);
   glVertex3f(l, b, f);
   glVertex3f(r, b, f);
   glVertex3f(r, t, f);
   glVertex3f(l, t, f);
   tint(c, .57f * shade);
   glVertex3f(l, b, n);
   glVertex3f(l, b, f);
   glVertex3f(l, t, f);
   glVertex3f(l, t, n);
   tint(c, .73f * shade);
   glVertex3f(r, b, n);
   glVertex3f(r, b, f);
   glVertex3f(r, t, f);
   glVertex3f(r, t, n);
   tint(c, .4f * shade);
   glVertex3f(l, b, n);
   glVertex3f(r, b, n);
   glVertex3f(r, b, f);
   glVertex3f(l, b, f);
   glEnd();
}
inline void shadow(float x, float z, float w, float d, float amount)
{
   tint(ink, 1, amount);
   glBegin(GL_QUADS);
   glVertex3f(x - w, .012f, z - d);
   glVertex3f(x + w, .012f, z - d);
   glVertex3f(x + w, .012f, z + d);
   glVertex3f(x - w, .012f, z + d);
   glEnd();
}
inline void yard()
{
   fw_random_stream_t rng = fw_rng_stream(149, 1);
   auto rand = [&]() { return fw_rng_unit(&rng); };
   // Sealed tiled apron. Painted boundaries and drainage channels.
   box(0, -.15f, 0, 45, .20f, 45, slate);
   for (int x = -21; x < 22; x += 2)
      for (int z = -21; z < 22; z += 2)
      {
         bool path = abs(x) < 3 || abs(z) < 3;
         box(x, -.05f, z, 1.984f, .1f, 1.984f, path ? 0xd1c4a9 : 0xa6adb0, .92f + rand() * .08f);
      }
   for (int k = 0; k < 4; k++)
   {
      glPushMatrix();
      glRotatef(k * 90, 0, 1, 0);
      Color zone = k == 0 ? 0xf16a3d : k == 2 ? 0x009caa : 0xe9b14f;
      box(0, .003f, -19.7f, 39, .004f, .1f, white);
      for (int i = -18; i < 19; i += 2)
         box(i, .004f, -19.2f, .45f, .004f, .11f, white);
      box(0, .003f, -2.15f, 38, .004f, .08f, 0xffb029);
      for (int i = 0; i < 3; i++)
      {
         box(0, .005f, -14 - i * .57f, 3 - i * .5f, .006f, .24f, white);
         box(-18, .01f, -9 + i * .22f, 2.8f, .01f, .08f, steel);
      }
      // Distant refinery stacks, aerials, elevated pipe bridges.
      for (int i = 0; i < 15; i++)
      {
         float x = -60 + i * 8, y = 6 + rand() * 18, z = -43 - rand() * 33;
         box(x, y * .5f, z, 7, y, 9, 0x96b8be);
         box(x, y + .6f, z, 5, 1.2f, 6, slate);
         box(x, y + 3, z, .11f, 6, .11f, steel);
      }
      for (int s : {-1, 1})
      {
         box(s * 15, 6, -30, 7, 12, 6, 0xe0d8c0);
         for (int j = 0; j < 5; j++)
            box(s * 15, 8 + .7f * j, -26.9f, 6, .42f, .2f, steel);
         box(s * 15, 13, -30, 7.4f, 2, 6.4f, zone);
         box(s * 15, 14.25f, -30, 8, .5f, 7, ink);
         box(s * 15, 16, -30, 1.5f, 4, 1.5f, steel);
         box(s * 15, 17.8f, -30, 1.7f, .28f, 1.7f, orange);
      }
      box(0, 9, -33, 34, .4f, 2, steel);
      box(0, 9.75f, -33, 34, .75f, .75f, zone);
      box(0, 2.8f, -22.6f, 45, 5.6f, 1.2f, 0xcfc9b6);
      box(0, 1, -22, 44, 2, .09f, steel);
      box(0, 2.16f, -22, 44, .26f, .12f, zone);
      box(0, 5.65f, -22, 45, .4f, .7f, ink);
      box(0, 5.98f, -22, 45, .2f, .67f, zone);
      for (int i = -20; i <= 20; i += 5)
      {
         box(i, 2.9f, -21.9f, .38f, 5.8f, .35f, slate);
         box(i, 3.65f, -21.67f, .17f, 1.7f, .16f, white, 1.35f);
         if (abs(i) > 5)
            for (int j = 0; j < 3; j++)
               box(i + (i > 0 ? -2 : 2), 3.1f + j * .34f, -21.91f, 2.3f, .16f, .22f, slate);
      }
      box(0, 3, -22, 8, 6, .76f, ink);
      for (int j = 0; j < 11; j++)
         box(0, .25f + j * .36f, -21.55f, 6, .325f, .12f, slate);
      box(0, 4.98f, -21.42f, 8.2f, 1.8f, .5f, zone);
      box(0, 4, -21.27f, 5, .13f, .25f, white, 1.5f);
      glPushMatrix();
      glTranslatef(0, 5.53f, -21.15f);
      glScalef(.15f, -.15f, 1);
      label(-.01f, 0, 1, ink, "BAY 0%d", k + 1);
      glPopMatrix();
      shadow(0, -21, 22, 1, .18f);
      glPopMatrix();
   }
   for (Box b : cover)
   {
      float x = b.x, z = b.z, h = b.h, w = b.w * 2, d = b.d * 2;
      Color zone = x < 0 ? 0xf69640 : 0x16b4bd;
      shadow(x - .48f, z + .35f, b.w + .6f, b.d + .5f, .2f);
      shadow(x, z, b.w + .19f, b.d + .19f, .16f);
      box(x, h * .5f, z, w, h, d, steel);
      box(x, h * .54f, z, w + .03f, h * .72f, d + .03f, 0xeee5cb);
      box(x, h * .66f, z, w + .06f, h * .24f, d + .06f, zone);
      box(x, h - .08f, z, w + .14f, .2f, d + .14f, ink);
      box(x, h + .04f, z, w, .06f, d, slate);
      for (int s : {-1, 1})
      {
         for (int t : {-1, 1})
         {
            box(x + s * (b.w - .12f), h * .48f, z + t * (b.d - .12f), .35f, h * .96f, .35f, steel);
            box(x + s * (b.w - .12f), h * .78f, z + t * (b.d - .12f), .36f, .28f, .36f, white);
         }
         for (int j = -1; j <= 1; j++)
         {
            box(x + j * .21f, h * .35f, z + s * (b.d + .03f), .1f, .37f, .04f, ink);
            box(x + s * (b.w + .03f), h * .35f, z + j * .21f, .04f, .37f, .1f, ink);
         }
      }
   }
}
inline bool recent(uint32_t now, uint32_t then, uint32_t ticks)
{
   return then && now - then < ticks;
}
// Local XY plane facing outwards. Four sides, then the bottom and top.
inline void cubeFace(int face)
{
   if (face < 4)
      glRotatef(90 * face, 0, 1, 0);
   else
      glRotatef(face == 4 ? 90 : -90, 1, 0, 0);
   glTranslatef(0, 0, 1);
   glNormal3f(0, 0, 1);
}
inline void freightCrate()
{
   for (int face = 0; face < 6; face++)
   {
      glPushMatrix();
      cubeFace(face);
      rect(-1, -1, 2, 2, ink);
      glTranslatef(0, 0, .008f);
      rect(-.88f, -.88f, 1.76f, 1.76f, 0xffb23d);
      // Four recessed panels leave an X brace. The latch marks the top edge.
      glTranslatef(0, 0, .008f);
      tint(0xb25624);
      for (int i = 0; i < 4; i++)
      {
         glBegin(GL_TRIANGLES);
         glVertex2f(-.57f, .72f);
         glVertex2f(0, .15f);
         glVertex2f(.57f, .72f);
         glEnd();
         glRotatef(90, 0, 0, 1);
      }
      rect(-.39f, .73f, .78f, .24f, ink);
      glTranslatef(0, 0, .008f);
      rect(-.27f, .79f, .54f, .12f, white);
      glPopMatrix();
   }
}
inline void stripedBall(Color shell)
{
   // The breaks in the equatorial stripe make spin about the pole visible too.
   constexpr int slices = 24, rows = 16;
   auto vertex = [](int i, int j)
   {
      float lon = 2 * PI * i / slices, lat = PI * (float(j) / rows - .5f);
      float x = cosf(lat) * cosf(lon), y = sinf(lat), z = cosf(lat) * sinf(lon);
      glNormal3f(x, y, z);
      glVertex3f(x, y, z);
   };
   glBegin(GL_QUADS);
   for (int j = 0; j < rows; ++j)
      for (int i = 0; i < slices; ++i)
      {
         int band = std::min(j, rows - 1 - j);
         Color c = band == 0 ? gold : band == 1 || band == 5 ? ink : shell;
         if (band >= 6)
            c = i % (slices / 2) < 2 ? ink : white;
         tint(c);
         vertex(i, j);
         vertex(i, j + 1);
         vertex(i + 1, j + 1);
         vertex(i + 1, j);
      }
   glEnd();
}
inline void propShadow(Vec3 p, float r)
{
   // Project onto the apron or the roof of a cover block. Clip at roof edges.
   Box plane{0, 0, WALL, WALL, 0};
   for (auto b : cover)
      if (p.y > b.h && fabsf(p.x - b.x) < b.w && fabsf(p.z - b.z) < b.d)
         plane = {b.x, b.z, b.w, b.d, b.h + .07f};
   float gap = std::max(0.f, p.y - plane.h - r);
   float size = 1.52f * r + .1f * gap, y = plane.h + .019f;
   glBegin(GL_TRIANGLE_FAN);
   tint(ink, 1, .68f / (1 + gap));
   glVertex3f(p.x, y, p.z);
   tint(ink, 1, 0);
   for (int j = 0; j <= 16; ++j)
   {
      float a = j * PI / 8;
      glVertex3f(clamp(p.x + size * cosf(a), plane.x - plane.w, plane.x + plane.w), y,
                 clamp(p.z + size * sinf(a), plane.z - plane.d, plane.z + plane.d));
   }
   glEnd();
}
inline void drawProps(const Props &props, GLuint crate, GLuint ball, GLuint droppedBall)
{
   glDepthMask(GL_FALSE);
   for (int i = 0; i < props.count(); ++i)
      if (props.present(i))
         propShadow(props.poses[i].pos, propExtent(i));
   glDepthMask(GL_TRUE);

   // Keep the light in world space as the bodies tumble.
   const GLfloat sun[] = {.45f, 1, .3f, 0}, sky[] = {.5f, .54f, .6f, 1}, light[] = {.64f, .61f, .55f, 1};
   glPushAttrib(GL_LIGHTING_BIT | GL_ENABLE_BIT);
   glEnable(GL_LIGHTING);
   glEnable(GL_LIGHT0);
   glEnable(GL_COLOR_MATERIAL);
   glEnable(GL_NORMALIZE);
   glLightfv(GL_LIGHT0, GL_POSITION, sun);
   glLightfv(GL_LIGHT0, GL_DIFFUSE, light);
   glLightModelfv(GL_LIGHT_MODEL_AMBIENT, sky);
   for (int i = 0; i < props.count(); ++i)
   {
      if (!props.present(i))
         continue;
      const Pose &p = props.poses[i];
      float r = propExtent(i);
      Vec3 x = rotate(p.rot, {r, 0, 0}), y = rotate(p.rot, {0, r, 0}), z = rotate(p.rot, {0, 0, r});
      const GLfloat transform[] = {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0,
                                   p.pos.x, p.pos.y, p.pos.z, 1};
      glPushMatrix();
      glMultMatrixf(transform);
      glCallList(i < CRATES ? crate : i < INITIAL_PROPS ? ball : droppedBall);
      glPopMatrix();
   }
   glPopAttrib();
}
inline void dropTarget(bool flash)
{
   glPushMatrix();
   glTranslatef(DROP_CENTER.x, DROP_CENTER.y, DROP_CENTER.z);
   glScalef(DROP_HALF, DROP_HALF, DROP_HALF);
   box(0, 0, 0, 2, 2, 2, ink);
   for (int face = 0; face < 5; ++face)
   {
      glPushMatrix();
      cubeFace(face);
      glTranslatef(0, 0, .004f);
      rect(-.91f, -.91f, 1.82f, 1.82f, flash ? white : gold);
      glTranslatef(0, 0, .004f);
      rect(-.81f, -.81f, 1.62f, 1.62f, flash ? ice : orange);
      glTranslatef(0, face == 4 ? 0 : .13f, .004f);
      auto disc = [](float radius, Color c)
      {
         glTranslatef(0, 0, .004f);
         tint(c);
         glBegin(GL_TRIANGLE_FAN);
         glVertex2f(0, 0);
         for (int i = 0; i <= 24; ++i)
            glVertex2f(radius * cosf(i * PI / 12), radius * sinf(i * PI / 12));
         glEnd();
      };
      disc(.59f, ink);
      disc(.44f, white);
      disc(.28f, flash ? ice : orange);
      disc(.14f, flash ? white : ink);
      if (face != 4)
         for (int s : {-1, 1})
         {
            tint(ink);
            glBegin(GL_QUADS);
            glVertex2f(0, -.9f);
            glVertex2f(s * .44f, -.68f);
            glVertex2f(s * .44f, -.52f);
            glVertex2f(0, -.73f);
            glEnd();
         }
      glPopMatrix();
   }
   glPopMatrix();
}
inline void robot(const Actor &a, int id, unsigned tick, float walk, double poseTick)
{
   Color armor = id < 2 ? 0x00f6fc : 0xff492c;
   if (recent(tick, a.hurt, 5))
      armor = white;
   if (a.shield)
      armor = gold;
   float swing = .4f * walk * std::sin(poseTick * .26 + id);
   glPushMatrix();
   glTranslatef(a.pos.x, 0, a.pos.z);
   glRotatef(-a.yaw * 180 / PI, 0, 1, 0);
   shadow(0, 0, .48f, .41f, .36f);
   for (int s : {-1, 1})
   {
      box(.177f * s, .44f, s * swing * .4f, .22f, .76f, .26f, ink);
      box(.19f * s, .37f, s * swing * .7f, .225f, .32f, .29f, armor);
      box(.19f * s, .115f, s * swing * .7f - .05f, .27f, .21f, .39f, ink);
      box(.38f * s, 1.37f, .02f, .23f, .34f, .48f, armor);
      box(.38f * s, 1.16f, -.16f, .195f, .22f, .56f, ink);
   }
   box(0, .91f, 0, .56f, .36f, .4f, steel);
   box(0, 1.26f, 0, .61f, .52f, .43f, armor);
   box(0, 1.29f, .24f, .4f, .46f, .18f, ink);
   box(0, 1.33f, .35f, .29f, .09f, .05f, armor, 1.5f);
   box(0, 1.56f, 0, .28f, .21f, .27f, ink);
   box(0, 1.81f, 0, .54f, .43f, .48f, armor);
   box(0, 1.80f, -.16f, .58f, .21f, .23f, ink);
   box(0, 1.82f, -.29f, .35f, .065f, .04f, ice, 1.7f);
   box(.24f, 1.35f, -.62f, .21f, .28f, .73f, ink);
   box(.24f, 1.42f, -.65f, .22f, .095f, .56f, slate);
   if (recent(tick, a.shot, 4))
      box(.24f, 1.35f, -1.08f, .26f, .26f, .46f, gold, 1.5f);
   if (id < 2)
   {
      box(0, 2.32f, 0, .55f, .06f, .08f, ice, 1.5f);
      box(0, 2.32f, 0, .08f, .06f, .55f, ice, 1.5f);
   }
   glPopMatrix();
}
inline void rifle(float kick, float bob, bool firing)
{
   glPushMatrix();
   glTranslatef(.255f + bob, -.293f + fabsf(bob) * .45f, -.514f + kick * .050f);
   glRotatef(9, 0, 1, 0);
   glRotatef(4 + kick * 4, 1, 0, 0);
   // Ceramic receiver, rail, sight and gloved support hand.
   box(0, 0, 0, .195f, .193f, .61f, ink);
   box(0, .012f, -.12f, .20f, .13f, .39f, 0xe8e4d4);
   box(0, .015f, -.29f, .203f, .14f, .064f, orange);
   box(0, .012f, -.426f, .137f, .135f, .26f, steel);
   box(0, .018f, -.607f, .115f, .107f, .15f, ink);
   box(0, .018f, -.64f, .12f, .112f, .028f, orange);
   box(0, .092f, -.05f, .148f, .047f, .60f, steel);
   for (int j = 0; j < 12; j++)
      box(0, .121f, .215f - j * .046f, .142f, .019f, .024f, ink);
   box(0, .093f, .109f, .209f, .078f, .198f, orange);
   box(0, .122f, .145f, .162f, .042f, .11f, ink);
   for (int i : {-1, 1})
   {
      box(i * .055f, .145f, -.042f, .026f, .066f, .062f, ink);
      box(i * .055f, .16f, -.01f, .013f, .021f, .01f, ice, 1.3f);
   }
   box(0, .106f, -.475f, .028f, .105f, .042f, ink);
   box(0, .154f, -.475f, .014f, .037f, .02f, orange);
   box(-.124f, -.099f, -.29f, .148f, .153f, .214f, ink);
   for (int i = 0; i < 4; i++)
      box(-.135f, -.039f, -.36f + .047f * i, .095f, .11f, .038f, slate);
   box(-.166f, -.18f, -.14f, .17f, .17f, .19f, orange);
   box(-.184f, -.213f, -.045f, .18f, .19f, .22f, steel);
   if (firing)
   {
      box(0, .013f, -.78f, .12f, .12f, .32f, 0xffffb0, 1.3f);
      box(0, .013f, -.73f, .26f, .046f, .09f, gold);
   }
   glPopMatrix();
}

inline void hud(const View &v, const Config &cfg, bool active, bool scores, bool muted, float width,
                double now, int fps)
{
   int id = cfg.lane;
   auto &s = v.remote.latest();
   auto &me = s.a[id];
   float cx = width * .5f;
   bool connected = now - v.remote.received < 1 && s.tick;
   if (active && me.health)
   {
      if (recent(s.tick, me.hurt, 15))
      {
         float a = .48f * (1 - (s.tick - me.hurt) / 15.f);
         for (float i = 0; i < 70; i += 5)
         {
            rect(i, 0, 5, 720, orange, a);
            rect(width - i - 5, 0, 5, 720, orange, a);
            rect(0, i, width, 5, orange, a);
            rect(0, 715 - i, width, 5, orange, a);
            a *= .84f;
         }
         if (me.attacker < N)
         {
            V d = s.a[me.attacker].pos - me.pos;
            glPushMatrix();
            glTranslatef(cx, 360, 0);
            glRotatef((angle(d) - me.yaw) * 180 / PI, 0, 0, 1);
            rect(-23, -90, 46, 6, orange);
            glPopMatrix();
         }
      }
      glPushMatrix();
      glTranslatef(cx, 360, 0);
      bool hit = recent(s.tick, me.hit, 9);
      if (hit)
         glRotatef(45, 0, 0, 1);
      for (int i = 0; i < 4; i++)
      {
         glRotatef(90, 0, 0, 1);
         rect(-2, 5, 4, 11, ink);
         rect(-1, 6, 2, 9, hit ? gold : white);
      }
      rect(-1, -1, 2, 2, white);
      glPopMatrix();
      if (me.victim < N && recent(s.tick, me.hit, 43) && s.a[me.victim].dead && s.a[me.victim].attacker == id)
         label(-cx, 411, 2, gold, "ELIMINATED / %s", names[me.victim]);
      if (me.shield)
      {
         rect(cx - 86, 543, 172, 30, ink, .78f);
         label(-cx, 551, 2, gold, "SPAWN SHIELD");
      }
   }
   rect(24, 23, 250, 64, ink, .89f);
   rect(24, 23, 5, 64, ice);
   label(43, 34, 2, ice, "%s / %s", names[id], cfg.host ? "HOST" : "CLIENT");
   label(43, 60, 2, white, "%02d/16 LIVE   %d FPS", v.peers, fps);
   float x = width - 352;
   rect(x, 23, 328, 114, ink, .9f);
   rect(x + 323, 23, 5, 114, v.tail < 16 ? ice : gold);
   label(x + 16, 35, 2, white, "RTT %5.1F   P95 %5.1F MS", v.median, v.tail);
   label(x + 16, 61, 2, ice, "SHOT %5.1F  PEER %4.1F MS", v.confirmation, v.peerRtt);
   label(x + 16, 86, 2, gold, "HIT  %5.1F  MS", v.hitMs);
   label(x + 16, 111, 2, 0xa0b9bf, "GAPS %d    AUDIO %s", v.gaps, muted ? "OFF" : "ON");
   if (active)
   {
      rect(24, 613, 266, 81, ink, .9f);
      rect(24, 613, 5, 81, me.health > 34 ? ice : orange);
      label(46, 628, 5, white, "%03d", me.health);
      label(154, 638, 2, white, "INTEGRITY");
      for (int i = 0; i < 10; i++)
         rect(46 + i * 23, 674, 20, 7, i * 10 < me.health ? (me.health > 34 ? ice : orange) : steel);
      rect(width - 283, 613, 259, 81, ink, .9f);
      label(width - 264, 628, 3, white, "VX-7 / AUTO");
      label(width - 264, 666, 2, ice, "%d KILLS  %d DEATHS", me.kills, me.deaths);
   }
   if (!connected)
   {
      rect(cx - 219, 310, 438, 98, ink, .94f);
      label(-cx, 334, 3, gold, "CONNECTING TO HOST");
      label(-cx, 376, 2, white, "WAITING FOR SNAPSHOTS");
   }
   else if (!active && !scores)
   {
      rect(cx - 298, 205, 596, 300, ink, .92f);
      rect(cx - 298, 205, 596, 5, orange);
      label(-cx, 240, 2, ice, "FIELDWORK   /   LAN PLAYTEST");
      label(-cx, 282, 9, white, "RELAY 149");
      label(-cx, 363, 2, white, "WASD MOVE    MOUSE AIM    HOLD TO FIRE");
      label(-cx, 392, 2, gold, "SHOOT THE FLOATING CUBE TO DROP A SPHERE");
      rect(cx - 166, 430, 332, 50, ice);
      label(-cx, 445, 3, ink, "CLICK TO DEPLOY");
      rect(cx - 272, 531, 544, 38, ink, .84f);
      label(-cx, 543, 2, white, "TAB SCORES / M AUDIO / ESC RELEASE / Q QUIT");
   }
   else if (active && me.dead && !scores)
   {
      rect(cx - 230, 270, 460, 162, ink, .9f);
      label(-cx, 300, 4, orange, "SYSTEM DOWN");
      if (me.attacker < N)
         label(-cx, 353, 2, white, "ELIMINATED BY %s", names[me.attacker]);
      label(-cx, 392, 2, ice, "RESPAWN IN %.1F S", me.dead / 60.);
   }
   if (scores)
   {
      rect(cx - 240, 56, 480, 610, ink, .96f);
      label(cx - 211, 83, 3, white, "RELAY / STANDINGS");
      label(cx - 210, 133, 2, ice, "PILOT               KILLS    DEATHS");
      std::array<int, N> order{};
      for (int i = 0; i < N; i++)
         order[i] = i;
      std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return s.a[a].kills > s.a[b].kills; });
      int y = 169;
      for (int j : order)
      {
         const auto &p = s.a[j];
         if (j == id)
            rect(cx - 222, y - 8, 444, 29, steel);
         label(cx - 210, y, 2, j < 2 ? ice : white, "%-7s %-9s    %3u      %3u", names[j],
               !p.active ? "AWAY"
               : p.dead  ? "DOWN"
               : j < 2   ? "HUMAN"
                         : "BOT",
               unsigned(p.kills), unsigned(p.deaths));
         y += 30;
      }
   }
}
struct Screen
{
   SDL_Window *win = nullptr;
   SDL_GLContext gl = nullptr;
   enum Mesh { Yard, Crate, Ball, DroppedBall, Target, Flash, MeshCount };
   GLuint scene = 0;
   Sound sound{};
   std::vector<float> effects[4];
   bool muted = false;
   void init(const Config &cfg, bool hidden = false)
   {
#ifdef __APPLE__
      if (hidden)
         SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
#endif
      if (!initVideo())
         throw std::runtime_error(SDL_GetError());
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
      SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
      SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
      std::string title =
          std::string("Relay 149   /   ") + names[cfg.lane] + (cfg.host ? "   /   Host" : "   /   Client");
      win = window(title.c_str(), hidden);
      if (!win || !(gl = SDL_GL_CreateContext(win)))
         throw std::runtime_error(SDL_GetError());
      SDL_SetWindowMinimumSize(win, 800, 500);
#ifdef __APPLE__
      // Cocoa can block indefinitely in SwapWindow without display-link callbacks.
      SDL_GL_SetSwapInterval(0);
#else
      SDL_GL_SetSwapInterval(1);
#endif
      printf("GL %s / %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
      scene = glGenLists(MeshCount);
      auto compile = [this](Mesh mesh, auto build, auto... args)
      {
         glNewList(scene + mesh, GL_COMPILE);
         build(args...);
         glEndList();
      };
      compile(Yard, yard);
      compile(Crate, freightCrate);
      compile(Ball, stripedBall, 0x2388f0);
      compile(DroppedBall, stripedBall, 0x00d5ae);
      compile(Target, dropTarget, false);
      compile(Flash, dropTarget, true);
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      glFogi(GL_FOG_MODE, GL_LINEAR);
      glFogf(GL_FOG_START, 9);
      glFogf(GL_FOG_END, 71);
      const GLfloat haze[] = {.82f, .90f, .87f, 1};
      glFogfv(GL_FOG_COLOR, haze);
      if (!hidden)
         sound = audioOpen();
      muted = !sound;
      auto rng = fw_rng_stream(149, 22);
      for (int k = 0; k < 4; k++)
         for (int i = 0; i < 4800; i++)
         {
            float t = i / 48000.f, noise = fw_rng_unit(&rng) * 2 - 1;
            float tone = k == 0   ? .8f * noise + sinf(1100 * t - 5000 * t * t)
                         : k == 1 ? sinf(6300 * t)
                         : k == 2 ? sinf(480 * t) + noise
                                  : sinf(3400 * t + 23000 * t * t);
            effects[k].push_back(.09f * tone * expf(-t * 36));
         }
   }
   void play(int n)
   {
      if (sound && !muted)
         audioPlay(sound, effects[n].data(), effects[n].size() * sizeof(float));
   }
   ~Screen()
   {
      if (sound)
         audioClose(sound);
      if (gl)
      {
         glDeleteLists(scene, MeshCount);
         closeGL(gl);
      }
      if (win)
         SDL_DestroyWindow(win);
      SDL_Quit();
   }
   void screenshot(const std::string &path, int w, int h)
   {
      std::vector<uint8_t> data(w * h * 3);
      glPixelStorei(GL_PACK_ALIGNMENT, 1);
      glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, data.data());
      FILE *f = fopen(path.c_str(), "wb");
      if (!f)
         return;
      fprintf(f, "P6\n%d %d\n255\n", w, h);
      for (int y = h - 1; y >= 0; y--)
         fwrite(data.data() + 3 * w * y, 1, 3 * w, f);
      fclose(f);
   }
   void draw(const Config &cfg, const View &v, Input c, bool scores, float kick, float bob, double now,
             int fps, bool capture, bool present = true)
   {
      int w, h;
      SDL_GetWindowSizeInPixels(win, &w, &h);
      if (w <= 0 || h <= 0)
         return;
      float aspect = float(w) / h;
      int id = cfg.lane;
      auto &s = v.remote.latest();
      auto &me = s.a[id];
      V eye = me.active ? v.local.eye(now) : spawnPoints[id];
      glViewport(0, 0, w, h);
      glClearColor(.48f, .76f, .85f, 1);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      glMatrixMode(GL_PROJECTION);
      glLoadIdentity();
      glFrustum(-.036 * aspect, .036 * aspect, -.036, .036, .05, 110);
      glMatrixMode(GL_MODELVIEW);
      glLoadIdentity();
      glRotatef(-c.pitch * 180 / PI, 1, 0, 0);
      glRotatef(c.yaw * 180 / PI, 0, 1, 0);
      glDisable(GL_DEPTH_TEST);
      glBegin(GL_QUAD_STRIP);
      for (int j = 0; j <= 36; j++)
      {
         V d = forward(j * PI / 18) * 68;
         tint(0xfbecc9);
         glVertex3f(d.x, -4, d.z);
         tint(0x61b9db);
         glVertex3f(d.x, 53, d.z);
      }
      glEnd();
      glTranslatef(-eye.x, me.dead ? -.55f : -EYE, -eye.z);
      glEnable(GL_DEPTH_TEST);
      glEnable(GL_FOG);
      glCallList(scene + Yard);
      double remoteTick = v.remote.tick(now);
      Props props = v.remote.sampleProps(remoteTick, v.propView);
      glCallList(scene + (recent(uint32_t(remoteTick), props.lastDrop, 5) ? Flash : Target));
      if (v.remote.count)
         drawProps(props, scene + Crate, scene + Ball, scene + DroppedBall);
      for (int j = 0; j < N; j++)
         if (j != id && s.a[j].health)
         {
            Actor a = s.a[j];
            float walk = v.remote.sample(j, remoteTick, a);
            robot(a, j, s.tick, walk, remoteTick);
            if (recent(s.tick, a.shot, 3))
            {
               V aim = forward(a.yaw);
               float distance = std::min(42.f, traceShot(a.pos, aim, a.pitch, props).distance);
               if (a.shot == a.hit && a.victim < N)
                  distance = std::min(distance, (s.a[a.victim].pos - a.pos).len());
               V muzzle = a.pos + right(aim) * .24f + aim;
               V end = a.pos + aim * distance;
               glBegin(GL_LINES);
               tint(j < 2 ? ice : gold, 1, .90f);
               glVertex3f(muzzle.x, 1.35f, muzzle.z);
               tint(gold, 1, .20f);
               glVertex3f(end.x, EYE + tanf(a.pitch) * distance, end.z);
               glEnd();
            }
         }
      glDisable(GL_FOG);
      glClear(GL_DEPTH_BUFFER_BIT);
      glLoadIdentity();
      if (c.active && me.health)
         rifle(kick, bob, kick > .53f);
      glDisable(GL_DEPTH_TEST);
      glMatrixMode(GL_PROJECTION);
      glLoadIdentity();
      glOrtho(0, 720 * aspect, 720, 0, -1, 1);
      glMatrixMode(GL_MODELVIEW);
      glLoadIdentity();
      hud(v, cfg, c.active, scores, muted, 720 * aspect, now, fps);
      if (capture)
         screenshot(cfg.capture, w, h);
      if (present)
         SDL_GL_SwapWindow(win);
   }
};
} // namespace relay
