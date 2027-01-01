/* Dash en un escritorio (Dash 3.0, fase E5; docs/DASH3_LOOP.md): los builtins gl_* (los de MiniGL en el Amiga,
   docs/MINIGL.md) sobre el OpenGL del sistema, en amiga_gl.c (una ventana de SDL3 con un contexto de OpenGL de
   compatibilidad: el OpenGL 1.x de siempre).

   La incluye el C del programa (compiler/codegen.py: HOST_GL_RUNTIME, que cambia GL_RUNTIME con DASH_HOST). Los tipos
   son los de C, sin los del Amiga: amiga_gl.c incluye SDL_opengl.h, que en Windows trae windows.h. Por eso un BOOL
   es un int16_t y un Int de Dash, un int32_t; los búferes (un Int con su dirección) llegan ya como punteros. */
#ifndef DASH_AMIGA_GL_H
#define DASH_AMIGA_GL_H

#include <stdint.h>

int16_t _dash_gl_open(int32_t w, int32_t h);
int16_t _dash_gl_open_screen(int32_t w, int32_t h);
void _dash_gl_close(void);
void _dash_gl_cleanup(void);
void _dash_gl_swap(void);
void _dash_gl_vsync(int16_t on);
int16_t _dash_gl_closed(void);
int32_t _dash_gl_key(void);
int32_t _dash_gl_side_open(void);
void _dash_gl_side(int32_t side);
void _dash_gl_enable(int32_t cap);
void _dash_gl_disable(int32_t cap);
void _dash_gl_clear_color(float r, float g, float b);
void _dash_gl_clear(void);
void _dash_gl_viewport(int32_t x, int32_t y, int32_t w, int32_t h);
void _dash_gl_blend_func(int32_t src, int32_t dst);
void _dash_gl_shade_model(int32_t mode);
void _dash_gl_cull_face(int32_t mode);
void _dash_gl_matrix_mode(int32_t mode);
void _dash_gl_load_identity(void);
void _dash_gl_push_matrix(void);
void _dash_gl_pop_matrix(void);
void _dash_gl_translate(float x, float y, float z);
void _dash_gl_rotate(float angle, float x, float y, float z);
void _dash_gl_scale(float x, float y, float z);
void _dash_gl_perspective(float fovy, float aspect, float zn, float zf);
void _dash_gl_ortho(float l, float r, float b, float t, float n, float f);
void _dash_gl_look_at(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz);
void _dash_gl_begin(int32_t mode);
void _dash_gl_end(void);
void _dash_gl_draw_arrays(int32_t mode, const void *vertices, const void *colors, int32_t first, int32_t count);
void _dash_gl_draw_elements(int32_t mode, const void *vertices, const void *colors, int32_t nverts, const void *indices,
                            int32_t count);
void _dash_gl_mult_matrix(float a, float b, float c, float tx, float d, float e, float f, float ty, float g, float h,
                          float i, float tz);
void _dash_gl_vertex(float x, float y, float z);
void _dash_gl_vertex_w(float x, float y, float z, float w);
void _dash_gl_color(float r, float g, float b);
void _dash_gl_color_alpha(float r, float g, float b, float a);
void _dash_gl_normal(float x, float y, float z);
void _dash_gl_tex_coord(float s, float t);
int32_t _dash_gl_texture(const void *pixels, int32_t w, int32_t h, int16_t alpha);
void _dash_gl_texture_bind(int32_t id);
void _dash_gl_texture_free(int32_t id);
void _dash_gl_light(int32_t n, float x, float y, float z);
void _dash_gl_light_color(int32_t n, float r, float g, float b);
void _dash_gl_ambient(float r, float g, float b);
void _dash_gl_fog(float start, float end, float r, float g, float b);
int32_t _dash_gl_read_pixel(int32_t x, int32_t y);
int32_t _dash_gl_error(void);

#endif
