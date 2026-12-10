#include <iostream>
#include <memory>
#include <cstdlib>
#include <algorithm>
#include <GL/freeglut.h>

#include "src/vectors/vec.h"
#include "src/ray/ray.h"
#include "src/objects/hittable.h"
#include "src/camera/cam.h"
#include "src/app/glut.h"

// ============================================================================
// main.cpp - Ponto de Entrada do Motor de Ray Casting (Pessoa 1)
//
// Responsabilidades configuradas:
// 1. Resolucao inicial 600x600 pixels (superior ao minimo obrigatorio 500x500).
// 2. Cenario de teste 100% contido no PRIMEIRO OCTANTE (x > 0, y > 0, z > 0),
//    com centro logico em (10, 2, 10).
// 3. Inicializacao da Camera (Eye, At, Up, d, xmin..xmax, ymin..ymax) e
//    dos callbacks de Teclado, Mouse (Pick) e Menu Pop-up do FreeGLUT.
// ============================================================================

// Definicao das variaveis globais do motor declaradas em src/app/glut.h
int          g_nCol              = 600;
int          g_nLin              = 600;
GLubyte*     g_pixel_buffer      = nullptr;
Camera       g_camera;
HittableList g_world;
bool         g_needs_render      = true;

int          g_picked_object_id  = -1;
int          g_picked_row        = -1;
int          g_picked_col        = -1;

// ----------------------------------------------------------------------------
// Monta a cena de teste no 1o Octante (x > 0, y > 0, z > 0)
// Ponto de Acoplamento para Pessoa 2 e Pessoa 3:
//   Futuramente, esta funcao sera expandida ou movida para `src/cenario/`
//   com as primitivas completas da Pessoa 2 e materiais/texturas da Pessoa 3.
// ----------------------------------------------------------------------------
void setup_first_octant_test_scene() {
    g_world.clear();

    // 1. Plano do Chao no 1o Octante:
    //    y = 0.1 (> 0), x em [1.0, 19.0], z em [1.0, 19.0].
    //    O padrao quadriculado permite observar claramente as linhas paralelas
    //    aos eixos X e Z convergindo nos presets de 1, 2 e 3 pontos de fuga!
    g_world.add(std::make_shared<Plane>(
        1,
        "Plano do Chao (1o Octante: x,z em [1, 19], y=0.1)",
        Point3(10.0, 0.1, 10.0),
        Vec3(0.0, 1.0, 0.0),
        Color(0.78, 0.80, 0.84),
        1.0, 19.0, 1.0, 19.0,
        true
    ));

    // 2. Bloco Ortogonal Central em (10, 2, 10):
    //    Varia de (8.5, 0.1, 8.5) ate (11.5, 3.8, 11.5) -> 100% no 1o Octante.
    //    Suas arestas ortogonais em X, Y e Z demonstram visualmente 1, 2 e 3
    //    pontos de fuga ao pressionar as teclas 1, 2 e 3.
    g_world.add(std::make_shared<AxisAlignedBox>(
        2,
        "Bloco Central (Referencia 1/2/3 Pontos de Fuga)",
        Point3(8.5, 0.1, 8.5),
        Point3(11.5, 3.8, 11.5),
        Color(0.88, 0.72, 0.32)
    ));

    // 3. Esfera Vermelha a direita do centro (no eixo +X):
    //    Centro = (14.2, 1.6, 10.0), Raio = 1.5 -> x_min = 12.7 > 0, y_min = 0.1 > 0
    g_world.add(std::make_shared<Sphere>(
        3,
        "Esfera Vermelha (Lado +X no 1o Octante)",
        Point3(14.2, 1.6, 10.0),
        1.5,
        Color(0.85, 0.22, 0.22)
    ));

    // 4. Esfera Azul a frente do centro (no eixo +Z):
    //    Centro = (10.0, 1.4, 14.5), Raio = 1.3 -> z_min = 13.2 > 0, y_min = 0.1 > 0
    g_world.add(std::make_shared<Sphere>(
        4,
        "Esfera Azul (Lado +Z no 1o Octante)",
        Point3(10.0, 1.4, 14.5),
        1.3,
        Color(0.20, 0.48, 0.88)
    ));

    // 5. Esfera Verde no topo do Bloco Central (eixo +Y):
    //    Centro = (10.0, 4.7, 10.0), Raio = 0.9 -> todas as coordenadas > 0
    g_world.add(std::make_shared<Sphere>(
        5,
        "Esfera Verde (Topo do Bloco Central)",
        Point3(10.0, 4.7, 10.0),
        0.9,
        Color(0.22, 0.78, 0.38)
    ));

    // 6. Pilar Lateral no 1o Octante:
    //    Varia de (5.2, 0.1, 5.5) ate (6.8, 3.0, 7.1) -> todas as coordenadas > 0
    g_world.add(std::make_shared<AxisAlignedBox>(
        6,
        "Pilar Lateral (1o Octante)",
        Point3(5.2, 0.1, 5.5),
        Point3(6.8, 3.0, 7.1),
        Color(0.62, 0.45, 0.78)
    ));
}

int main(int argc, char** argv) {
    // 1. Inicializa cenario de teste no 1o Octante e a Camera Virtual
    setup_first_octant_test_scene();
    g_camera.reset();

    // 2. Exibe resumo completo de atalhos e estado inicial da camera no terminal
    print_controls_help();
    std::cout << "\n[Inicializacao Concluida] Cenario montado no 1o Octante (x > 0, y > 0, z > 0).\n";
    g_camera.print_status();

    // 3. Inicializa o FreeGLUT e configura a janela (resolucao minima 500x500)
    g_nCol = std::max(MIN_WINDOW_WIDTH, g_nCol);
    g_nLin = std::max(MIN_WINDOW_HEIGHT, g_nLin);
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(g_nCol, g_nLin);
    glutInitWindowPosition(100, 80);
    glutCreateWindow("Trabalho Final CG I - Ray Casting C++ (Motor, Camera, Projecoes e Pick)");

    // 4. Registra callbacks de renderizacao, teclado, mouse (Pick) e menus
    glutDisplayFunc(display_callback);
    glutReshapeFunc(reshape_callback);
    glutKeyboardFunc(keyboard_callback);
    glutSpecialFunc(special_keys_callback);
    glutMouseFunc(mouse_click_callback);

    create_glut_menus();
    std::atexit(cleanup_resources);

    // 5. Inicia o loop de eventos do GLUT
    glutMainLoop();
    return 0;
}
