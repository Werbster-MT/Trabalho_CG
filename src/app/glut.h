#ifndef GLUT_APP_H
#define GLUT_APP_H

#include <GL/freeglut.h>
#include "../vectors/vec.h"
#include "../ray/ray.h"
#include "../camera/cam.h"
#include "../objects/hittable.h"
#include "../colors/phong.h"

// ============================================================================
// Modulo: src/app/glut.h (Pessoa 1)
// Descricao:
//   Gerenciamento da janela FreeGLUT, Frame Buffer RGB, Loop de Ray Casting
//   paralelizado com OpenMP, Funcao de Pick via clique do mouse, atalhos de
//   teclado e Menu Pop-up interativo (botao direito).
// ============================================================================

// Resolucao minima obrigatoria da janela
constexpr int MIN_WINDOW_WIDTH  = 500;
constexpr int MIN_WINDOW_HEIGHT = 500;

// Variaveis globais do motor (definidas em main.cpp)
extern int          g_nCol;              // Largura da janela (>= 500 px)
extern int          g_nLin;              // Altura da janela  (>= 500 px)
extern GLubyte*     g_pixel_buffer;      // Frame buffer RGB (nCol * nLin * 3 bytes)
extern Camera         g_camera;            // Instancia principal da Camera (Pessoa 1)
extern HittableList   g_world;             // Lista de objetos do cenario no 1o octante
extern LightingSystem g_lighting;          // Sistema de Iluminacao de Phong e Luzes (Pessoa 3)
extern bool           g_needs_render;      // Flag para re-renderizar apenas quando necessario

// Estado visual do Pick (objeto selecionado e pixel clicado)
extern int          g_picked_object_id;
extern int          g_picked_row;
extern int          g_picked_col;

// Funcoes do motor de renderizacao e utilitarios de pixel
void write_pixel(int row, int col, const Color& pixel_color);
Color trace_ray(const Ray& r, const HittableList& world, int picked_id);
void render_raycasting();
void print_controls_help();

// Callbacks do FreeGLUT
void display_callback();
void reshape_callback(int w, int h);
void keyboard_callback(unsigned char key, int x, int y);
void special_keys_callback(int key, int x, int y);
void mouse_click_callback(int button, int state, int mouseX, int mouseY);

// Painel visual de edicao de Eye / At desenhado sobre a cena (OpenGL 2D + bitmap)
extern bool g_panel_visible;                       // Painel visivel (true) ou oculto
void draw_control_panel();                         // Desenha o painel (apos o glDrawPixels)
bool panel_handle_mouse(int mouseX, int mouseY);   // true se o clique foi consumido pelo painel
bool panel_handle_key(unsigned char key);          // true se a tecla foi consumida (campo em edicao)
void panel_sync_from_camera();                     // Copia Eye/At atuais da camera para os campos
void panel_apply();                                // Converte textos -> double e chama set_eye_at
void panel_toggle();                               // Mostra / oculta o painel

// Menus Pop-up do GLUT (botao direito do mouse)
void create_glut_menus();
void cleanup_resources();

#endif // GLUT_APP_H
