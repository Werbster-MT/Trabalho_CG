#include "glut.h"
#include <iostream>
#include <iomanip>
#include <limits>
#include <cmath>
#include <cstdlib>
#include <algorithm>

#ifdef _OPENMP
#include <omp.h>
#endif

// ============================================================================
// Modulo: src/app/glut.cpp (Pessoa 1)
// Implementacao do Loop de Ray Casting na CPU com OpenMP, Frame Buffer OpenGL,
// Funcao de Pick com destaque visual, Controles de Teclado e Menu GLUT.
// ============================================================================

// Enumeracao das acoes do Menu Pop-up do GLUT (botao direito do mouse)
enum MenuOption {
    MENU_PROJ_PERSPECTIVA = 1,
    MENU_PROJ_ORTOGRAFICA,
    MENU_PROJ_OBLIQUA_CABINET,
    MENU_PROJ_OBLIQUA_CAVALEIRA,
    MENU_PRESET_1_PF,
    MENU_PRESET_2_PF,
    MENU_PRESET_3_PF,
    MENU_ZOOM_IN,
    MENU_ZOOM_OUT,
    MENU_FOCAL_INCREASE,
    MENU_FOCAL_DECREASE,
    MENU_CLEAR_PICK,
    MENU_RESET_CAMERA,
    MENU_EXIT
};

// ----------------------------------------------------------------------------
// Escreve a cor RGB [0.0, 1.0] de um pixel (row, col) no buffer do glDrawPixels
// Observacao importante:
//   No glDrawPixels, a linha `row = 0` e a base (inferior) da janela e
//   `row = g_nLin - 1` e o topo (superior) da janela.
// ----------------------------------------------------------------------------
void write_pixel(int row, int col, const Color& pixel_color) {
    if (row < 0 || row >= g_nLin || col < 0 || col >= g_nCol) return;

    int index = (row * g_nCol + col) * 3;
    g_pixel_buffer[index]     = static_cast<GLubyte>(255.999 * clamp_val(pixel_color.r(), 0.0, 1.0));
    g_pixel_buffer[index + 1] = static_cast<GLubyte>(255.999 * clamp_val(pixel_color.g(), 0.0, 1.0));
    g_pixel_buffer[index + 2] = static_cast<GLubyte>(255.999 * clamp_val(pixel_color.b(), 0.0, 1.0));
}

// ----------------------------------------------------------------------------
// Stub de Iluminacao Basica (Phong + Shadow Ray no 1o Octante)
// Ponto de Acoplamento para a Pessoa 3:
//   Quando a Pessoa 3 integrar os modulos `src/colors/` (luz_pontual, luz_dir,
//   luz_spot e materiais), basta substituir o corpo desta funcao pela chamada
//   do modulo de iluminacao da Pessoa 3.
// ----------------------------------------------------------------------------
Color trace_ray(const Ray& r, const HittableList& world, int picked_id) {
    HitRecord rec;
    const double INF = std::numeric_limits<double>::infinity();

    if (world.hit(r, 0.001, INF, rec)) {
        // Fonte de luz pontual posicionada estritamente no 1o Octante (x>0, y>0, z>0)
        Point3 light_pos(15.0, 18.0, 16.0);
        Color  ambient_intensity(0.25, 0.25, 0.28);
        Color  light_intensity(0.85, 0.85, 0.82);

        Vec3 N = unit_vector(rec.normal);
        Vec3 L = unit_vector(light_pos - rec.p);
        Vec3 V = unit_vector(-r.direction());
        Vec3 R = reflect(-L, N);

        // Lancamento de Shadow Ray ate a fonte de luz (teste de sombra dura)
        double light_dist = (light_pos - rec.p).length();
        Ray shadow_ray(rec.p + 0.002 * N, L);
        HitRecord shadow_rec;
        bool in_shadow = world.hit(shadow_ray, 0.001, light_dist, shadow_rec);

        // Componente Ambiente
        Color final_color = rec.base_color * ambient_intensity;

        if (!in_shadow) {
            // Componente Difusa (Lei de Lambert: max(N . L, 0))
            double diff = std::max(0.0, dot(N, L));
            Color diffuse = (rec.base_color * light_intensity) * diff;

            // Componente Especular de Phong: max(R . V, 0)^n
            double shininess = (rec.mat != nullptr) ? rec.mat->shininess : 32.0;
            Color  ks        = (rec.mat != nullptr) ? rec.mat->ks        : Color(0.35, 0.35, 0.35);
            double spec      = std::pow(std::max(0.0, dot(R, V)), shininess);
            Color  specular  = (ks * light_intensity) * spec;

            final_color += diffuse + specular;
        }

        // Destaque visual caso este objeto tenha sido selecionado pelo Pick!
        if (picked_id != -1 && rec.object_id == picked_id) {
            // Aplica um realce dourado/ciano nas bordas de silhueta (efeito Fresnel)
            // e ilumina levemente o objeto selecionado
            double rim = 1.0 - std::fabs(dot(N, V));
            Color highlight_tint(1.0, 0.85, 0.15);
            final_color = final_color * 0.70 + highlight_tint * (0.30 + 0.45 * rim * rim);
        }

        return final_color;
    }

    // Cor de fundo (gradiente suave de ceu diurno)
    Vec3 unit_dir = unit_vector(r.direction());
    double t = 0.5 * (unit_dir.y() + 1.0);
    return (1.0 - t) * Color(0.90, 0.94, 0.98) + t * Color(0.35, 0.58, 0.88);
}

// ----------------------------------------------------------------------------
// Desenha uma mira (crosshair) vermelha/amarela sobre o ultimo pixel clicado
// no Pick para feedback visual imediato durante a apresentacao ao professor
// ----------------------------------------------------------------------------
static void draw_pick_crosshair(int center_row, int center_col) {
    if (center_row < 0 || center_col < 0) return;

    const int radius = 6;
    for (int d = -radius; d <= radius; d++) {
        write_pixel(center_row, center_col + d, Color(1.0, 0.1, 0.1));
        write_pixel(center_row + d, center_col, Color(1.0, 0.1, 0.1));
    }
}

// ----------------------------------------------------------------------------
// LOOP PRINCIPAL DE RAY CASTING PARALELIZADO COM OPENMP (Pessoa 1)
// Varre todos os pixels (g_nLin x g_nCol >= 500x500) em paralelo na CPU.
// ----------------------------------------------------------------------------
void render_raycasting() {
    if (g_pixel_buffer == nullptr) {
        g_pixel_buffer = new GLubyte[g_nCol * g_nLin * 3];
    }

    // Diretiva OpenMP: distribui as linhas da imagem entre as threads da CPU.
    // Cada thread calcula independentemente os raios e cores de suas linhas,
    // garantindo performance fluida em tempo real.
    #pragma omp parallel for schedule(dynamic, 8)
    for (int row = 0; row < g_nLin; row++) {
        for (int col = 0; col < g_nCol; col++) {
            Ray r = g_camera.get_ray(row, col, g_nCol, g_nLin);
            Color pixel_color = trace_ray(r, g_world, g_picked_object_id);
            write_pixel(row, col, pixel_color);
        }
    }

    // Se houver um objeto selecionado via Pick, desenha a mira no ponto clicado
    if (g_picked_object_id != -1) {
        draw_pick_crosshair(g_picked_row, g_picked_col);
    }
}

// ----------------------------------------------------------------------------
// FUNCAO DE PICK (Obrigatoria - Pessoa 1) - EXPLICACAO PARA ARGUICAO
// ----------------------------------------------------------------------------
// Quando o usuario clica com o botao esquerdo do mouse na janela do GLUT:
// 1. O GLUT entrega as coordenadas de janela `(mouseX, mouseY)` onde:
//      - `mouseX` cresce da esquerda (0) para a direita (g_nCol - 1)
//      - `mouseY` cresce do TOPO (0) para a BASE (g_nLin - 1)
// 2. Ja o nosso sistema de coordenadas da janela da camera [ymin, ymax] e o
//    buffer `glDrawPixels` tem a origem (0, 0) no canto INFERIOR esquerdo
//    (`row` cresce da base 0 para o topo `g_nLin - 1`).
// 3. Portanto, convertemos a coordenada Y invertendo o eixo vertical:
//      col = mouseX
//      row = (g_nLin - 1) - mouseY
// 4. Disparamos 1 UNICO RAIO passando por `(row, col)` usando `g_camera.get_ray`,
//    buscamos a intersecao de menor `t > 0` na cena e imprimimos todos os dados!
// ----------------------------------------------------------------------------
void mouse_click_callback(int button, int state, int mouseX, int mouseY) {
    if (button != GLUT_LEFT_BUTTON || state != GLUT_DOWN) {
        return;
    }

    // Conversao da coordenada Y da tela (origem no topo) para linha do frame buffer (origem na base)
    int col = mouseX;
    int row = (g_nLin - 1) - mouseY;

    if (col < 0 || col >= g_nCol || row < 0 || row >= g_nLin) {
        return;
    }

    // Dispara 1 unico raio para o pixel clicado
    Ray pick_ray = g_camera.get_ray(row, col, g_nCol, g_nLin);

    HitRecord rec;
    const double INF = std::numeric_limits<double>::infinity();

    std::cout << "\n============================================================\n";
    std::cout << " [PICK] Clique do Mouse em (mouseX=" << mouseX << ", mouseY=" << mouseY << ")\n";
    std::cout << "        Pixel Convertido (col=" << col << ", row=" << row << ")\n";
    std::cout << "        Raio Disparado: Origem=" << pick_ray.origin()
              << " | Direcao=" << pick_ray.direction() << "\n";

    if (g_world.hit(pick_ray, 0.001, INF, rec)) {
        g_picked_object_id = rec.object_id;
        g_picked_row       = row;
        g_picked_col       = col;

        bool in_first_octant = (rec.p.x() > 0.0 && rec.p.y() > 0.0 && rec.p.z() > 0.0);

        std::cout << std::fixed << std::setprecision(4);
        std::cout << "------------------------------------------------------------\n";
        std::cout << " -> OBJETO ATINGIDO : " << rec.object_name << " (ID #" << rec.object_id << ")\n";
        std::cout << " -> TIPO PRIMITIVA  : " << object_type_to_string(rec.object_type) << "\n";
        std::cout << " -> DISTANCIA (t)   : t = " << rec.t << "\n";
        std::cout << " -> PONTO 3D P(t)   : " << rec.p
                  << (in_first_octant ? " [OK: 1o Octante (x>0, y>0, z>0)]" : "") << "\n";
        std::cout << " -> NORMAL UNITARIA : " << rec.normal << "\n";
        std::cout << "============================================================\n";
    } else {
        g_picked_object_id = -1;
        g_picked_row       = -1;
        g_picked_col       = -1;
        std::cout << " -> RESULTADO: Nenhum objeto atingido (raio foi para o fundo/ceu).\n";
        std::cout << "============================================================\n";
    }

    // Re-renderiza para atualizar o destaque visual do objeto selecionado
    g_needs_render = true;
    glutPostRedisplay();
}

// ----------------------------------------------------------------------------
// Callback de Exibicao do GLUT
// ----------------------------------------------------------------------------
void display_callback() {
    if (g_needs_render) {
        render_raycasting();
        g_needs_render = false;
    }

    glClear(GL_COLOR_BUFFER_BIT);
    glRasterPos2i(0, 0);
    glDrawPixels(g_nCol, g_nLin, GL_RGB, GL_UNSIGNED_BYTE, g_pixel_buffer);
    glutSwapBuffers();
}

// ----------------------------------------------------------------------------
// Callback de Redimensionamento da Janela (garante resolucao minima 500x500)
// ----------------------------------------------------------------------------
void reshape_callback(int w, int h) {
    int new_w = std::max(500, w);
    int new_h = std::max(500, h);

    if (new_w != w || new_h != h) {
        glutReshapeWindow(new_w, new_h);
    }

    if (new_w != g_nCol || new_h != g_nLin) {
        g_nCol = new_w;
        g_nLin = new_h;
        delete[] g_pixel_buffer;
        g_pixel_buffer = new GLubyte[g_nCol * g_nLin * 3];
        g_picked_row = -1;
        g_picked_col = -1;
    }

    glViewport(0, 0, g_nCol, g_nLin);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, g_nCol, 0, g_nLin, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    g_needs_render = true;
    glutPostRedisplay();
}

// ----------------------------------------------------------------------------
// Controles de Teclado (WASD/QE, Zoom +/-, Projecoes P/O/B, Pontos de Fuga 1/2/3)
// ----------------------------------------------------------------------------
void keyboard_callback(unsigned char key, int, int) {
    const double move_step = 0.8;
    // Vetor de avanco horizontal da camera (projecao de -w no plano XZ)
    Vec3 forward_xz(-g_camera.w.x(), 0.0, -g_camera.w.z());
    if (forward_xz.length_squared() > 1e-6) {
        forward_xz = unit_vector(forward_xz);
    } else {
        forward_xz = Vec3(0.0, 0.0, -1.0);
    }
    Vec3 right_xz = unit_vector(Vec3(g_camera.u.x(), 0.0, g_camera.u.z()));

    switch (key) {
        // --- Translacao da Camera no 1o Octante (WASD + QE) ---
        case 'w':
        case 'W':
            g_camera.translate_camera(forward_xz * move_step);
            g_camera.print_status();
            break;
        case 's':
        case 'S':
            g_camera.translate_camera(-forward_xz * move_step);
            g_camera.print_status();
            break;
        case 'd':
        case 'D':
            g_camera.translate_camera(right_xz * move_step);
            g_camera.print_status();
            break;
        case 'a':
        case 'A':
            g_camera.translate_camera(-right_xz * move_step);
            g_camera.print_status();
            break;
        case 'q':
        case 'Q':
            g_camera.translate_camera(Vec3(0.0, move_step, 0.0));
            g_camera.print_status();
            break;
        case 'e':
        case 'E':
            g_camera.translate_camera(Vec3(0.0, -move_step, 0.0));
            g_camera.print_status();
            break;

        // --- Zoom In / Zoom Out (alterando a janela xmin..xmax, ymin..ymax) ---
        case '+':
        case '=':
            g_camera.zoom_in();
            std::cout << "\n[Zoom In - Janela] ";
            g_camera.print_status();
            break;
        case '-':
        case '_':
            g_camera.zoom_out();
            std::cout << "\n[Zoom Out - Janela] ";
            g_camera.print_status();
            break;

        // --- Alteracao direta da distancia focal d ([ e ]) ---
        case ']':
            g_camera.change_focal_distance(0.25);
            std::cout << "\n[Distancia Focal d Aumentada (+0.25)] ";
            g_camera.print_status();
            break;
        case '[':
            g_camera.change_focal_distance(-0.25);
            std::cout << "\n[Distancia Focal d Reduzida (-0.25)] ";
            g_camera.print_status();
            break;

        // --- Alternancia de Projecoes (P = Perspectiva, O = Ortografica, B = Obliqua) ---
        case 'p':
        case 'P':
            g_camera.projecao = Projecao::PERSPECTIVA;
            std::cout << "\n>>> Projecao alterada para: PERSPECTIVA\n";
            g_camera.print_status();
            break;
        case 'o':
        case 'O':
            g_camera.projecao = Projecao::ORTOGRAFICA;
            std::cout << "\n>>> Projecao alterada para: ORTOGRAFICA (raios paralelos ortogonais dir = -w)\n";
            g_camera.print_status();
            break;
        case 'b':
        case 'B':
            g_camera.projecao = Projecao::OBLIQUA;
            std::cout << "\n>>> Projecao alterada para: " << g_camera.projection_name() << "\n";
            g_camera.print_status();
            break;
        case 'c':
        case 'C':
            g_camera.projecao = Projecao::OBLIQUA;
            g_camera.obliqua_L = (std::fabs(g_camera.obliqua_L - 0.5) < 0.01) ? 1.0 : 0.5;
            std::cout << "\n>>> Modo Obliquo alternado para: " << g_camera.projection_name() << "\n";
            g_camera.print_status();
            break;

        // --- Presets de 1, 2 e 3 Pontos de Fuga (Bonus Estrategico) ---
        case '1':
            g_camera.preset_1_ponto_fuga();
            std::cout << "\n>>> [Preset 1] 1 PONTO DE FUGA (Camera paralela a face frontal XY)\n";
            g_camera.print_status();
            break;
        case '2':
            g_camera.preset_2_pontos_fuga();
            std::cout << "\n>>> [Preset 2] 2 PONTOS DE FUGA (Camera na mesma altura Y, olhando na diagonal XZ)\n";
            g_camera.print_status();
            break;
        case '3':
            g_camera.preset_3_pontos_fuga();
            std::cout << "\n>>> [Preset 3] 3 PONTOS DE FUGA (Camera na diagonal XZ e inclinada em Y)\n";
            g_camera.print_status();
            break;

        // --- Reset e Ajuda ---
        case 'r':
        case 'R':
            g_camera.reset();
            g_picked_object_id = -1;
            std::cout << "\n>>> Camera resetada para a configuracao inicial.\n";
            g_camera.print_status();
            break;
        case 'h':
        case 'H':
            print_controls_help();
            return;

        // --- Encerrar aplicacao ---
        case 27: // Tecla ESC
        case 'x':
        case 'X':
            std::cout << "\nEncerrando o Motor de Ray Casting...\n";
            std::exit(0);
            break;

        default:
            return;
    }

    g_picked_row = -1;
    g_picked_col = -1;
    g_needs_render = true;
    glutPostRedisplay();
}

// ----------------------------------------------------------------------------
// Teclas Especiais (Setas do Teclado): Orbitam Eye ao redor de At no 1o Octante
// ----------------------------------------------------------------------------
void special_keys_callback(int key, int, int) {
    const double orbit_step = M_PI / 18.0; // 10 graus por toque

    switch (key) {
        case GLUT_KEY_LEFT:
            g_camera.orbit_horizontal(-orbit_step);
            g_camera.print_status();
            break;
        case GLUT_KEY_RIGHT:
            g_camera.orbit_horizontal(orbit_step);
            g_camera.print_status();
            break;
        case GLUT_KEY_UP:
            g_camera.elevate_eye(1.0);
            g_camera.print_status();
            break;
        case GLUT_KEY_DOWN:
            g_camera.elevate_eye(-1.0);
            g_camera.print_status();
            break;
        default:
            return;
    }

    g_picked_row = -1;
    g_picked_col = -1;
    g_needs_render = true;
    glutPostRedisplay();
}

// ----------------------------------------------------------------------------
// MENU POP-UP DO GLUT (Botao Direito do Mouse) - Bonus de Interface Grafica
// ----------------------------------------------------------------------------
static void glut_menu_handler(int option) {
    switch (option) {
        case MENU_PROJ_PERSPECTIVA:
            keyboard_callback('P', 0, 0);
            break;
        case MENU_PROJ_ORTOGRAFICA:
            keyboard_callback('O', 0, 0);
            break;
        case MENU_PROJ_OBLIQUA_CABINET:
            g_camera.projecao  = Projecao::OBLIQUA;
            g_camera.obliqua_L = 0.5;
            std::cout << "\n>>> [Menu] Projecao Obliqua Cabinet (L=0.5) ativada.\n";
            g_camera.print_status();
            g_needs_render = true;
            glutPostRedisplay();
            break;
        case MENU_PROJ_OBLIQUA_CAVALEIRA:
            g_camera.projecao  = Projecao::OBLIQUA;
            g_camera.obliqua_L = 1.0;
            std::cout << "\n>>> [Menu] Projecao Obliqua Cavaleira (L=1.0) ativada.\n";
            g_camera.print_status();
            g_needs_render = true;
            glutPostRedisplay();
            break;
        case MENU_PRESET_1_PF:
            keyboard_callback('1', 0, 0);
            break;
        case MENU_PRESET_2_PF:
            keyboard_callback('2', 0, 0);
            break;
        case MENU_PRESET_3_PF:
            keyboard_callback('3', 0, 0);
            break;
        case MENU_ZOOM_IN:
            keyboard_callback('+', 0, 0);
            break;
        case MENU_ZOOM_OUT:
            keyboard_callback('-', 0, 0);
            break;
        case MENU_FOCAL_INCREASE:
            keyboard_callback(']', 0, 0);
            break;
        case MENU_FOCAL_DECREASE:
            keyboard_callback('[', 0, 0);
            break;
        case MENU_CLEAR_PICK:
            g_picked_object_id = -1;
            g_picked_row       = -1;
            g_picked_col       = -1;
            g_needs_render     = true;
            glutPostRedisplay();
            break;
        case MENU_RESET_CAMERA:
            keyboard_callback('R', 0, 0);
            break;
        case MENU_EXIT:
            keyboard_callback(27, 0, 0);
            break;
    }
}

void create_glut_menus() {
    int submenu_projecao = glutCreateMenu(glut_menu_handler);
    glutAddMenuEntry("Perspectiva [Tecla P]", MENU_PROJ_PERSPECTIVA);
    glutAddMenuEntry("Ortografica [Tecla O]", MENU_PROJ_ORTOGRAFICA);
    glutAddMenuEntry("Obliqua Cabinet (L=0.5, 45 graus) [Tecla B]", MENU_PROJ_OBLIQUA_CABINET);
    glutAddMenuEntry("Obliqua Cavaleira (L=1.0, 45 graus) [Tecla C]", MENU_PROJ_OBLIQUA_CAVALEIRA);

    int submenu_pontos_fuga = glutCreateMenu(glut_menu_handler);
    glutAddMenuEntry("1 Ponto de Fuga (Frontal Paralela) [Tecla 1]", MENU_PRESET_1_PF);
    glutAddMenuEntry("2 Pontos de Fuga (Quina Horizontal) [Tecla 2]", MENU_PRESET_2_PF);
    glutAddMenuEntry("3 Pontos de Fuga (Aerea Diagonal) [Tecla 3]", MENU_PRESET_3_PF);

    int submenu_zoom = glutCreateMenu(glut_menu_handler);
    glutAddMenuEntry("Zoom In (Estreitar Janela) [Tecla +]", MENU_ZOOM_IN);
    glutAddMenuEntry("Zoom Out (Ampliar Janela) [Tecla -]", MENU_ZOOM_OUT);
    glutAddMenuEntry("Aumentar Distancia Focal d [Tecla ]]", MENU_FOCAL_INCREASE);
    glutAddMenuEntry("Diminuir Distancia Focal d [Tecla []", MENU_FOCAL_DECREASE);

    glutCreateMenu(glut_menu_handler);
    glutAddSubMenu("Modo de Projecao", submenu_projecao);
    glutAddSubMenu("Presets de Pontos de Fuga", submenu_pontos_fuga);
    glutAddSubMenu("Zoom e Distancia Focal", submenu_zoom);
    glutAddMenuEntry("Limpar Selecao do Pick", MENU_CLEAR_PICK);
    glutAddMenuEntry("Resetar Camera [Tecla R]", MENU_RESET_CAMERA);
    glutAddMenuEntry("Sair [ESC / X]", MENU_EXIT);

    // Associa o menu pop-up ao botao direito do mouse
    glutAttachMenu(GLUT_RIGHT_BUTTON);
}

void print_controls_help() {
    std::cout << "\n====================================================================\n";
    std::cout << "   MOTOR DE RAY CASTING EM C++ (CPU + OpenMP) - PESSOA 1            \n";
    std::cout << "====================================================================\n";
    std::cout << " [MOUSE]\n";
    std::cout << "  - Clique Esquerdo : FUNCAO DE PICK (identifica e destaca objeto)\n";
    std::cout << "  - Clique Direito  : Abre MENU POP-UP interativo do GLUT\n\n";
    std::cout << " [PROJECOES]\n";
    std::cout << "  - Tecla P         : Projecao PERSPECTIVA (obrigatoria)\n";
    std::cout << "  - Tecla O         : Projecao ORTOGRAFICA (bonus)\n";
    std::cout << "  - Tecla B         : Projecao OBLIQUA (bonus)\n";
    std::cout << "  - Tecla C         : Alternar Obliqua entre Cabinet (L=0.5) e Cavaleira (L=1.0)\n\n";
    std::cout << " [PONTOS DE FUGA (No 1o Octante, olhando para (10, 2, 10))]\n";
    std::cout << "  - Tecla 1         : 1 Ponto de Fuga  (Camera frontal paralela a XY)\n";
    std::cout << "  - Tecla 2         : 2 Pontos de Fuga (Camera na mesma altura Y, diagonal XZ)\n";
    std::cout << "  - Tecla 3         : 3 Pontos de Fuga (Camera na diagonal XZ e elevada em Y)\n\n";
    std::cout << " [ZOOM E NAVEGACAO DA CAMERA]\n";
    std::cout << "  - Teclas + / -    : Zoom In / Zoom Out (altera janela xmin..xmax, ymin..ymax)\n";
    std::cout << "  - Teclas ] / [    : Aumentar / Diminuir distancia focal (d)\n";
    std::cout << "  - Teclas W/A/S/D  : Mover camera horizontalmente no 1o octante\n";
    std::cout << "  - Teclas Q / E    : Subir / Descer camera (eixo Y)\n";
    std::cout << "  - Setas Teclado   : Orbitar Eye ao redor de At e inclinar altura Y\n";
    std::cout << "  - Tecla R         : Resetar camera e limpar Pick\n";
    std::cout << "  - Tecla H         : Exibir este resumo de atalhos\n";
    std::cout << "  - Tecla ESC ou X  : Encerrar programa\n";
    std::cout << "====================================================================\n";
}

void cleanup_resources() {
    delete[] g_pixel_buffer;
    g_pixel_buffer = nullptr;
}
