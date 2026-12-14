#ifndef GLUT_APP_H
#define GLUT_APP_H

#include <GL/freeglut.h>
#include "../vectors/vec.h"
#include "../ray/ray.h"
#include "../camera/cam.h"
#include "../objects/hittable.h"
#include "../colors/phong.h"

// ============================================================================
// Modulo: src/app/glut.h
// Descricao:
//   Gerenciamento da janela FreeGLUT, Frame Buffer RGB, Loop de Ray Casting
//   paralelizado com OpenMP, Funcao de Pick via clique do mouse, atalhos de
//   teclado e Menu Pop-up interativo (botao direito).
// ============================================================================

// Resolucao minima obrigatoria da area da cena renderizada
constexpr int MIN_WINDOW_WIDTH  = 500;
constexpr int MIN_WINDOW_HEIGHT = 500;

// Largura fixa do painel de controle na lateral direita (em pixels)
constexpr int SIDEBAR_WIDTH     = 360;

// Variaveis globais do motor (definidas em main.cpp)
extern int            g_nCol;              // Largura da cena renderizada (>= 500 px)
extern int            g_nLin;              // Altura da cena renderizada  (>= 500 px)
extern int            g_win_w;             // Largura total da janela (g_nCol + sidebar)
extern int            g_win_h;             // Altura total da janela  (g_nLin)
extern GLubyte*       g_pixel_buffer;      // Frame buffer RGB (nCol * nLin * 3 bytes)
extern Camera         g_camera;            // Instancia principal da Camera
extern HittableList   g_world;             // Lista de objetos do cenario no 1o octante
extern LightingSystem g_lighting;          // Sistema de Iluminacao de Phong e Luzes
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
void mouse_motion_callback(int mouseX, int mouseY);

// Painel visual interativo (Abas: Camera, Objeto Pick e Iluminacao + Scroll)
extern bool g_panel_visible;                       // Painel visivel (true) ou oculto
void draw_control_panel();                         // Desenha o painel (apos o glDrawPixels)
bool panel_handle_mouse(int button, int state, int mouseX, int mouseY); // true se consumido
bool panel_handle_motion(int mouseX, int mouseY);  // Arrasto da barra de rolagem
bool panel_handle_key(unsigned char key);          // true se a tecla foi consumida (campo em edicao)
void panel_sync_from_camera();                     // Copia Eye/At/Up/d/Janela atuais para a aba Camera
void panel_on_object_picked(int object_id);        // Atualiza aba Objeto com o objeto clicado no Pick
void panel_apply_camera();                         // Converte textos -> double e chama set_full_params
void panel_reset_all_scene();                      // Reseta todos os objetos, camera, luzes e Pick
void panel_toggle();                               // Mostra / oculta o painel

// Menus Pop-up do GLUT (botao direito do mouse)
void create_glut_menus();
void cleanup_resources();

#endif // GLUT_APP_H
