#include <iostream>
#include <memory>
#include <cstdlib>
#include <algorithm>
#include <GL/freeglut.h>

#include "src/vectors/vec.h"
#include "src/ray/ray.h"
#include "src/objects/hittable.h"
#include "src/objects/sphere.h"
#include "src/objects/plane.h"
#include "src/objects/cilindro.h"
#include "src/objects/cone.h"
#include "src/malha/triangulo.h"
#include "src/malha/mesh_object.h"
#include "src/malha/box_mesh.h"
#include "src/malha/cube_mesh.h"
#include "src/transform/transform.h"
#include "src/transform/operations.h"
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
// Monta a cena de validacao no 1o Octante (x > 0, y > 0, z > 0)
// Contem primitivas, malhas e transformacoes (rotacao em eixo arbitrario,
// cisalhamento e espelho em plano arbitrario) ao redor de (10, 2, 10).
// ----------------------------------------------------------------------------
void setup_first_octant_test_scene() {
    g_world.clear();

    // 1. Plano do Chao no 1o Octante (y = 0.1, x e z em [1, 19])
    g_world.add(std::make_shared<Plane>(
        1,
        "Plano do Chao (1o Octante: x,z em [1, 19], y=0.1)",
        Point3(10.0, 0.1, 10.0),
        Vec3(0.0, 1.0, 0.0),
        Color(0.78, 0.80, 0.84),
        1.0, 19.0, 1.0, 19.0,
        true
    ));

    // 2. BoxMesh Central em (10, 2, 10): malha de 12 triangulos + AABB
    g_world.add(std::make_shared<BoxMesh>(
        2,
        "BoxMesh Central (12 Triangulos + AABB)",
        Point3(8.5, 0.1, 8.5),
        Point3(11.5, 3.8, 11.5),
        Color(0.88, 0.72, 0.32)
    ));

    // 3. Sphere Vermelha a direita do centro (+X)
    g_world.add(std::make_shared<Sphere>(
        3,
        "Esfera Vermelha (Sphere Analitica)",
        Point3(14.2, 1.6, 10.0),
        1.5,
        Color(0.85, 0.22, 0.22)
    ));

    // 4. Cilindro Azul com CISALHAMENTO (Shear XY = 0.35) em torno da base
    //    (TransformedObject sobre primitiva Cilindro, mantendo y >= 0.1)
    auto cilindro_base = std::make_shared<Cilindro>(
        4,
        "Cilindro Azul Base",
        Point3(10.0, 0.1, 14.5),
        Vec3(0.0, 1.0, 0.0),
        1.0,
        3.0,
        Color(0.20, 0.48, 0.88)
    );
    Mat4 shear_cilindro = Transform()
        .shear_around(Point3(10.0, 0.1, 14.5), 0.35, 0.0, 0.0, 0.0, 0.0, 0.0)
        .matrix();
    g_world.add(std::make_shared<TransformedObject>(
        4,
        "Cilindro Azul Cisalhado (Shear XY=0.35)",
        cilindro_base,
        shear_cilindro
    ));

    // 5. Cone Laranja original a esquerda do centro
    auto cone_original = std::make_shared<Cone>(
        5,
        "Cone Laranja (Superficie Conica + Base)",
        Point3(6.2, 0.1, 10.5),
        Vec3(0.0, 1.0, 0.0),
        1.2,
        3.2,
        Color(0.92, 0.48, 0.18)
    );
    g_world.add(cone_original);

    // 6. CubeMesh Verde com ROTACAO EM EIXO ARBITRARIO (35 graus em torno de (1, 1, 0.5))
    //    Transformacao aplicada diretamente nos vertices/normais/AABB da malha
    auto cube_mesh = std::make_shared<CubeMesh>(
        6,
        "CubeMesh Verde (Rotacionado em Eixo Arbitrario)",
        Point3(10.0, 5.1, 10.0),
        1.5,
        Color(0.22, 0.78, 0.38)
    );
    Mat4 rot_arbitraria = Transform()
        .rotate_axis_around(Point3(10.0, 5.1, 10.0), Vec3(1.0, 1.0, 0.5), deg_to_rad(35.0))
        .matrix();
    apply_transform(*cube_mesh, rot_arbitraria);
    g_world.add(cube_mesh);

    // 7. Triangulo Magenta isolado (teste direto de Moller-Trumbore)
    g_world.add(std::make_shared<Triangulo>(
        7,
        "Triangulo Magenta (Moller-Trumbore)",
        Point3(13.8, 0.1, 14.8),
        Point3(15.6, 0.1, 13.8),
        Point3(14.7, 3.0, 14.3),
        Color(0.78, 0.25, 0.72)
    ));

    // 8. Cone Turquesa ESPELHADO em relacao a um plano arbitrario inclinado
    //    Plano: ponto (9.5, 2.5, 8.2), normal (1.0, 0.35, -0.6) -> permanece no 1o Octante
    Mat4 espelho_cone = Mat4::reflection(
        Point3(9.5, 2.5, 8.2),
        Vec3(1.0, 0.35, -0.6)
    );
    g_world.add(std::make_shared<TransformedObject>(
        8,
        "Cone Turquesa Espelhado (Reflexao em Plano Arbitrario)",
        cone_original,
        espelho_cone,
        Color(0.18, 0.76, 0.82)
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
