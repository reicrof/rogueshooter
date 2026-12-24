#include "backdrop.h"

typedef struct BlurParams
{
   float axis[2], strength, padding;
} BlurParams;

typedef struct GradeParams
{
   float strength, desaturation, exposure, edge_darkening;
} GradeParams;

typedef struct BackdropFrame
{
   fw_post_pass_t passes[3];
   BlurParams horizontal, vertical;
   GradeParams grade;
} BackdropFrame;

bool backdrop_init(MenuBackdrop *backdrop, fw_renderer_t *renderer)
{
   backdrop->blur = fw_renderer_load_post_shader(renderer, "backdrop_blur.frag", sizeof(BlurParams));
   if (!backdrop->blur)
      return false;

   backdrop->grade = fw_renderer_load_post_shader(renderer, "backdrop_grade.frag", sizeof(GradeParams));
   return backdrop->grade != 0;
}

fw_post_chain_t backdrop_update(MenuBackdrop *backdrop, fw_alloc_t *frame, float strength)
{
   if (strength <= 0)
      return (fw_post_chain_t){0};

   BackdropFrame *f = fw_alloc_push_struct(frame, BackdropFrame);
   f->horizontal = (BlurParams){.axis = {1, 0}, .strength = strength};
   f->vertical = (BlurParams){.axis = {0, 1}, .strength = strength};
   f->grade = (GradeParams){.strength = strength, .desaturation = .46f, .exposure = .69f, .edge_darkening = .39f};

   f->passes[0] = (fw_post_pass_t){backdrop->blur, &f->horizontal};
   f->passes[1] = (fw_post_pass_t){backdrop->blur, &f->vertical};
   f->passes[2] = (fw_post_pass_t){backdrop->grade, &f->grade};
   return (fw_post_chain_t){f->passes, 3};
}
