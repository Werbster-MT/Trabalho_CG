#include "glut.h"
#include <iostream>
#include <iomanip>
#include <limits>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <sstream>
#include <cstdio>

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
    MENU_TOGGLE_AMBIENT,
    MENU_TOGGLE_POINT,
    MENU_TOGGLE_DIRECTIONAL,
    MENU_TOGGLE_SPOT,
    MENU_SOLO_SPOT,
    MENU_TOGGLE_SHADOWS,
    MENU_TOGGLE_TEXTURES,
    MENU_ENABLE_ALL_LIGHTS,
    MENU_TOGGLE_AUTO_SPIN_360,
    MENU_CLEAR_PICK,
    MENU_TOGGLE_PANEL,
    MENU_RESET_CAMERA,
    MENU_EXIT
};

// Estado da animacao de Giro 360 graus continuo ao redor de `At`
static bool g_auto_spin_360    = false;
static bool g_spin_timer_armed = false;

static void turntable_timer_callback(int) {
    if (!g_auto_spin_360) {
        g_spin_timer_armed = false;
        return;
    }

    // Gira 4 graus por quadro (90 quadros = volta completa suave de 360 graus)
    g_camera.orbit_horizontal(4.0 * M_PI / 180.0);
    g_picked_row   = -1;
    g_picked_col   = -1;
    g_needs_render = true;
    glutPostRedisplay();

    glutTimerFunc(30, turntable_timer_callback, 0);
}

static void toggle_auto_spin_360() {
    g_auto_spin_360 = !g_auto_spin_360;
    std::cout << "\n>>> [Giro 360 Automatico] "
              << (g_auto_spin_360 ? "ATIVADO (Pressione G novamente para pausar)" : "PAUSADO")
              << "\n";
    if (g_auto_spin_360 && !g_spin_timer_armed) {
        g_spin_timer_armed = true;
        glutTimerFunc(30, turntable_timer_callback, 0);
    } else if (!g_auto_spin_360) {
        g_camera.print_status();
    }
}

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
// Acoplamento do Modelo de Iluminacao de Phong + Shadow Rays (Pessoa 3)
// Integra Luz Ambiente, Luz Pontual, Luz Direcional (bonus), Luz Spot (bonus),
// Materiais (Ka, Kd, Ks, shininess), Texturas `stb_image` e realce do Pick.
// ----------------------------------------------------------------------------
Color trace_ray(const Ray& r, const HittableList& world, int picked_id) {
    return g_lighting.shade_ray(r, world, picked_id);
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

    // Clique dentro do painel (campos / Aplicar / ocultar) nao dispara Pick
    if (panel_handle_mouse(mouseX, mouseY)) {
        glutPostRedisplay();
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
        std::cout << " -> COORDENADAS UV  : (u=" << rec.u << ", v=" << rec.v << ")\n";
        if (rec.mat != nullptr) {
            std::cout << " -> MATERIAL PHONG  : " << rec.mat->name
                      << " (Mat ID #" << rec.mat->material_id << ")\n";
            std::cout << "    Ka=" << rec.mat->ka
                      << " | Kd=" << rec.mat->kd
                      << " | Ks=" << rec.mat->ks
                      << " | shininess=" << rec.mat->shininess
                      << (rec.mat->has_texture() ? " [Textura stb_image]" : "") << "\n";
        }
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
// ============================================================================
// PAINEL VISUAL DE EDICAO DE Eye / At (OpenGL 2D + glutBitmapCharacter)
// ----------------------------------------------------------------------------
// Desenhado POR CIMA do frame buffer, com projecao ortografica 2D temporaria.
// Toda a logica de layout usa coordenadas de JANELA com origem no TOPO esquerdo
// (mesma convencao de mouseX/mouseY do GLUT), assim o hit-test do clique usa
// os mesmos numeros do desenho. Ao desenhar, convertemos y -> (g_nLin - y).
// ============================================================================
bool g_panel_visible = true;

static const int PANEL_X = 10, PANEL_Y = 10, PANEL_W = 224, PANEL_H = 222;
static const int FIELD_COUNT = 6;
static const int FIELD_MAX_CHARS = 12;
static const char* FIELD_LABELS[FIELD_COUNT] = {"Eye X", "Eye Y", "Eye Z", "At X", "At Y", "At Z"};

static std::string g_field_text[FIELD_COUNT]; // texto de cada campo
static int         g_edit_field = -1;         // campo selecionado (-1 = nenhum)
static std::string g_panel_status;            // mensagem de retorno (ok / erro)

static bool in_rect(int mx, int my, int x0, int y0, int x1, int y1) {
    return mx >= x0 && mx <= x1 && my >= y0 && my <= y1;
}

// Retangulos (coordenadas com origem no topo)
static void field_rect(int i, int& x0, int& y0, int& x1, int& y1) {
    x0 = PANEL_X + 64;
    x1 = PANEL_X + PANEL_W - 8;
    y0 = PANEL_Y + 28 + i * 24;
    y1 = y0 + 20;
}
static void apply_rect(int& x0, int& y0, int& x1, int& y1) {
    x0 = PANEL_X + 8;
    x1 = PANEL_X + PANEL_W - 8;
    y0 = PANEL_Y + 28 + FIELD_COUNT * 24 + 4;
    y1 = y0 + 22;
}
static void toggle_rect(int& x0, int& y0, int& x1, int& y1) {
    x0 = PANEL_X + PANEL_W - 24; x1 = PANEL_X + PANEL_W - 6;
    y0 = PANEL_Y + 3;            y1 = PANEL_Y + 19;
}
static void show_button_rect(int& x0, int& y0, int& x1, int& y1) {
    x0 = PANEL_X; x1 = PANEL_X + 76;
    y0 = PANEL_Y; y1 = PANEL_Y + 20;
}

static std::string format_number(double v) {
    std::ostringstream os;
    os << v; // precisao padrao (6 digitos): 19.5, 2.2, -3 ...
    return os.str();
}

void panel_sync_from_camera() {
    g_field_text[0] = format_number(g_camera.eye.x());
    g_field_text[1] = format_number(g_camera.eye.y());
    g_field_text[2] = format_number(g_camera.eye.z());
    g_field_text[3] = format_number(g_camera.at.x());
    g_field_text[4] = format_number(g_camera.at.y());
    g_field_text[5] = format_number(g_camera.at.z());
}

void panel_toggle() {
    g_panel_visible = !g_panel_visible;
    g_edit_field = -1;
    glutPostRedisplay();
}

// Converte os 6 textos para double e aplica na camera via set_eye_at
void panel_apply() {
    double val[FIELD_COUNT];
    for (int i = 0; i < FIELD_COUNT; i++) {
        const char* s = g_field_text[i].c_str();
        char* end = nullptr;
        double d = std::strtod(s, &end);
        // Invalido: vazio, lixo no meio (ex: "1-2", "--") ou nao finito
        if (end == s || *end != '\0' || !std::isfinite(d)) {
            g_panel_status = std::string("Valor invalido em ") + FIELD_LABELS[i];
            std::cout << "[Painel] " << g_panel_status << " (\"" << g_field_text[i] << "\")\n";
            glutPostRedisplay();
            return;
        }
        val[i] = d;
    }

    Point3 eye_new(val[0], val[1], val[2]);
    Point3 at_new(val[3], val[4], val[5]);

    if (!g_camera.set_eye_at(eye_new, at_new, g_camera.up)) {
        g_panel_status = "Rejeitado: Eye = At ou Up nulo";
        std::cout << "[Painel] " << g_panel_status << "\n";
        glutPostRedisplay();
        return;
    }

    g_panel_status = "Camera atualizada";
    std::cout << "\n>>> [Painel] Eye/At aplicados.\n";
    g_camera.print_status();
    g_edit_field   = -1;
    g_picked_row   = -1;
    g_picked_col   = -1;
    g_needs_render = true;
    glutPostRedisplay();
}

// Retorna true se o clique foi consumido pelo painel (nao deve virar Pick)
bool panel_handle_mouse(int mx, int my) {
    int x0, y0, x1, y1;

    if (!g_panel_visible) {
        show_button_rect(x0, y0, x1, y1);
        if (in_rect(mx, my, x0, y0, x1, y1)) {
            panel_toggle();
            return true;
        }
        g_edit_field = -1;
        return false;
    }

    // Clique fora do painel: deseleciona o campo e deixa o Pick agir
    if (!in_rect(mx, my, PANEL_X, PANEL_Y, PANEL_X + PANEL_W, PANEL_Y + PANEL_H)) {
        g_edit_field = -1;
        return false;
    }

    toggle_rect(x0, y0, x1, y1);
    if (in_rect(mx, my, x0, y0, x1, y1)) {
        panel_toggle();
        return true;
    }

    for (int i = 0; i < FIELD_COUNT; i++) {
        field_rect(i, x0, y0, x1, y1);
        if (in_rect(mx, my, x0, y0, x1, y1)) {
            g_edit_field = i;
            return true;
        }
    }

    apply_rect(x0, y0, x1, y1);
    if (in_rect(mx, my, x0, y0, x1, y1)) {
        panel_apply();
        return true;
    }

    g_edit_field = -1; // clique em area vazia do painel
    return true;       // ainda assim nao dispara Pick "atras" do painel
}

// Digitacao no campo selecionado. Retorna true se a tecla foi consumida.
// Enquanto um campo esta selecionado, NENHUM atalho global (1,2,3,P,O,+,-...)
// e executado: as teclas pertencem ao campo de texto.
bool panel_handle_key(unsigned char key) {
    if (!g_panel_visible || g_edit_field < 0) return false;

    std::string& t = g_field_text[g_edit_field];

    if ((key >= '0' && key <= '9') || key == '-' || key == '.') {
        if (static_cast<int>(t.size()) < FIELD_MAX_CHARS) t += static_cast<char>(key);
    } else if (key == 8 || key == 127) {   // Backspace / Delete
        if (!t.empty()) t.pop_back();
    } else if (key == 9) {                 // Tab: proximo campo
        g_edit_field = (g_edit_field + 1) % FIELD_COUNT;
    } else if (key == 13) {                // Enter: aplica
        panel_apply();
    } else if (key == 27) {                // ESC: sai da edicao (nao encerra o programa)
        g_edit_field = -1;
    }
    glutPostRedisplay();
    return true;
}

// ---- Primitivas de desenho 2D (coordenadas com origem no topo) ----
static void ui_rect(int x0, int y0, int x1, int y1, float r, float g, float b, float a, bool filled) {
    glColor4f(r, g, b, a);
    glBegin(filled ? GL_QUADS : GL_LINE_LOOP);
    glVertex2i(x0, g_nLin - y0);
    glVertex2i(x1, g_nLin - y0);
    glVertex2i(x1, g_nLin - y1);
    glVertex2i(x0, g_nLin - y1);
    glEnd();
}

static void ui_text(int x, int y_baseline, const std::string& s, float r, float g, float b) {
    glColor3f(r, g, b);
    glRasterPos2i(x, g_nLin - y_baseline);
    for (char c : s) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, c);
}

void draw_control_panel() {
    // Projecao 2D temporaria (1 unidade = 1 pixel, origem embaixo a esquerda)
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, g_nCol, 0, g_nLin, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    int x0, y0, x1, y1;

    if (!g_panel_visible) {
        show_button_rect(x0, y0, x1, y1);
        ui_rect(x0, y0, x1, y1, 0.05f, 0.05f, 0.1f, 0.75f, true);
        ui_rect(x0, y0, x1, y1, 0.9f, 0.9f, 0.9f, 1.0f, false);
        ui_text(x0 + 8, y0 + 14, "Painel [F]", 1.0f, 1.0f, 1.0f);
    } else {
        // Fundo e borda
        ui_rect(PANEL_X, PANEL_Y, PANEL_X + PANEL_W, PANEL_Y + PANEL_H, 0.05f, 0.05f, 0.12f, 0.80f, true);
        ui_rect(PANEL_X, PANEL_Y, PANEL_X + PANEL_W, PANEL_Y + PANEL_H, 0.9f, 0.9f, 0.9f, 1.0f, false);

        // Titulo + botao ocultar
        ui_text(PANEL_X + 8, PANEL_Y + 16, "Camera (Eye / At)", 1.0f, 0.85f, 0.2f);
        toggle_rect(x0, y0, x1, y1);
        ui_rect(x0, y0, x1, y1, 0.35f, 0.1f, 0.1f, 1.0f, true);
        ui_rect(x0, y0, x1, y1, 0.9f, 0.9f, 0.9f, 1.0f, false);
        ui_text(x0 + 6, y0 + 13, "-", 1.0f, 1.0f, 1.0f);

        // 6 campos editaveis
        for (int i = 0; i < FIELD_COUNT; i++) {
            field_rect(i, x0, y0, x1, y1);
            bool sel = (i == g_edit_field);
            ui_text(PANEL_X + 8, y0 + 15, FIELD_LABELS[i], 0.9f, 0.9f, 0.9f);
            ui_rect(x0, y0, x1, y1, sel ? 0.15f : 0.0f, sel ? 0.25f : 0.0f, sel ? 0.45f : 0.0f, 1.0f, true);
            ui_rect(x0, y0, x1, y1, sel ? 1.0f : 0.6f, sel ? 0.85f : 0.6f, sel ? 0.2f : 0.6f, 1.0f, false);
            ui_text(x0 + 5, y0 + 15, g_field_text[i] + (sel ? "_" : ""), 1.0f, 1.0f, 1.0f);
        }

        // Botao Aplicar
        apply_rect(x0, y0, x1, y1);
        ui_rect(x0, y0, x1, y1, 0.1f, 0.4f, 0.15f, 1.0f, true);
        ui_rect(x0, y0, x1, y1, 0.9f, 0.9f, 0.9f, 1.0f, false);
        ui_text(x0 + 70, y0 + 15, "Aplicar", 1.0f, 1.0f, 1.0f);

        // Status
        if (!g_panel_status.empty()) {
            bool err = (g_panel_status != "Camera atualizada");
            ui_text(PANEL_X + 8, y1 + 16, g_panel_status,
                    err ? 1.0f : 0.4f, err ? 0.45f : 1.0f, err ? 0.45f : 0.5f);
        }
    }

    glDisable(GL_BLEND);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void display_callback() {
    if (g_needs_render) {
        render_raycasting();
        g_needs_render = false;
        // A camera pode ter mudado (teclado/menu/preset): atualiza os campos
        // do painel, exceto se o usuario estiver digitando neles.
        if (g_edit_field < 0) panel_sync_from_camera();
    }

    glClear(GL_COLOR_BUFFER_BIT);
    glRasterPos2i(0, 0);
    glDrawPixels(g_nCol, g_nLin, GL_RGB, GL_UNSIGNED_BYTE, g_pixel_buffer);
    draw_control_panel(); // painel 2D por cima da cena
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
    // Se um campo do painel esta selecionado, a tecla e digitacao, nao atalho
    if (panel_handle_key(key)) return;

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
            g_auto_spin_360 = false;
            g_camera.preset_1_ponto_fuga();
            std::cout << "\n>>> [Preset 1] 1 PONTO DE FUGA (Camera paralela a face frontal XY)\n";
            g_camera.print_status();
            break;
        case '2':
            g_auto_spin_360 = false;
            g_camera.preset_2_pontos_fuga();
            std::cout << "\n>>> [Preset 2] 2 PONTOS DE FUGA (Camera na mesma altura Y, olhando na diagonal XZ)\n";
            g_camera.print_status();
            break;
        case '3':
            g_auto_spin_360 = false;
            g_camera.preset_3_pontos_fuga();
            std::cout << "\n>>> [Preset 3] 3 PONTOS DE FUGA (Camera na diagonal XZ e inclinada em Y)\n";
            g_camera.print_status();
            break;

        // --- Giro 360 Graus Continuo Automatico (Tecla G) ---
        case 'g':
        case 'G':
            toggle_auto_spin_360();
            return;

        // --- Controle Ao Vivo das Fontes de Luz, Sombras e Texturas (Pessoa 3) ---
        case '4':
            g_lighting.enable_ambient = !g_lighting.enable_ambient;
            std::cout << "\n>>> [Luz Ambiente] " << (g_lighting.enable_ambient ? "LIGADA" : "DESLIGADA") << "\n";
            g_lighting.print_status();
            break;
        case '5':
            g_lighting.enable_point = !g_lighting.enable_point;
            std::cout << "\n>>> [Luz Pontual] " << (g_lighting.enable_point ? "LIGADA" : "DESLIGADA") << "\n";
            g_lighting.print_status();
            break;
        case '6':
            g_lighting.enable_directional = !g_lighting.enable_directional;
            std::cout << "\n>>> [Luz Direcional - Bonus] " << (g_lighting.enable_directional ? "LIGADA" : "DESLIGADA") << "\n";
            g_lighting.print_status();
            break;
        case '7':
            g_lighting.enable_spot = !g_lighting.enable_spot;
            std::cout << "\n>>> [Luz Spot - Bonus] " << (g_lighting.enable_spot ? "LIGADA" : "DESLIGADA") << "\n";
            g_lighting.print_status();
            break;
        case '8':
            g_lighting.enable_shadows = !g_lighting.enable_shadows;
            std::cout << "\n>>> [Sombras / Shadow Rays] " << (g_lighting.enable_shadows ? "ATIVADAS" : "DESATIVADAS") << "\n";
            g_lighting.print_status();
            break;
        case '9':
            g_lighting.enable_textures = !g_lighting.enable_textures;
            std::cout << "\n>>> [Texturas stb_image] " << (g_lighting.enable_textures ? "ATIVADAS" : "DESATIVADAS") << "\n";
            g_lighting.print_status();
            break;
        case '0':
        case 'l':
        case 'L':
            g_lighting.reset_toggles();
            std::cout << "\n>>> Todas as fontes de luz, sombras e texturas foram REATIVADAS.\n";
            g_lighting.print_status();
            break;

        // --- Reset e Ajuda ---
        case 'r':
        case 'R':
            g_auto_spin_360 = false;
            g_camera.reset();
            g_picked_object_id = -1;
            std::cout << "\n>>> Camera resetada para a configuracao inicial.\n";
            g_camera.print_status();
            break;
        case 'h':
        case 'H':
            print_controls_help();
            return;
        case 'f':
        case 'F':
            panel_toggle();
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
        case MENU_TOGGLE_AMBIENT:
            keyboard_callback('4', 0, 0);
            break;
        case MENU_TOGGLE_POINT:
            keyboard_callback('5', 0, 0);
            break;
        case MENU_TOGGLE_DIRECTIONAL:
            keyboard_callback('6', 0, 0);
            break;
        case MENU_TOGGLE_SPOT:
            keyboard_callback('7', 0, 0);
            break;
        case MENU_SOLO_SPOT:
            g_lighting.enable_ambient     = true;
            g_lighting.enable_point       = false;
            g_lighting.enable_directional = false;
            g_lighting.enable_spot        = true;
            std::cout << "\n>>> [Menu] Modo Solo: Holofote Spot + Ambiente (destaque conico central).\n";
            g_lighting.print_status();
            g_needs_render = true;
            glutPostRedisplay();
            break;
        case MENU_TOGGLE_SHADOWS:
            keyboard_callback('8', 0, 0);
            break;
        case MENU_TOGGLE_TEXTURES:
            keyboard_callback('9', 0, 0);
            break;
        case MENU_ENABLE_ALL_LIGHTS:
            keyboard_callback('L', 0, 0);
            break;
        case MENU_TOGGLE_AUTO_SPIN_360:
            toggle_auto_spin_360();
            break;
        case MENU_CLEAR_PICK:
            g_picked_object_id = -1;
            g_picked_row       = -1;
            g_picked_col       = -1;
            g_needs_render     = true;
            glutPostRedisplay();
            break;
        case MENU_TOGGLE_PANEL:
            panel_toggle();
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

    int submenu_luzes = glutCreateMenu(glut_menu_handler);
    glutAddMenuEntry("Ligar/Desligar Luz Ambiente [Tecla 4]", MENU_TOGGLE_AMBIENT);
    glutAddMenuEntry("Ligar/Desligar Luz Pontual [Tecla 5]", MENU_TOGGLE_POINT);
    glutAddMenuEntry("Ligar/Desligar Luz Direcional (Bonus) [Tecla 6]", MENU_TOGGLE_DIRECTIONAL);
    glutAddMenuEntry("Ligar/Desligar Luz Spot (Bonus) [Tecla 7]", MENU_TOGGLE_SPOT);
    glutAddMenuEntry("Modo Solo: Destacar Apenas Luz Spot Central", MENU_SOLO_SPOT);
    glutAddMenuEntry("Ligar/Desligar Sombras (Shadow Rays) [Tecla 8]", MENU_TOGGLE_SHADOWS);
    glutAddMenuEntry("Ligar/Desligar Texturas (stb_image) [Tecla 9]", MENU_TOGGLE_TEXTURES);
    glutAddMenuEntry("Reativar Todas as Luzes e Efeitos [Tecla L / 0]", MENU_ENABLE_ALL_LIGHTS);

    glutCreateMenu(glut_menu_handler);
    glutAddSubMenu("Modo de Projecao", submenu_projecao);
    glutAddSubMenu("Presets de Pontos de Fuga", submenu_pontos_fuga);
    glutAddSubMenu("Iluminacao Phong, Sombras e Texturas", submenu_luzes);
    glutAddSubMenu("Zoom e Distancia Focal", submenu_zoom);
    glutAddMenuEntry("Iniciar/Pausar Giro 360 Automatico [Tecla G]", MENU_TOGGLE_AUTO_SPIN_360);
    glutAddMenuEntry("Limpar Selecao do Pick", MENU_CLEAR_PICK);
    glutAddMenuEntry("Mostrar/Ocultar Painel Eye-At [Tecla F]", MENU_TOGGLE_PANEL);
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
    std::cout << " [ILUMINACAO DE PHONG, SOMBRAS E TEXTURAS (Pessoa 3)]\n";
    std::cout << "  - Tecla 4         : Ligar / Desligar LUZ AMBIENTE\n";
    std::cout << "  - Tecla 5         : Ligar / Desligar LUZ PONTUAL\n";
    std::cout << "  - Tecla 6         : Ligar / Desligar LUZ DIRECIONAL (bonus)\n";
    std::cout << "  - Tecla 7         : Ligar / Desligar LUZ SPOT (bonus)\n";
    std::cout << "  - Tecla 8         : Ligar / Desligar SOMBRAS (Shadow Rays)\n";
    std::cout << "  - Tecla 9         : Ligar / Desligar TEXTURAS (stb_image)\n";
    std::cout << "  - Tecla L ou 0    : Reativar todas as luzes, sombras e texturas\n\n";
    std::cout << " [ZOOM E NAVEGACAO DA CAMERA]\n";
    std::cout << "  - Teclas + / -    : Zoom In / Zoom Out (altera janela xmin..xmax, ymin..ymax)\n";
    std::cout << "  - Teclas ] / [    : Aumentar / Diminuir distancia focal (d)\n";
    std::cout << "  - Teclas W/A/S/D  : Mover camera horizontalmente no 1o octante\n";
    std::cout << "  - Teclas Q / E    : Subir / Descer camera (eixo Y)\n";
    std::cout << "  - Setas Teclado   : Orbitar 360 graus ao redor de At (<- / ->) e altura Y\n";
    std::cout << "  - Tecla G         : Iniciar / Pausar GIRO 360 GRAUS automatico\n";
    std::cout << "  - Tecla R         : Resetar camera e limpar Pick\n";
    std::cout << "  - Tecla F         : Mostrar/ocultar painel Eye/At (clique no campo, digite, Tab/Enter/Aplicar)\n";
    std::cout << "  - Tecla H         : Exibir este resumo de atalhos\n";
    std::cout << "  - Tecla ESC ou X  : Encerrar programa\n";
    std::cout << "====================================================================\n";
}

void cleanup_resources() {
    delete[] g_pixel_buffer;
    g_pixel_buffer = nullptr;
}
