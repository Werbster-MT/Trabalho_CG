#include <iostream>
#include <memory>
#include <cstdlib>
#include <algorithm>
#include <GL/freeglut.h>

#include "src/vectors/vec.h"
#include "src/ray/ray.h"
#include "src/objects/hittable.h"
#include "src/camera/cam.h"
#include "src/colors/phong.h"
#include "src/cenario/cenario.h"
#include "src/app/glut.h"

// ============================================================================
// main.cpp - Ponto de Entrada do Motor de Ray Casting
//
// Responsabilidades integradas:
// 1. Resolucao inicial 600x600 pixels (superior ao minimo obrigatorio 500x500).
// 2. Cenario Tematico "Santuario e Observatorio Astronomico" 100% contido no
//    PRIMEIRO OCTANTE (x > 0, y > 0, z > 0), com centro logico em (10, 2, 10).
// 3. Modelo de Iluminacao de Phong completo (Ambiente, Pontual, Direcional e
//    Spot), Shadow Rays, 10+ Materiais e 4 Texturas carregadas via `stb_image`.
// 4. Camera Virtual configuravel (Perspectiva, Ortografica, Obliqua, 1/2/3 PF),
//    Funcao de Pick, atalhos de teclado e Menu Pop-up interativo do FreeGLUT.
// ============================================================================

// Definicao das variaveis globais do motor declaradas em src/app/glut.h
int            g_nCol              = 600;
int            g_nLin              = 600;
int            g_win_w             = 600 + SIDEBAR_WIDTH;
int            g_win_h             = 600;
GLubyte*       g_pixel_buffer      = nullptr;
Camera         g_camera;
HittableList   g_world;
LightingSystem g_lighting;
bool           g_needs_render      = true;

int            g_picked_object_id  = -1;
int            g_picked_row        = -1;
int            g_picked_col        = -1;

int main(int argc, char** argv) {
    // 1. Monta o cenario tematico no 1o Octante, carrega texturas/materiais/luzes
    //    e inicializa a Camera Virtual
    print_controls_help();
    Cenario::setup_observatorio_primeiro_octante(g_world, g_lighting);
    g_camera.reset();

    std::cout << "\n[Inicializacao Concluida] Cenario Tematico pronto no 1o Octante (x > 0, y > 0, z > 0).\n";
    g_camera.print_status();

    // 2. Inicializa o FreeGLUT (Cena >= 500x500 a esquerda + Painel Lateral a direita)
    g_nCol  = std::max(MIN_WINDOW_WIDTH, g_nCol);
    g_nLin  = std::max(MIN_WINDOW_HEIGHT, g_nLin);
    g_win_w = g_nCol + (g_panel_visible ? SIDEBAR_WIDTH : 0);
    g_win_h = g_nLin;
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(g_win_w, g_win_h);
    glutInitWindowPosition(80, 60);
    glutCreateWindow("Trabalho Final CG I - Ray Casting C++ (Observatorio Astronomico no 1o Octante)");

    // 3. Registra callbacks de renderizacao, teclado, mouse (Pick) e menus
    glutDisplayFunc(display_callback);
    glutReshapeFunc(reshape_callback);
    glutKeyboardFunc(keyboard_callback);
    glutSpecialFunc(special_keys_callback);
    glutMouseFunc(mouse_click_callback);
    glutMotionFunc(mouse_motion_callback);

    create_glut_menus();
    std::atexit(cleanup_resources);

    // 4. Inicia o loop de eventos do GLUT
    glutMainLoop();
    return 0;
}
