#include "glut.h"
#include "../transform/operations.h"
#include "../cenario/cenario.h"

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
// Modulo: src/app/glut.cpp
// Implementacao do Loop de Ray Casting na CPU com OpenMP, Frame Buffer OpenGL,
// Funcao de Pick com destaque visual e exibicao completa na interface,
// Painel Lateral Direito com Scroll (Abas: Camera, Objeto Pick e Iluminacao),
// Botao Resetar Todo Cenario, Teclado e Menu Pop-up GLUT.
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
    // Atalhos de manipulacao ao vivo do Objeto Selecionado via Pick
    MENU_OBJ_MOVE_PX,
    MENU_OBJ_MOVE_NX,
    MENU_OBJ_MOVE_PZ,
    MENU_OBJ_MOVE_NZ,
    MENU_OBJ_ROT_Y30,
    MENU_OBJ_ROT_X30,
    MENU_OBJ_ROT_ARB30,
    MENU_OBJ_SCALE_UP,
    MENU_OBJ_SCALE_DN,
    MENU_OBJ_MIRROR_X10,
    MENU_OBJ_MIRROR_Z10,
    MENU_OBJ_MIRROR_INC,
    MENU_OBJ_UNDO,
    MENU_OBJ_RESET,
    MENU_CLEAR_PICK,
    MENU_TOGGLE_PANEL,
    MENU_RESET_CAMERA,
    MENU_RESET_ALL_SCENE,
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
// ----------------------------------------------------------------------------
void write_pixel(int row, int col, const Color& pixel_color) {
    if (row < 0 || row >= g_nLin || col < 0 || col >= g_nCol) return;

    int index = (row * g_nCol + col) * 3;
    g_pixel_buffer[index]     = static_cast<GLubyte>(255.999 * clamp_val(pixel_color.r(), 0.0, 1.0));
    g_pixel_buffer[index + 1] = static_cast<GLubyte>(255.999 * clamp_val(pixel_color.g(), 0.0, 1.0));
    g_pixel_buffer[index + 2] = static_cast<GLubyte>(255.999 * clamp_val(pixel_color.b(), 0.0, 1.0));
}

// ----------------------------------------------------------------------------
// Acoplamento do Modelo de Iluminacao de Phong + Shadow Rays
// ----------------------------------------------------------------------------
Color trace_ray(const Ray& r, const HittableList& world, int picked_id) {
    return g_lighting.shade_ray(r, world, picked_id);
}

// ----------------------------------------------------------------------------
// Desenha uma mira (crosshair) vermelha sobre o ultimo pixel clicado no Pick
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
// LOOP PRINCIPAL DE RAY CASTING PARALELIZADO COM OPENMP
// Thread-safe: apenas leituras const em g_camera/g_world/g_lighting;
// cada thread escreve exclusivamente em suas proprias linhas de g_pixel_buffer.
// ----------------------------------------------------------------------------
void render_raycasting() {
    if (g_pixel_buffer == nullptr) {
        g_pixel_buffer = new GLubyte[g_nCol * g_nLin * 3];
    }

    #pragma omp parallel for schedule(dynamic, 8)
    for (int row = 0; row < g_nLin; row++) {
        for (int col = 0; col < g_nCol; col++) {
            Ray r = g_camera.get_ray(row, col, g_nCol, g_nLin);
            Color pixel_color = trace_ray(r, g_world, g_picked_object_id);
            write_pixel(row, col, pixel_color);
        }
    }

    if (g_picked_object_id != -1) {
        draw_pick_crosshair(g_picked_row, g_picked_col);
    }
}

// ============================================================================
// PAINEL LATERAL DIREITO EM OPENGL 2D / GLUT (3 ABAS + SCROLL + RESET CENA)
// ----------------------------------------------------------------------------
// Dimensoes:
//   - Cena 3D (esquerda)  : g_nCol x g_nLin (600x600 inicial, minimo 500x500)
//   - Painel (direita)    : SIDEBAR_WIDTH (360 px) x g_win_h (600 px inicial)
//   - Janela total        : 960 x 600 px com painel aberto
// Abas:
//   0 [Camera]            : Eye, At, Up, d, xmin..ymax, Zoom, Projecoes/Presets
//   1 [Objeto (Pick)]     : TODAS as informacoes do Pick + Translacao, Pivo,
//                           Rotacao, Escala, Espelho, Validacao 1o Octante
//   2 [Iluminacao]        : Checkboxes de Ambiente, Pontual, Direcional, Spot,
//                           Sombras, Texturas + Modos rapidos + Dados das luzes
// Rodape fixo             : Botao "Resetar Todo Cenario", status e dimensoes.
// ============================================================================
bool g_panel_visible = true;

namespace {

enum PanelTab   { PTAB_CAMERA = 0, PTAB_OBJECT = 1, PTAB_LIGHTING = 2, PTAB_COUNT = 3 };
enum MoveMode   { MOVE_RELATIVE = 0, MOVE_TARGET = 1 };
enum PivotMode  { PIV_OBJ_CENTER = 0, PIV_ALTAR = 1, PIV_CUSTOM = 2 };
enum AxisMode   { AXIS_X = 0, AXIS_Y = 1, AXIS_Z = 2, AXIS_ARB = 3 };
enum MirrorMode { MIR_X10 = 0, MIR_Z10 = 1, MIR_INCLINED = 2, MIR_CUSTOM = 3 };

enum FieldId {
    // Aba Camera (14 campos)
    F_EYE_X = 0, F_EYE_Y, F_EYE_Z,
    F_AT_X,  F_AT_Y,  F_AT_Z,
    F_UP_X,  F_UP_Y,  F_UP_Z,
    F_CAM_D,
    F_CAM_XMIN, F_CAM_XMAX,
    F_CAM_YMIN, F_CAM_YMAX,
    // Aba Objeto (19 campos)
    F_MOV_X, F_MOV_Y, F_MOV_Z,
    F_PIV_X, F_PIV_Y, F_PIV_Z,
    F_ROT_UX, F_ROT_UY, F_ROT_UZ, F_ROT_ANG,
    F_SC_X,  F_SC_Y,  F_SC_Z,
    F_MIR_PX, F_MIR_PY, F_MIR_PZ,
    F_MIR_NX, F_MIR_NY, F_MIR_NZ,
    F_COUNT
};

// Dados completos capturados no ultimo clique do Pick para exibicao na UI
struct PickDetails {
    bool        valid           = false;
    int         mouse_x         = 0;
    int         mouse_y         = 0;
    int         col             = 0;
    int         row             = 0;
    int         object_id       = -1;
    std::string object_name     = "";
    ObjectType  object_type     = ObjectType::Unknown;
    double      t_hit           = 0.0;
    Point3      hit_point       = Point3(0.0, 0.0, 0.0);
    Vec3        hit_normal      = Vec3(0.0, 1.0, 0.0);
    double      u               = 0.0;
    double      v               = 0.0;
    bool        hit_in_octant   = true;
    bool        has_material    = false;
    int         material_id     = -1;
    std::string material_name   = "";
    Color       ka              = Color(0.0, 0.0, 0.0);
    Color       kd              = Color(0.0, 0.0, 0.0);
    Color       ks              = Color(0.0, 0.0, 0.0);
    double      shininess       = 32.0;
    bool        has_texture     = false;
};

struct PanelState {
    bool        inited                = false;
    int         active_tab            = PTAB_CAMERA;
    int         move_mode             = MOVE_RELATIVE;
    int         pivot_mode            = PIV_OBJ_CENTER;
    int         axis_mode             = AXIS_Y;
    int         mirror_mode           = MIR_X10;
    int         edit_field            = -1;
    int         scroll_y[PTAB_COUNT]  = {0, 0, 0};
    int         content_h[PTAB_COUNT] = {0, 0, 0};
    bool        dragging_scrollbar    = false;
    std::string text[F_COUNT];
    std::string status                = "Pronto. Clique na cena para Pick.";
    int         status_kind           = 0; // 0=info, 1=ok, 2=erro/bloqueio

    PickDetails pick;

    // Snapshot para o botao Desfazer da ultima transformacao valida
    int         undo_obj_id           = -1;
    Mat4        undo_dyn_M            = Mat4::identity();
    bool        has_undo              = false;
};

PanelState g_ps;

std::string fmt_n(double v, int prec = 2) {
    if (std::fabs(v) < 1e-9) v = 0.0;
    std::ostringstream os;
    os << std::fixed << std::setprecision(prec) << v;
    std::string s = os.str();
    auto p = s.find('.');
    if (p != std::string::npos) {
        while (s.size() > p + 2 && s.back() == '0') s.pop_back();
    }
    return s;
}

std::string fmt2(double v) { return fmt_n(v, 2); }

std::string fmt_vec(const Vec3& v, int prec = 2) {
    return "(" + fmt_n(v.x(), prec) + ", " + fmt_n(v.y(), prec) + ", " + fmt_n(v.z(), prec) + ")";
}

bool parse_d(const std::string& str, double& out) {
    if (str.empty()) return false;
    const char* s = str.c_str();
    char* end = nullptr;
    double v = std::strtod(s, &end);
    if (end == s || *end != '\0' || !std::isfinite(v)) return false;
    out = v;
    return true;
}

void set_panel_status(const std::string& msg, int kind) {
    g_ps.status = msg;
    g_ps.status_kind = kind;
}

std::string clip_str(const std::string& s, std::size_t max_len) {
    if (s.size() <= max_len) return s;
    if (max_len <= 3) return s.substr(0, max_len);
    return s.substr(0, max_len - 3) + "...";
}

void sync_pivot_fields(const std::shared_ptr<TransformedObject>& tr) {
    if (g_ps.pivot_mode == PIV_ALTAR) {
        g_ps.text[F_PIV_X] = "10.0";
        g_ps.text[F_PIV_Y] = "0.2";
        g_ps.text[F_PIV_Z] = "10.0";
    } else if (g_ps.pivot_mode == PIV_OBJ_CENTER && tr) {
        Point3 c = tr->current_center();
        g_ps.text[F_PIV_X] = fmt2(c.x());
        g_ps.text[F_PIV_Y] = fmt2(c.y());
        g_ps.text[F_PIV_Z] = fmt2(c.z());
    }
}

void sync_axis_fields() {
    if (g_ps.axis_mode == AXIS_X) {
        g_ps.text[F_ROT_UX] = "1.0"; g_ps.text[F_ROT_UY] = "0.0"; g_ps.text[F_ROT_UZ] = "0.0";
    } else if (g_ps.axis_mode == AXIS_Y) {
        g_ps.text[F_ROT_UX] = "0.0"; g_ps.text[F_ROT_UY] = "1.0"; g_ps.text[F_ROT_UZ] = "0.0";
    } else if (g_ps.axis_mode == AXIS_Z) {
        g_ps.text[F_ROT_UX] = "0.0"; g_ps.text[F_ROT_UY] = "0.0"; g_ps.text[F_ROT_UZ] = "1.0";
    }
}

void sync_mirror_fields() {
    if (g_ps.mirror_mode == MIR_X10) {
        g_ps.text[F_MIR_PX] = "10.0"; g_ps.text[F_MIR_PY] = "2.0"; g_ps.text[F_MIR_PZ] = "10.0";
        g_ps.text[F_MIR_NX] = "1.0";  g_ps.text[F_MIR_NY] = "0.0"; g_ps.text[F_MIR_NZ] = "0.0";
    } else if (g_ps.mirror_mode == MIR_Z10) {
        g_ps.text[F_MIR_PX] = "10.0"; g_ps.text[F_MIR_PY] = "2.0"; g_ps.text[F_MIR_PZ] = "10.0";
        g_ps.text[F_MIR_NX] = "0.0";  g_ps.text[F_MIR_NY] = "0.0"; g_ps.text[F_MIR_NZ] = "1.0";
    } else if (g_ps.mirror_mode == MIR_INCLINED) {
        g_ps.text[F_MIR_PX] = "10.0"; g_ps.text[F_MIR_PY] = "2.0"; g_ps.text[F_MIR_PZ] = "10.0";
        g_ps.text[F_MIR_NX] = "1.0";  g_ps.text[F_MIR_NY] = "-0.15"; g_ps.text[F_MIR_NZ] = "-1.0";
    }
}

void ensure_panel_init() {
    if (g_ps.inited) return;
    g_ps.inited = true;

    g_ps.text[F_MOV_X]   = "1.0";  g_ps.text[F_MOV_Y]   = "0.0";  g_ps.text[F_MOV_Z]   = "0.0";
    g_ps.text[F_PIV_X]   = "10.0"; g_ps.text[F_PIV_Y]   = "2.0";  g_ps.text[F_PIV_Z]   = "10.0";
    g_ps.text[F_ROT_ANG] = "30.0";
    g_ps.text[F_SC_X]    = "1.2";  g_ps.text[F_SC_Y]    = "1.2";  g_ps.text[F_SC_Z]    = "1.2";
    sync_axis_fields();
    sync_mirror_fields();
    panel_sync_from_camera();
}

// ----------------------------------------------------------------------------
// Aplicacao de Transformacao Dinamica com VALIDACAO OBRIGATORIA DO 1o OCTANTE
// ----------------------------------------------------------------------------
bool apply_live_transform_checked(const std::shared_ptr<TransformedObject>& tr,
                                  const Mat4& op,
                                  const std::string& op_name) {
    if (!tr) {
        set_panel_status("Selecione um objeto via Pick primeiro.", 2);
        return false;
    }

    Mat4 prev_dyn = tr->dynamic_M;
    if (!tr->apply_dynamic_transform(op)) {
        set_panel_status("Erro: matriz singular (ex: escala 0).", 2);
        std::cout << "  [Erro Transformacao] Matriz singular rejeitada no Obj #" << tr->id() << "\n";
        return false;
    }

    Point3 bmin, bmax;
    bool in_first_octant = true;
    Cenario::compute_object_bounds(tr, bmin, bmax, in_first_octant);

    if (!in_first_octant) {
        tr->set_dynamic_transform(prev_dyn);
        std::cout << "\n  [BLOQUEADO - Regra do 1o Octante] " << op_name
                  << " no Obj #" << tr->id() << " (" << tr->name() << ")\n"
                  << "    A operacao geraria coordenadas <= 0: min=" << bmin
                  << ", max=" << bmax << ". Transformacao revertida!\n";
        set_panel_status("BLOQUEADO: sairia do 1o Octante (min<=0)!", 2);
        glutPostRedisplay();
        return false;
    }

    g_ps.undo_obj_id = tr->id();
    g_ps.undo_dyn_M  = prev_dyn;
    g_ps.has_undo    = true;

    sync_pivot_fields(tr);
    if (g_ps.move_mode == MOVE_TARGET) {
        Point3 c = tr->current_center();
        g_ps.text[F_MOV_X] = fmt2(c.x());
        g_ps.text[F_MOV_Y] = fmt2(c.y());
        g_ps.text[F_MOV_Z] = fmt2(c.z());
    }

    std::cout << "\n>>> [Ao Vivo Obj #" << tr->id() << "] " << op_name << " aplicada!\n"
              << "    Centro atual=" << tr->current_center()
              << " | Limites=" << bmin << " .. " << bmax << " [OK: 1o Octante]\n";
    set_panel_status(op_name + " OK [1o Octante]", 1);

    g_picked_row   = -1;
    g_picked_col   = -1;
    g_needs_render = true;
    glutPostRedisplay();
    return true;
}

bool get_selected_pivot(const std::shared_ptr<TransformedObject>& tr, Point3& out_pivot) {
    if (g_ps.pivot_mode == PIV_OBJ_CENTER) {
        out_pivot = tr->current_center();
        return true;
    }
    if (g_ps.pivot_mode == PIV_ALTAR) {
        out_pivot = Point3(10.0, 0.2, 10.0);
        return true;
    }
    double px, py, pz;
    if (!parse_d(g_ps.text[F_PIV_X], px) ||
        !parse_d(g_ps.text[F_PIV_Y], py) ||
        !parse_d(g_ps.text[F_PIV_Z], pz)) {
        set_panel_status("Erro: Pivo Custom (pX,pY,pZ) invalido.", 2);
        return false;
    }
    out_pivot = Point3(px, py, pz);
    return true;
}

void do_apply_translation() {
    auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);
    if (!tr) { set_panel_status("Clique em um objeto (Pick) primeiro.", 2); return; }

    double x, y, z;
    if (!parse_d(g_ps.text[F_MOV_X], x) ||
        !parse_d(g_ps.text[F_MOV_Y], y) ||
        !parse_d(g_ps.text[F_MOV_Z], z)) {
        set_panel_status("Erro: valores de translacao invalidos.", 2);
        return;
    }

    Vec3 delta(x, y, z);
    std::string label = "Translacao d(" + fmt2(x) + "," + fmt2(y) + "," + fmt2(z) + ")";
    if (g_ps.move_mode == MOVE_TARGET) {
        delta = Point3(x, y, z) - tr->current_center();
        label = "Mover p/ (" + fmt2(x) + "," + fmt2(y) + "," + fmt2(z) + ")";
    }
    apply_live_transform_checked(tr, Mat4::translation(delta), label);
}

void do_apply_rotation() {
    auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);
    if (!tr) { set_panel_status("Clique em um objeto (Pick) primeiro.", 2); return; }

    double ux, uy, uz, ang;
    if (!parse_d(g_ps.text[F_ROT_UX], ux) ||
        !parse_d(g_ps.text[F_ROT_UY], uy) ||
        !parse_d(g_ps.text[F_ROT_UZ], uz) ||
        !parse_d(g_ps.text[F_ROT_ANG], ang)) {
        set_panel_status("Erro: eixo (uX,uY,uZ) ou angulo invalido.", 2);
        return;
    }
    Vec3 axis(ux, uy, uz);
    if (axis.length_squared() < 1e-12) {
        set_panel_status("Erro: vetor de eixo nao pode ser nulo.", 2);
        return;
    }
    Point3 pivot;
    if (!get_selected_pivot(tr, pivot)) return;

    Mat4 op = Transform::around_pivot(pivot, Mat4::rotation_axis(axis, deg_to_rad(ang)));
    apply_live_transform_checked(tr, op, "Rotacao " + fmt2(ang) + "deg");
}

void do_apply_scale() {
    auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);
    if (!tr) { set_panel_status("Clique em um objeto (Pick) primeiro.", 2); return; }

    double sx, sy, sz;
    if (!parse_d(g_ps.text[F_SC_X], sx) ||
        !parse_d(g_ps.text[F_SC_Y], sy) ||
        !parse_d(g_ps.text[F_SC_Z], sz)) {
        set_panel_status("Erro: fatores de escala (sX,sY,sZ) invalidos.", 2);
        return;
    }
    if (std::fabs(sx) < 1e-4 || std::fabs(sy) < 1e-4 || std::fabs(sz) < 1e-4) {
        set_panel_status("Erro: escala nao pode ser zero.", 2);
        return;
    }
    Point3 pivot;
    if (!get_selected_pivot(tr, pivot)) return;

    Mat4 op = Transform::around_pivot(pivot, Mat4::scale(sx, sy, sz));
    apply_live_transform_checked(tr, op, "Escala (" + fmt2(sx) + "," + fmt2(sy) + "," + fmt2(sz) + ")");
}

void do_apply_mirror() {
    auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);
    if (!tr) { set_panel_status("Clique em um objeto (Pick) primeiro.", 2); return; }

    double px, py, pz, nx, ny, nz;
    if (!parse_d(g_ps.text[F_MIR_PX], px) ||
        !parse_d(g_ps.text[F_MIR_PY], py) ||
        !parse_d(g_ps.text[F_MIR_PZ], pz) ||
        !parse_d(g_ps.text[F_MIR_NX], nx) ||
        !parse_d(g_ps.text[F_MIR_NY], ny) ||
        !parse_d(g_ps.text[F_MIR_NZ], nz)) {
        set_panel_status("Erro: P0 ou normal N do plano invalidos.", 2);
        return;
    }
    Vec3 normal(nx, ny, nz);
    if (normal.length_squared() < 1e-12) {
        set_panel_status("Erro: normal do plano de espelho nula.", 2);
        return;
    }

    Mat4 op = Mat4::reflection(Point3(px, py, pz), normal);
    apply_live_transform_checked(tr, op, "Espelho Householder");
}

void do_undo_object() {
    if (!g_ps.has_undo) {
        set_panel_status("Nada para desfazer.", 0);
        return;
    }
    auto tr = Cenario::find_object_by_id(g_world, g_ps.undo_obj_id);
    if (!tr) return;
    tr->set_dynamic_transform(g_ps.undo_dyn_M);
    g_ps.has_undo = false;
    sync_pivot_fields(tr);
    std::cout << "\n>>> [Desfazer Obj #" << tr->id() << "] Ultima transformacao revertida.\n";
    set_panel_status("Desfeito no Obj #" + std::to_string(tr->id()), 1);
    g_picked_row = -1; g_picked_col = -1;
    g_needs_render = true;
    glutPostRedisplay();
}

void do_reset_object() {
    auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);
    if (!tr) { set_panel_status("Nenhum objeto selecionado.", 2); return; }
    tr->reset_dynamic_transform();
    if (g_ps.undo_obj_id == tr->id()) g_ps.has_undo = false;
    sync_pivot_fields(tr);
    if (g_ps.move_mode == MOVE_TARGET) {
        Point3 c = tr->current_center();
        g_ps.text[F_MOV_X] = fmt2(c.x());
        g_ps.text[F_MOV_Y] = fmt2(c.y());
        g_ps.text[F_MOV_Z] = fmt2(c.z());
    }
    std::cout << "\n>>> [Reset Obj #" << tr->id() << "] Transformacao original restaurada.\n";
    set_panel_status("Obj #" + std::to_string(tr->id()) + " resetado.", 1);
    g_picked_row = -1; g_picked_col = -1;
    g_needs_render = true;
    glutPostRedisplay();
}

// ----------------------------------------------------------------------------
// Primitivas 2D OpenGL e Builder Unificado com Suporte a Scroll (glScissor)
// ----------------------------------------------------------------------------
inline bool in_box(int mx, int my, int x, int y, int w, int h) {
    return mx >= x && mx <= (x + w) && my >= y && my <= (y + h);
}

void draw_quad(int x, int y, int w, int h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2i(x,     g_win_h - y);
    glVertex2i(x + w, g_win_h - y);
    glVertex2i(x + w, g_win_h - (y + h));
    glVertex2i(x,     g_win_h - (y + h));
    glEnd();
}

void draw_outline(int x, int y, int w, int h, float r, float g, float b) {
    glColor4f(r, g, b, 1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2i(x,     g_win_h - y);
    glVertex2i(x + w, g_win_h - y);
    glVertex2i(x + w, g_win_h - (y + h));
    glVertex2i(x,     g_win_h - (y + h));
    glEnd();
}

void draw_txt(int x, int y_base, const std::string& s, float r, float g, float b,
              void* font = GLUT_BITMAP_HELVETICA_12) {
    if (y_base < -16 || y_base > g_win_h + 16) return;
    glColor3f(r, g, b);
    glRasterPos2i(x, g_win_h - y_base);
    for (char c : s) glutBitmapCharacter(font, c);
}

enum PassKind { P_DRAW, P_CLICK, P_DRAG };

struct PanelPass {
    PassKind kind;
    int      mx, my;
    int      clip_top, clip_bot;
    bool     consumed = false;

    bool visible_in_clip(int y, int h) const {
        return (y + h) >= clip_top && y <= clip_bot;
    }

    bool can_hit(int x, int y, int w, int h, bool clipped = true) const {
        if (clipped && (my < clip_top || my > clip_bot)) return false;
        return in_box(mx, my, x, y, w, h);
    }

    bool btn(int x, int y, int w, int h, const std::string& lbl,
             float r, float g, float b, bool active = false, bool clipped = true) {
        if (kind == P_CLICK) {
            if (can_hit(x, y, w, h, clipped)) {
                consumed = true;
                g_ps.edit_field = -1;
                return true;
            }
            return false;
        }
        if (kind == P_DRAW && (!clipped || visible_in_clip(y, h))) {
            draw_quad(x, y, w, h, active ? r + 0.14f : r, active ? g + 0.18f : g, active ? b + 0.22f : b, 0.98f);
            draw_outline(x, y, w, h, active ? 1.0f : 0.56f, active ? 0.85f : 0.62f, active ? 0.24f : 0.72f);
            void* font = (static_cast<int>(lbl.size()) * 6 > w - 6) ? GLUT_BITMAP_HELVETICA_10 : GLUT_BITMAP_HELVETICA_12;
            int char_w = (font == GLUT_BITMAP_HELVETICA_10) ? 5 : 6;
            int tw = static_cast<int>(lbl.size()) * char_w;
            int tx = x + std::max(3, (w - tw) / 2);
            draw_txt(tx, y + h / 2 + 4, lbl, 1.0f, 1.0f, 1.0f, font);
        }
        return false;
    }

    bool checkbox(int x, int y, int w, int h, const std::string& lbl, bool checked) {
        if (kind == P_CLICK) {
            if (can_hit(x, y, w, h, true)) {
                consumed = true;
                g_ps.edit_field = -1;
                return true;
            }
            return false;
        }
        if (kind == P_DRAW && visible_in_clip(y, h)) {
            draw_quad(x, y, w, h, checked ? 0.11f : 0.09f, checked ? 0.18f : 0.11f, checked ? 0.16f : 0.16f, 1.0f);
            draw_outline(x, y, w, h, checked ? 0.34f : 0.36f, checked ? 0.78f : 0.40f, checked ? 0.46f : 0.48f);
            draw_outline(x + 7, y + (h - 12) / 2, 12, 12, 0.88f, 0.92f, 0.96f);
            if (checked) {
                draw_quad(x + 9, y + (h - 12) / 2 + 2, 8, 8, 0.28f, 0.90f, 0.48f, 1.0f);
            }
            draw_txt(x + 26, y + h / 2 + 4, lbl, checked ? 0.98f : 0.76f, checked ? 0.99f : 0.78f, checked ? 1.0f : 0.84f);
        }
        return false;
    }

    void field(int fid, int x, int y, int w, int h, const std::string& pref) {
        int lw = static_cast<int>(pref.size()) * 6 + 4;
        int bx = x + lw;
        int bw = std::max(30, w - lw);
        if (kind == P_CLICK) {
            if (can_hit(bx, y, bw, h, true)) {
                consumed = true;
                g_ps.edit_field = fid;
            }
            return;
        }
        if (kind == P_DRAW && visible_in_clip(y, h)) {
            draw_txt(x, y + h / 2 + 4, pref, 0.86f, 0.90f, 0.96f, GLUT_BITMAP_HELVETICA_10);
            bool sel = (g_ps.edit_field == fid);
            draw_quad(bx, y, bw, h, sel ? 0.14f : 0.04f, sel ? 0.24f : 0.06f, sel ? 0.42f : 0.10f, 1.0f);
            draw_outline(bx, y, bw, h, sel ? 1.0f : 0.46f, sel ? 0.85f : 0.52f, sel ? 0.22f : 0.60f);
            std::string shown = g_ps.text[fid] + (sel ? "_" : "");
            std::size_t maxc = static_cast<std::size_t>(std::max(3, (bw - 6) / 6));
            if (shown.size() > maxc) shown = shown.substr(shown.size() - maxc);
            draw_txt(bx + 4, y + h / 2 + 4, shown, 1.0f, 1.0f, 1.0f);
        }
    }

    void section(int x, int& y, int w, const std::string& title) {
        if (kind == P_DRAW && visible_in_clip(y, 20)) {
            draw_quad(x, y, w, 19, 0.12f, 0.19f, 0.30f, 1.0f);
            draw_quad(x, y, 3, 19, 0.98f, 0.78f, 0.22f, 1.0f);
            draw_txt(x + 8, y + 14, title, 0.98f, 0.86f, 0.34f);
        }
        y += 26;
    }
};

// ----------------------------------------------------------------------------
// Conteudo das 3 Abas com Espacamentos Confortaveis (Rolavel via Scrollbar)
// ----------------------------------------------------------------------------
void build_camera_tab(PanelPass& ui, int x, int& y, int w) {
    int w2 = (w - 6) / 2;
    int w3 = (w - 8) / 3;

    ui.section(x, y, w, "Eye (Posicao), At (Visada) e Up");
    ui.field(F_EYE_X, x,             y, w3, 22, "Ex:");
    ui.field(F_EYE_Y, x + w3 + 4,    y, w3, 22, "Ey:");
    ui.field(F_EYE_Z, x + (w3+4)*2,  y, w - (w3+4)*2, 22, "Ez:");
    y += 28;

    ui.field(F_AT_X,  x,             y, w3, 22, "Ax:");
    ui.field(F_AT_Y,  x + w3 + 4,    y, w3, 22, "Ay:");
    ui.field(F_AT_Z,  x + (w3+4)*2,  y, w - (w3+4)*2, 22, "Az:");
    y += 28;

    ui.field(F_UP_X,  x,             y, w3, 22, "Ux:");
    ui.field(F_UP_Y,  x + w3 + 4,    y, w3, 22, "Uy:");
    ui.field(F_UP_Z,  x + (w3+4)*2,  y, w - (w3+4)*2, 22, "Uz:");
    y += 34;

    ui.section(x, y, w, "Distancia Focal (d) e Janela de Visao");
    ui.field(F_CAM_D, x, y, w - 126, 22, "Focal d:");
    if (ui.btn(x + w - 122, y, 59, 22, "Zoom+", 0.16f, 0.42f, 0.30f)) {
        g_camera.zoom_in();
        panel_sync_from_camera();
        set_panel_status("Zoom In aplicado.", 1);
        g_needs_render = true;
    }
    if (ui.btn(x + w - 59, y, 59, 22, "Zoom-", 0.16f, 0.42f, 0.30f)) {
        g_camera.zoom_out();
        panel_sync_from_camera();
        set_panel_status("Zoom Out aplicado.", 1);
        g_needs_render = true;
    }
    y += 28;

    ui.field(F_CAM_XMIN, x,          y, w2, 22, "xmin:");
    ui.field(F_CAM_XMAX, x + w2 + 6, y, w - w2 - 6, 22, "xmax:");
    y += 28;

    ui.field(F_CAM_YMIN, x,          y, w2, 22, "ymin:");
    ui.field(F_CAM_YMAX, x + w2 + 6, y, w - w2 - 6, 22, "ymax:");
    y += 30;

    if (ui.btn(x, y, w2, 24, "Aplicar Camera", 0.14f, 0.48f, 0.24f)) {
        panel_apply_camera();
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 24, "Resetar Cam [R]", 0.44f, 0.22f, 0.20f)) {
        g_auto_spin_360 = false;
        g_camera.reset();
        panel_sync_from_camera();
        set_panel_status("Camera restaurada ao padrao.", 1);
        g_needs_render = true;
    }
    y += 36;

    // Secao de Projecoes e Pontos de Fuga (acesso rapido pela aba Camera)
    ui.section(x, y, w, "Projecoes e Pontos de Fuga");
    bool is_p = (g_camera.projecao == Projecao::PERSPECTIVA);
    bool is_o = (g_camera.projecao == Projecao::ORTOGRAFICA);
    bool is_cb = (g_camera.projecao == Projecao::OBLIQUA && std::fabs(g_camera.obliqua_L - 0.5) < 0.05);
    bool is_cv = (g_camera.projecao == Projecao::OBLIQUA && std::fabs(g_camera.obliqua_L - 0.5) >= 0.05);

    if (ui.btn(x,          y, w2, 22, "Perspectiva [P]", 0.16f, 0.24f, 0.36f, is_p)) {
        g_camera.projecao = Projecao::PERSPECTIVA;
        set_panel_status("Projecao: PERSPECTIVA", 1);
        g_needs_render = true;
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 22, "Ortografica [O]", 0.16f, 0.24f, 0.36f, is_o)) {
        g_camera.projecao = Projecao::ORTOGRAFICA;
        set_panel_status("Projecao: ORTOGRAFICA", 1);
        g_needs_render = true;
    }
    y += 26;

    if (ui.btn(x,          y, w2, 22, "Obl. Cabinet [B]", 0.16f, 0.24f, 0.36f, is_cb)) {
        g_camera.projecao  = Projecao::OBLIQUA;
        g_camera.obliqua_L = 0.5;
        set_panel_status("Projecao: Obliqua Cabinet (L=0.5)", 1);
        g_needs_render = true;
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 22, "Obl. Cavaleira [C]", 0.16f, 0.24f, 0.36f, is_cv)) {
        g_camera.projecao  = Projecao::OBLIQUA;
        g_camera.obliqua_L = 1.0;
        set_panel_status("Projecao: Obliqua Cavaleira (L=1.0)", 1);
        g_needs_render = true;
    }
    y += 30;

    if (ui.btn(x,            y, w3, 22, "1 PF [1]", 0.22f, 0.36f, 0.28f)) {
        g_auto_spin_360 = false; g_camera.preset_1_ponto_fuga(); panel_sync_from_camera();
        set_panel_status("Preset: 1 Ponto de Fuga", 1); g_needs_render = true;
    }
    if (ui.btn(x + w3 + 4,   y, w3, 22, "2 PF [2]", 0.22f, 0.36f, 0.28f)) {
        g_auto_spin_360 = false; g_camera.preset_2_pontos_fuga(); panel_sync_from_camera();
        set_panel_status("Preset: 2 Pontos de Fuga", 1); g_needs_render = true;
    }
    if (ui.btn(x + (w3+4)*2, y, w - (w3+4)*2, 22, "3 PF [3]", 0.22f, 0.36f, 0.28f)) {
        g_auto_spin_360 = false; g_camera.preset_3_pontos_fuga(); panel_sync_from_camera();
        set_panel_status("Preset: 3 Pontos de Fuga", 1); g_needs_render = true;
    }
    y += 30;

    // Base ortonormal atual (u, v, w)
    if (ui.kind == P_DRAW && ui.visible_in_clip(y, 58)) {
        draw_quad(x, y, w, 58, 0.08f, 0.11f, 0.17f, 1.0f);
        draw_outline(x, y, w, 58, 0.34f, 0.42f, 0.54f);
        draw_txt(x + 8, y + 16, "u (+Xc): " + fmt_vec(g_camera.u, 3), 0.96f, 0.62f, 0.58f, GLUT_BITMAP_HELVETICA_10);
        draw_txt(x + 8, y + 32, "v (+Yc): " + fmt_vec(g_camera.v, 3), 0.55f, 0.94f, 0.64f, GLUT_BITMAP_HELVETICA_10);
        draw_txt(x + 8, y + 48, "w (+Zc): " + fmt_vec(g_camera.w, 3), 0.56f, 0.82f, 1.00f, GLUT_BITMAP_HELVETICA_10);
    }
    y += 68;
}

void build_object_tab(PanelPass& ui, int x, int& y, int w) {
    int w2 = (w - 6) / 2;
    int w3 = (w - 8) / 3;
    int w4 = (w - 12) / 4;

    auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);

    // ------------------------------------------------------------------------
    // Secao 0: Informacoes Completas do Pick na Interface
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "Informacoes Completas do Pick");

    int card_h = tr ? 174 : 46;
    if (ui.kind == P_DRAW && ui.visible_in_clip(y, card_h)) {
        draw_quad(x, y, w, card_h, 0.08f, 0.11f, 0.17f, 1.0f);
        draw_outline(x, y, w, card_h, tr ? 0.96f : 0.38f, tr ? 0.78f : 0.42f, tr ? 0.22f : 0.50f);
        if (!tr) {
            draw_txt(x + 8, y + 18, "Nenhum objeto selecionado.", 0.96f, 0.80f, 0.32f);
            draw_txt(x + 8, y + 35, "Clique com o botao esquerdo em um objeto 3D.", 0.78f, 0.84f, 0.92f, GLUT_BITMAP_HELVETICA_10);
        } else {
            Point3 bmin, bmax;
            bool ok_oct = true;
            Cenario::compute_object_bounds(tr, bmin, bmax, ok_oct);
            Point3 cur_c = tr->current_center();
            const PickDetails& pk = g_ps.pick;

            int ly = y + 15;
            draw_txt(x + 8, ly, "ID #" + std::to_string(tr->id()) + " - " + clip_str(tr->name(), 38), 1.0f, 0.88f, 0.32f);
            ly += 16;
            draw_txt(x + 8, ly, "Tipo: " + object_type_to_string(tr->type()) +
                                (tr->has_dynamic_transform() ? " [Transformado]" : ""),
                     0.86f, 0.92f, 0.98f, GLUT_BITMAP_HELVETICA_10);
            ly += 15;

            if (pk.valid && pk.object_id == tr->id()) {
                draw_txt(x + 8, ly, "Clique: Mouse(" + std::to_string(pk.mouse_x) + "," + std::to_string(pk.mouse_y) +
                                    ") -> Pixel(" + std::to_string(pk.col) + "," + std::to_string(pk.row) +
                                    ") | t = " + fmt_n(pk.t_hit, 4),
                         0.76f, 0.88f, 0.98f, GLUT_BITMAP_HELVETICA_10);
                ly += 15;
                draw_txt(x + 8, ly, "Ponto P(t): " + fmt_vec(pk.hit_point, 3) +
                                    (pk.hit_in_octant ? " [1o Oct OK]" : " [FORA!]"),
                         pk.hit_in_octant ? 0.48f : 1.0f, pk.hit_in_octant ? 0.95f : 0.42f, pk.hit_in_octant ? 0.58f : 0.42f,
                         GLUT_BITMAP_HELVETICA_10);
                ly += 15;
                draw_txt(x + 8, ly, "Normal N: " + fmt_vec(pk.hit_normal, 3) +
                                    " | UV(" + fmt_n(pk.u, 2) + ", " + fmt_n(pk.v, 2) + ")",
                         0.84f, 0.90f, 0.96f, GLUT_BITMAP_HELVETICA_10);
                ly += 15;
            } else {
                draw_txt(x + 8, ly, "Clique na cena para medir t, P(t), Normal e UV.", 0.72f, 0.78f, 0.86f, GLUT_BITMAP_HELVETICA_10);
                ly += 45;
            }

            draw_txt(x + 8, ly, "Centro Atual: " + fmt_vec(cur_c, 2), 0.62f, 0.96f, 0.82f, GLUT_BITMAP_HELVETICA_10);
            ly += 15;
            draw_txt(x + 8, ly, "Limites: " + fmt_vec(bmin, 1) + " .. " + fmt_vec(bmax, 1),
                     ok_oct ? 0.55f : 1.0f, ok_oct ? 0.92f : 0.42f, ok_oct ? 0.65f : 0.42f, GLUT_BITMAP_HELVETICA_10);
            ly += 16;

            auto m = tr->get_material();
            if (m != nullptr) {
                draw_txt(x + 8, ly, "Mat #" + std::to_string(m->material_id) + ": " + clip_str(m->name, 30) +
                                    (m->has_texture() ? " [Tex]" : " [Sol]"),
                         0.94f, 0.84f, 0.62f, GLUT_BITMAP_HELVETICA_10);
                ly += 15;
                draw_txt(x + 8, ly, "Ka" + fmt_vec(m->ka, 2) + " Kd" + fmt_vec(m->kd, 2),
                         0.80f, 0.84f, 0.92f, GLUT_BITMAP_HELVETICA_10);
                ly += 15;
                draw_txt(x + 8, ly, "Ks" + fmt_vec(m->ks, 2) + " | shininess m = " + fmt_n(m->shininess, 1),
                         0.80f, 0.84f, 0.92f, GLUT_BITMAP_HELVETICA_10);
            } else {
                draw_txt(x + 8, ly, "Material: Cor base padrao (sem Material Phong)", 0.75f, 0.80f, 0.86f, GLUT_BITMAP_HELVETICA_10);
            }
        }
    }
    y += card_h + 14;

    // ------------------------------------------------------------------------
    // Secao 1: Mover (Translacao)
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "1. Mover Objeto (Translacao)");
    if (ui.btn(x, y, w2, 22, "Relativo (dX,dY,dZ)", 0.16f, 0.24f, 0.36f, g_ps.move_mode == MOVE_RELATIVE)) {
        g_ps.move_mode = MOVE_RELATIVE;
        g_ps.text[F_MOV_X] = "1.0"; g_ps.text[F_MOV_Y] = "0.0"; g_ps.text[F_MOV_Z] = "0.0";
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 22, "Posicao Alvo (X,Y,Z)", 0.16f, 0.24f, 0.36f, g_ps.move_mode == MOVE_TARGET)) {
        g_ps.move_mode = MOVE_TARGET;
        if (tr) {
            Point3 c = tr->current_center();
            g_ps.text[F_MOV_X] = fmt2(c.x()); g_ps.text[F_MOV_Y] = fmt2(c.y()); g_ps.text[F_MOV_Z] = fmt2(c.z());
        }
    }
    y += 28;

    const char* mx_lbl = (g_ps.move_mode == MOVE_RELATIVE) ? "dX:" : "X:";
    const char* my_lbl = (g_ps.move_mode == MOVE_RELATIVE) ? "dY:" : "Y:";
    const char* mz_lbl = (g_ps.move_mode == MOVE_RELATIVE) ? "dZ:" : "Z:";
    ui.field(F_MOV_X, x,             y, w3, 22, mx_lbl);
    ui.field(F_MOV_Y, x + w3 + 4,    y, w3, 22, my_lbl);
    ui.field(F_MOV_Z, x + (w3+4)*2,  y, w - (w3+4)*2, 22, mz_lbl);
    y += 28;

    if (ui.btn(x, y, w, 23, "Aplicar Translacao", 0.14f, 0.44f, 0.54f)) {
        do_apply_translation();
    }
    y += 35;

    // ------------------------------------------------------------------------
    // Secao 2: Centro de Referencia / Pivo (para Rotacao e Escala)
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "2. Centro de Referencia / Pivo (T*M*T^-1)");
    if (ui.btn(x,            y, w3, 22, "Centro Obj",    0.18f, 0.24f, 0.36f, g_ps.pivot_mode == PIV_OBJ_CENTER)) {
        g_ps.pivot_mode = PIV_OBJ_CENTER;
        sync_pivot_fields(tr);
    }
    if (ui.btn(x + w3 + 4,   y, w3, 22, "Altar 10,.2,10", 0.18f, 0.24f, 0.36f, g_ps.pivot_mode == PIV_ALTAR)) {
        g_ps.pivot_mode = PIV_ALTAR;
        sync_pivot_fields(tr);
    }
    if (ui.btn(x + (w3+4)*2, y, w - (w3+4)*2, 22, "Pivo Custom", 0.18f, 0.24f, 0.36f, g_ps.pivot_mode == PIV_CUSTOM)) {
        g_ps.pivot_mode = PIV_CUSTOM;
    }
    y += 28;

    ui.field(F_PIV_X, x,             y, w3, 22, "pX:");
    ui.field(F_PIV_Y, x + w3 + 4,    y, w3, 22, "pY:");
    ui.field(F_PIV_Z, x + (w3+4)*2,  y, w - (w3+4)*2, 22, "pZ:");
    y += 34;

    // ------------------------------------------------------------------------
    // Secao 3: Rotacionar (X, Y, Z ou Eixo Arbitrario via Quaternio)
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "3. Rotacionar (Eixo + Angulo em Graus)");
    if (ui.btn(x,            y, w4, 22, "X",          0.18f, 0.24f, 0.36f, g_ps.axis_mode == AXIS_X))   { g_ps.axis_mode = AXIS_X; sync_axis_fields(); }
    if (ui.btn(x + w4 + 4,   y, w4, 22, "Y",          0.18f, 0.24f, 0.36f, g_ps.axis_mode == AXIS_Y))   { g_ps.axis_mode = AXIS_Y; sync_axis_fields(); }
    if (ui.btn(x + (w4+4)*2, y, w4, 22, "Z",          0.18f, 0.24f, 0.36f, g_ps.axis_mode == AXIS_Z))   { g_ps.axis_mode = AXIS_Z; sync_axis_fields(); }
    if (ui.btn(x + (w4+4)*3, y, w - (w4+4)*3, 22, "Arbitrario", 0.18f, 0.24f, 0.36f, g_ps.axis_mode == AXIS_ARB)) { g_ps.axis_mode = AXIS_ARB; }
    y += 28;

    ui.field(F_ROT_UX,  x,             y, w4, 22, "uX:");
    ui.field(F_ROT_UY,  x + w4 + 4,    y, w4, 22, "uY:");
    ui.field(F_ROT_UZ,  x + (w4+4)*2,  y, w4, 22, "uZ:");
    ui.field(F_ROT_ANG, x + (w4+4)*3,  y, w - (w4+4)*3, 22, "o:");
    y += 28;

    if (ui.btn(x, y, w, 23, "Aplicar Rotacao (T(pivo)*R*T(-pivo))", 0.20f, 0.38f, 0.60f)) {
        do_apply_rotation();
    }
    y += 35;

    // ------------------------------------------------------------------------
    // Secao 4: Escalar (em torno do Pivo escolhido)
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "4. Escalar (em torno do Pivo)");
    ui.field(F_SC_X, x,             y, w3, 22, "sX:");
    ui.field(F_SC_Y, x + w3 + 4,    y, w3, 22, "sY:");
    ui.field(F_SC_Z, x + (w3+4)*2,  y, w - (w3+4)*2, 22, "sZ:");
    y += 28;

    if (ui.btn(x, y, w, 23, "Aplicar Escala", 0.18f, 0.46f, 0.40f)) {
        do_apply_scale();
    }
    y += 35;

    // ------------------------------------------------------------------------
    // Secao 5: Espelhar em Plano Arbitrario (Reflexao de Householder)
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "5. Espelhar (Plano Arbitrario P0, N)");
    if (ui.btn(x,            y, w4, 22, "X=10",      0.24f, 0.20f, 0.36f, g_ps.mirror_mode == MIR_X10))      { g_ps.mirror_mode = MIR_X10; sync_mirror_fields(); }
    if (ui.btn(x + w4 + 4,   y, w4, 22, "Z=10",      0.24f, 0.20f, 0.36f, g_ps.mirror_mode == MIR_Z10))      { g_ps.mirror_mode = MIR_Z10; sync_mirror_fields(); }
    if (ui.btn(x + (w4+4)*2, y, w4, 22, "Inclinado", 0.24f, 0.20f, 0.36f, g_ps.mirror_mode == MIR_INCLINED)) { g_ps.mirror_mode = MIR_INCLINED; sync_mirror_fields(); }
    if (ui.btn(x + (w4+4)*3, y, w - (w4+4)*3, 22, "Custom", 0.24f, 0.20f, 0.36f, g_ps.mirror_mode == MIR_CUSTOM)) { g_ps.mirror_mode = MIR_CUSTOM; }
    y += 28;

    ui.field(F_MIR_PX, x,             y, w3, 22, "P0x:");
    ui.field(F_MIR_PY, x + w3 + 4,    y, w3, 22, "P0y:");
    ui.field(F_MIR_PZ, x + (w3+4)*2,  y, w - (w3+4)*2, 22, "P0z:");
    y += 26;

    ui.field(F_MIR_NX, x,             y, w3, 22, "Nx:");
    ui.field(F_MIR_NY, x + w3 + 4,    y, w3, 22, "Ny:");
    ui.field(F_MIR_NZ, x + (w3+4)*2,  y, w - (w3+4)*2, 22, "Nz:");
    y += 28;

    if (ui.btn(x, y, w, 23, "Aplicar Espelho (Householder)", 0.44f, 0.24f, 0.54f)) {
        do_apply_mirror();
    }
    y += 35;

    // ------------------------------------------------------------------------
    // Secao 6: Desfazer / Resetar Objeto Selecionado
    // ------------------------------------------------------------------------
    ui.section(x, y, w, "6. Historico do Objeto Selecionado");
    if (ui.btn(x, y, w2, 24, "Desfazer Ultima", 0.40f, 0.32f, 0.16f)) {
        do_undo_object();
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 24, "Resetar Objeto", 0.52f, 0.20f, 0.20f)) {
        do_reset_object();
    }
    y += 34;
}

void build_lighting_tab(PanelPass& ui, int x, int& y, int w) {
    int w2 = (w - 6) / 2;

    ui.section(x, y, w, "Fontes de Luz (Modelo de Phong)");

    if (ui.checkbox(x, y, w, 24, "Luz Ambiente (Obrigatoria) [Tecla 4]", g_lighting.enable_ambient)) {
        g_lighting.enable_ambient = !g_lighting.enable_ambient;
        set_panel_status(std::string("Luz Ambiente: ") + (g_lighting.enable_ambient ? "LIGADA" : "DESLIGADA"), 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 29;

    if (ui.checkbox(x, y, w, 24, "Luz Pontual (Obrigatoria) [Tecla 5]", g_lighting.enable_point)) {
        g_lighting.enable_point = !g_lighting.enable_point;
        set_panel_status(std::string("Luz Pontual: ") + (g_lighting.enable_point ? "LIGADA" : "DESLIGADA"), 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 29;

    if (ui.checkbox(x, y, w, 24, "Luz Direcional Solar (Bonus) [Tecla 6]", g_lighting.enable_directional)) {
        g_lighting.enable_directional = !g_lighting.enable_directional;
        set_panel_status(std::string("Luz Direcional: ") + (g_lighting.enable_directional ? "LIGADA" : "DESLIGADA"), 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 29;

    if (ui.checkbox(x, y, w, 24, "Luz Spot Conica (Bonus) [Tecla 7]", g_lighting.enable_spot)) {
        g_lighting.enable_spot = !g_lighting.enable_spot;
        set_panel_status(std::string("Luz Spot: ") + (g_lighting.enable_spot ? "LIGADA" : "DESLIGADA"), 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 36;

    ui.section(x, y, w, "Sombras e Texturas");

    if (ui.checkbox(x, y, w, 24, "Sombras / Shadow Rays [Tecla 8]", g_lighting.enable_shadows)) {
        g_lighting.enable_shadows = !g_lighting.enable_shadows;
        set_panel_status(std::string("Sombras: ") + (g_lighting.enable_shadows ? "ATIVADAS" : "DESATIVADAS"), 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 29;

    if (ui.checkbox(x, y, w, 24, "Texturas PNG (stb_image) [Tecla 9]", g_lighting.enable_textures)) {
        g_lighting.enable_textures = !g_lighting.enable_textures;
        set_panel_status(std::string("Texturas: ") + (g_lighting.enable_textures ? "ATIVADAS" : "DESATIVADAS"), 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 36;

    ui.section(x, y, w, "Modos Rapidos de Demonstracao");

    if (ui.btn(x, y, w2, 24, "Ligar Todas [L]", 0.14f, 0.46f, 0.28f)) {
        g_lighting.reset_toggles();
        set_panel_status("Todas as luzes, sombras e texturas ligadas.", 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 24, "Modo Solo Spot", 0.46f, 0.34f, 0.14f)) {
        g_lighting.enable_ambient     = true;
        g_lighting.enable_point       = false;
        g_lighting.enable_directional = false;
        g_lighting.enable_spot        = true;
        set_panel_status("Modo Solo Spot: holofote conico central.", 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 30;

    if (ui.btn(x, y, w2, 24, "Apenas Ambiente", 0.24f, 0.30f, 0.44f)) {
        g_lighting.enable_ambient     = true;
        g_lighting.enable_point       = false;
        g_lighting.enable_directional = false;
        g_lighting.enable_spot        = false;
        set_panel_status("Apenas Luz Ambiente ligada (Ka * Ia).", 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    if (ui.btn(x + w2 + 6, y, w - w2 - 6, 24, "Apenas Direcional", 0.24f, 0.30f, 0.44f)) {
        g_lighting.enable_ambient     = true;
        g_lighting.enable_point       = false;
        g_lighting.enable_directional = true;
        g_lighting.enable_spot        = false;
        set_panel_status("Luz Direcional Solar + Ambiente.", 1);
        g_lighting.print_status();
        g_needs_render = true;
    }
    y += 36;

    // Resumo das fontes configuradas na cena
    ui.section(x, y, w, "Resumo das Fontes (1o Octante)");
    int box_h = 92;
    if (ui.kind == P_DRAW && ui.visible_in_clip(y, box_h)) {
        draw_quad(x, y, w, box_h, 0.08f, 0.11f, 0.17f, 1.0f);
        draw_outline(x, y, w, box_h, 0.34f, 0.42f, 0.54f);
        int ly = y + 16;
        draw_txt(x + 8, ly, "Ambiente Ia: " + fmt_vec(g_lighting.ambient.intensity, 2), 0.85f, 0.90f, 0.96f, GLUT_BITMAP_HELVETICA_10);
        ly += 17;
        if (!g_lighting.point_lights.empty()) {
            const auto& pl = g_lighting.point_lights[0];
            draw_txt(x + 8, ly, "Pontual Pos: " + fmt_vec(pl.position, 1) + " Cor" + fmt_vec(pl.intensity, 2),
                     0.98f, 0.88f, 0.62f, GLUT_BITMAP_HELVETICA_10);
        }
        ly += 17;
        if (!g_lighting.dir_lights.empty()) {
            const auto& dl = g_lighting.dir_lights[0];
            draw_txt(x + 8, ly, "Direcional Dir: " + fmt_vec(dl.direction, 2),
                     0.72f, 0.88f, 0.98f, GLUT_BITMAP_HELVETICA_10);
        }
        ly += 17;
        if (!g_lighting.spot_lights.empty()) {
            const auto& sl = g_lighting.spot_lights[0];
            draw_txt(x + 8, ly, "Spot Pos: " + fmt_vec(sl.position, 1) + " Eixo" + fmt_vec(sl.axis_dir, 2),
                     0.98f, 0.84f, 0.42f, GLUT_BITMAP_HELVETICA_10);
        }
        ly += 17;
        draw_txt(x + 8, ly, "Shadow Bias (eps): 0.002 (evita Shadow Acne)", 0.66f, 0.90f, 0.72f, GLUT_BITMAP_HELVETICA_10);
    }
    y += box_h + 14;
}

// ----------------------------------------------------------------------------
// Pass Completo do Painel Lateral Direito (Header + 3 Abas + Scroll + Footer)
// ----------------------------------------------------------------------------
bool run_panel_pass(PassKind kind, int mx, int my) {
    ensure_panel_init();

    if (!g_panel_visible) {
        PanelPass ui{kind, mx, my, 0, g_win_h, false};
        if (ui.btn(g_win_w - 90, 8, 82, 22, "Painel [F]", 0.10f, 0.18f, 0.30f, false, false)) {
            panel_toggle();
        }
        return ui.consumed;
    }

    const int panel_x     = g_nCol;
    const int panel_y     = 0;
    const int panel_w     = SIDEBAR_WIDTH;
    const int panel_h     = g_win_h;

    const int header_h    = 26;
    const int tabs_y      = header_h + 2;
    const int tabs_h      = 24;
    const int content_top = tabs_y + tabs_h + 6;
    const int footer_h    = 68; // Botao Resetar Todo Cenario + Status + Dimensoes
    const int content_bot = std::max(content_top + 40, panel_h - footer_h);
    const int view_h      = content_bot - content_top;

    if (kind == P_CLICK && !in_box(mx, my, panel_x, panel_y, panel_w, panel_h)) {
        g_ps.edit_field = -1;
        return false;
    }

    // Limita scroll atual da aba ativa
    int max_scroll = std::max(0, g_ps.content_h[g_ps.active_tab] - view_h + 10);
    g_ps.scroll_y[g_ps.active_tab] = static_cast<int>(clamp_val(
        static_cast<double>(g_ps.scroll_y[g_ps.active_tab]), 0.0, static_cast<double>(max_scroll)));

    PanelPass ui{kind, mx, my, content_top, content_bot, false};

    if (kind == P_DRAW) {
        draw_quad(panel_x, panel_y, panel_w, panel_h, 0.06f, 0.08f, 0.13f, 1.0f);
        draw_quad(panel_x, panel_y, 2, panel_h, 0.35f, 0.48f, 0.66f, 1.0f);
        draw_quad(panel_x + 2, panel_y, panel_w - 2, header_h, 0.10f, 0.15f, 0.24f, 1.0f);
        draw_txt(panel_x + 10, panel_y + 17, "Controles Ao Vivo - CG I [F]", 1.0f, 0.85f, 0.22f);
    }

    // Botao ocultar (-)
    if (ui.btn(panel_x + panel_w - 26, panel_y + 4, 20, 18, "-", 0.45f, 0.14f, 0.14f, false, false)) {
        panel_toggle();
        return true;
    }

    // 3 Abas: [Camera] | [Objeto (Pick)] | [Iluminacao]
    int tx_base = panel_x + 8;
    int tw_tot  = panel_w - 16;
    int tw3     = (tw_tot - 8) / 3;
    static const char* TAB_LABELS[PTAB_COUNT] = {"Camera", "Objeto (Pick)", "Iluminacao"};
    for (int t = 0; t < PTAB_COUNT; t++) {
        int tx = tx_base + t * (tw3 + 4);
        int tw = (t == PTAB_COUNT - 1) ? (tw_tot - t * (tw3 + 4)) : tw3;
        if (ui.btn(tx, tabs_y, tw, tabs_h, TAB_LABELS[t], 0.14f, 0.22f, 0.34f, g_ps.active_tab == t, false)) {
            g_ps.active_tab = t;
            g_ps.edit_field = -1;
            if (t == PTAB_CAMERA) panel_sync_from_camera();
            if (t == PTAB_OBJECT) {
                auto tr = Cenario::find_object_by_id(g_world, g_picked_object_id);
                sync_pivot_fields(tr);
            }
            glutPostRedisplay();
            return true;
        }
    }

    // Area Rolavel com glScissor
    if (kind == P_DRAW) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(panel_x + 2, panel_h - content_bot, panel_w - 4, view_h);
    }

    const int sb_w  = 14; // largura reservada para barra de rolagem a direita
    int x           = panel_x + 10;
    int w           = panel_w - 18 - sb_w;
    int start_y     = content_top + 4 - g_ps.scroll_y[g_ps.active_tab];
    int y           = start_y;

    switch (g_ps.active_tab) {
        case PTAB_CAMERA:   build_camera_tab(ui, x, y, w); break;
        case PTAB_OBJECT:   build_object_tab(ui, x, y, w); break;
        case PTAB_LIGHTING: build_lighting_tab(ui, x, y, w); break;
    }

    g_ps.content_h[g_ps.active_tab] = y - start_y;

    if (kind == P_DRAW) {
        glDisable(GL_SCISSOR_TEST);
    }

    // Barra de Rolagem Vertical (exibida automaticamente quando conteudo > area visivel)
    max_scroll = std::max(0, g_ps.content_h[g_ps.active_tab] - view_h + 10);
    if (max_scroll > 0) {
        int sx = panel_x + panel_w - sb_w - 2;
        int track_y = content_top + 17;
        int track_h = std::max(24, view_h - 34);

        if (ui.btn(sx, content_top, sb_w, 16, "^", 0.18f, 0.24f, 0.36f, false, false)) {
            g_ps.scroll_y[g_ps.active_tab] = std::max(0, g_ps.scroll_y[g_ps.active_tab] - 48);
        }
        if (ui.btn(sx, content_bot - 16, sb_w, 16, "v", 0.18f, 0.24f, 0.36f, false, false)) {
            g_ps.scroll_y[g_ps.active_tab] = std::min(max_scroll, g_ps.scroll_y[g_ps.active_tab] + 48);
        }

        if ((kind == P_CLICK && in_box(mx, my, sx, track_y, sb_w, track_h)) ||
            (kind == P_DRAG && g_ps.dragging_scrollbar)) {
            g_ps.dragging_scrollbar = true;
            double frac = clamp_val(static_cast<double>(my - track_y) / static_cast<double>(track_h), 0.0, 1.0);
            g_ps.scroll_y[g_ps.active_tab] = static_cast<int>(frac * max_scroll);
            ui.consumed = true;
        }

        if (kind == P_DRAW) {
            draw_quad(sx, track_y, sb_w, track_h, 0.10f, 0.13f, 0.20f, 1.0f);
            double ratio = clamp_val(static_cast<double>(view_h) / static_cast<double>(g_ps.content_h[g_ps.active_tab]), 0.12, 1.0);
            int thumb_h  = std::max(20, static_cast<int>(track_h * ratio));
            double frac  = static_cast<double>(g_ps.scroll_y[g_ps.active_tab]) / static_cast<double>(max_scroll);
            int thumb_y  = track_y + static_cast<int>(frac * (track_h - thumb_h));
            draw_quad(sx + 2, thumb_y, sb_w - 4, thumb_h, 0.44f, 0.60f, 0.82f, 1.0f);
        }
    }

    // Rodape Fixo: Botao Resetar Todo Cenario + Status + Dimensoes Reais
    int fy = content_bot;
    if (kind == P_DRAW) {
        draw_quad(panel_x + 2, fy, panel_w - 2, footer_h, 0.09f, 0.12f, 0.19f, 1.0f);
        draw_quad(panel_x + 2, fy, panel_w - 2, 1, 0.32f, 0.44f, 0.62f, 1.0f);
    }

    if (ui.btn(panel_x + 10, fy + 6, panel_w - 20, 23, "Resetar Todo o Cenario", 0.54f, 0.18f, 0.18f, false, false)) {
        panel_reset_all_scene();
    }

    if (kind == P_DRAW) {
        float sr = (g_ps.status_kind == 2) ? 1.0f : ((g_ps.status_kind == 1) ? 0.42f : 0.72f);
        float sg = (g_ps.status_kind == 2) ? 0.42f : ((g_ps.status_kind == 1) ? 0.96f : 0.88f);
        float sb = (g_ps.status_kind == 2) ? 0.42f : ((g_ps.status_kind == 1) ? 0.54f : 1.0f);
        draw_txt(panel_x + 10, fy + 44, clip_str(g_ps.status, 54), sr, sg, sb, GLUT_BITMAP_HELVETICA_10);

        std::string dims = "Cena: " + std::to_string(g_nCol) + "x" + std::to_string(g_nLin)
                         + " | Painel: " + std::to_string(panel_w) + "x" + std::to_string(panel_h)
                         + " | Total: " + std::to_string(g_win_w) + "x" + std::to_string(g_win_h);
        draw_txt(panel_x + 10, fy + 59, dims, 0.70f, 0.78f, 0.88f, GLUT_BITMAP_HELVETICA_10);
    }

    if (kind == P_CLICK) {
        if (!ui.consumed) g_ps.edit_field = -1;
        return true;
    }
    return ui.consumed;
}

} // namespace

// ----------------------------------------------------------------------------
// API Publica do Painel Visual (declarada em src/app/glut.h)
// ----------------------------------------------------------------------------
void panel_sync_from_camera() {
    ensure_panel_init();
    g_ps.text[F_EYE_X]    = fmt2(g_camera.eye.x());
    g_ps.text[F_EYE_Y]    = fmt2(g_camera.eye.y());
    g_ps.text[F_EYE_Z]    = fmt2(g_camera.eye.z());
    g_ps.text[F_AT_X]     = fmt2(g_camera.at.x());
    g_ps.text[F_AT_Y]     = fmt2(g_camera.at.y());
    g_ps.text[F_AT_Z]     = fmt2(g_camera.at.z());
    g_ps.text[F_UP_X]     = fmt2(g_camera.up.x());
    g_ps.text[F_UP_Y]     = fmt2(g_camera.up.y());
    g_ps.text[F_UP_Z]     = fmt2(g_camera.up.z());
    g_ps.text[F_CAM_D]    = fmt2(g_camera.d);
    g_ps.text[F_CAM_XMIN] = fmt2(g_camera.xmin);
    g_ps.text[F_CAM_XMAX] = fmt2(g_camera.xmax);
    g_ps.text[F_CAM_YMIN] = fmt2(g_camera.ymin);
    g_ps.text[F_CAM_YMAX] = fmt2(g_camera.ymax);
}

void panel_on_object_picked(int object_id) {
    ensure_panel_init();
    g_picked_object_id = object_id;
    g_ps.edit_field = -1;
    if (object_id >= 0) {
        auto tr = Cenario::find_object_by_id(g_world, object_id);
        sync_pivot_fields(tr);
        if (tr && g_ps.move_mode == MOVE_TARGET) {
            Point3 c = tr->current_center();
            g_ps.text[F_MOV_X] = fmt2(c.x());
            g_ps.text[F_MOV_Y] = fmt2(c.y());
            g_ps.text[F_MOV_Z] = fmt2(c.z());
        }
        g_ps.active_tab = PTAB_OBJECT;
        g_ps.scroll_y[PTAB_OBJECT] = 0; // Mostra imediatamente o card completo do Pick no topo
        set_panel_status("Pick: Obj #" + std::to_string(object_id) + " selecionado.", 0);
    } else {
        g_ps.pick.valid = false;
        set_panel_status("Pick: nenhum objeto atingido.", 0);
    }
}

void panel_reset_all_scene() {
    ensure_panel_init();
    g_auto_spin_360 = false;

    for (auto& obj : g_world.objects) {
        if (auto tr = std::dynamic_pointer_cast<TransformedObject>(obj)) {
            tr->reset_dynamic_transform();
        }
    }

    g_camera.reset();
    g_lighting.reset_toggles();
    g_picked_object_id = -1;
    g_picked_row       = -1;
    g_picked_col       = -1;
    g_ps.pick.valid    = false;
    g_ps.has_undo      = false;
    g_ps.undo_obj_id   = -1;
    g_ps.edit_field    = -1;

    panel_sync_from_camera();
    set_panel_status("Todo o cenario foi resetado ao estado inicial!", 1);
    std::cout << "\n>>> [Reset Completo] Todos os objetos, camera, luzes e Pick foram restaurados.\n";
    g_camera.print_status();
    g_lighting.print_status();

    g_needs_render = true;
    glutPostRedisplay();
}

void panel_toggle() {
    g_panel_visible = !g_panel_visible;
    g_ps.edit_field = -1;
    g_ps.dragging_scrollbar = false;
    int target_w = g_nCol + (g_panel_visible ? SIDEBAR_WIDTH : 0);
    glutReshapeWindow(target_w, g_nLin);
    glutPostRedisplay();
}

void panel_apply_camera() {
    double ex, ey, ez, ax, ay, az, ux, uy, uz, fd, x0, x1, y0, y1;
    if (!parse_d(g_ps.text[F_EYE_X], ex) || !parse_d(g_ps.text[F_EYE_Y], ey) || !parse_d(g_ps.text[F_EYE_Z], ez) ||
        !parse_d(g_ps.text[F_AT_X],  ax) || !parse_d(g_ps.text[F_AT_Y],  ay) || !parse_d(g_ps.text[F_AT_Z],  az) ||
        !parse_d(g_ps.text[F_UP_X],  ux) || !parse_d(g_ps.text[F_UP_Y],  uy) || !parse_d(g_ps.text[F_UP_Z],  uz) ||
        !parse_d(g_ps.text[F_CAM_D], fd) ||
        !parse_d(g_ps.text[F_CAM_XMIN], x0) || !parse_d(g_ps.text[F_CAM_XMAX], x1) ||
        !parse_d(g_ps.text[F_CAM_YMIN], y0) || !parse_d(g_ps.text[F_CAM_YMAX], y1)) {
        set_panel_status("Valor numerico invalido na Camera.", 2);
        glutPostRedisplay();
        return;
    }

    if (!g_camera.set_full_params(Point3(ex, ey, ez), Point3(ax, ay, az), Vec3(ux, uy, uz),
                                  fd, x0, x1, y0, y1)) {
        set_panel_status("Rejeitado: Eye=At, Up=0, d<=0 ou janela.", 2);
        std::cout << "[Painel Camera] Parametros rejeitados (Eye=At, Up=0, d<=0 ou janela invalida).\n";
        glutPostRedisplay();
        return;
    }

    g_auto_spin_360 = false;
    g_ps.edit_field = -1;
    g_picked_row    = -1;
    g_picked_col    = -1;
    set_panel_status("Camera atualizada com sucesso!", 1);
    std::cout << "\n>>> [Painel Camera] Eye/At/Up/d/Janela aplicados.\n";
    g_camera.print_status();
    g_needs_render = true;
    glutPostRedisplay();
}

bool panel_handle_mouse(int button, int state, int mouseX, int mouseY) {
    ensure_panel_init();

    // Roda do mouse no FreeGLUT (button 3 = rolar p/ cima, button 4 = rolar p/ baixo)
    if (state == GLUT_DOWN && (button == 3 || button == 4)) {
        if (g_panel_visible && mouseX >= g_nCol) {
            int delta = (button == 3) ? -42 : 42;
            g_ps.scroll_y[g_ps.active_tab] = std::max(0, g_ps.scroll_y[g_ps.active_tab] + delta);
            glutPostRedisplay();
            return true;
        }
        return false;
    }

    if (button != GLUT_LEFT_BUTTON) return false;

    if (state == GLUT_UP) {
        bool was_drag = g_ps.dragging_scrollbar;
        g_ps.dragging_scrollbar = false;
        if (was_drag) {
            glutPostRedisplay();
            return true;
        }
        return g_panel_visible && mouseX >= g_nCol;
    }

    return run_panel_pass(P_CLICK, mouseX, mouseY);
}

bool panel_handle_motion(int mouseX, int mouseY) {
    if (!g_ps.dragging_scrollbar) return false;
    bool consumed = run_panel_pass(P_DRAG, mouseX, mouseY);
    if (consumed) glutPostRedisplay();
    return consumed;
}

bool panel_handle_key(unsigned char key) {
    if (!g_panel_visible || g_ps.edit_field < 0) return false;

    int f = g_ps.edit_field;
    std::string& t = g_ps.text[f];

    if ((key >= '0' && key <= '9') || key == '-' || key == '.') {
        if (t.size() < 12) {
            t.push_back(static_cast<char>(key));
            if (f >= F_PIV_X && f <= F_PIV_Z) g_ps.pivot_mode = PIV_CUSTOM;
            if (f >= F_ROT_UX && f <= F_ROT_UZ) g_ps.axis_mode = AXIS_ARB;
            if (f >= F_MIR_PX && f <= F_MIR_NZ) g_ps.mirror_mode = MIR_CUSTOM;
        }
    } else if (key == 8 || key == 127) {
        if (!t.empty()) t.pop_back();
    } else if (key == 9) {
        int first = (g_ps.active_tab == PTAB_CAMERA) ? F_EYE_X : F_MOV_X;
        int last  = (g_ps.active_tab == PTAB_CAMERA) ? F_CAM_YMAX : F_MIR_NZ;
        g_ps.edit_field = (f >= last) ? first : (f + 1);
    } else if (key == 13) {
        if (f <= F_CAM_YMAX)                     panel_apply_camera();
        else if (f >= F_MOV_X && f <= F_MOV_Z)   do_apply_translation();
        else if (f >= F_PIV_X && f <= F_PIV_Z)   { g_ps.pivot_mode = PIV_CUSTOM; set_panel_status("Pivo custom definido.", 1); }
        else if (f >= F_ROT_UX && f <= F_ROT_ANG) do_apply_rotation();
        else if (f >= F_SC_X && f <= F_SC_Z)     do_apply_scale();
        else if (f >= F_MIR_PX && f <= F_MIR_NZ) do_apply_mirror();
        g_ps.edit_field = -1;
    } else if (key == 27) {
        g_ps.edit_field = -1;
    }

    glutPostRedisplay();
    return true;
}

void draw_control_panel() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, g_win_w, 0, g_win_h, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    run_panel_pass(P_DRAW, 0, 0);

    glDisable(GL_BLEND);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

// ----------------------------------------------------------------------------
// FUNCAO DE PICK (Obrigatoria) + Exibicao Completa na Interface
// ----------------------------------------------------------------------------
void mouse_click_callback(int button, int state, int mouseX, int mouseY) {
    // Eventos do painel lateral (botoes, campos, abas, barra e roda do mouse)
    if (panel_handle_mouse(button, state, mouseX, mouseY)) {
        glutPostRedisplay();
        return;
    }

    if (button != GLUT_LEFT_BUTTON || state != GLUT_DOWN) {
        return;
    }

    int col = mouseX;
    int row = (g_nLin - 1) - mouseY;

    if (col < 0 || col >= g_nCol || row < 0 || row >= g_nLin) {
        return;
    }

    Ray pick_ray = g_camera.get_ray(row, col, g_nCol, g_nLin);
    HitRecord rec;
    const double INF = std::numeric_limits<double>::infinity();

    std::cout << "\n============================================================\n";
    std::cout << " [PICK] Clique do Mouse em (mouseX=" << mouseX << ", mouseY=" << mouseY << ")\n";
    std::cout << "        Pixel Convertido (col=" << col << ", row=" << row << ")\n";
    std::cout << "        Raio Disparado: Origem=" << pick_ray.origin()
              << " | Direcao=" << pick_ray.direction() << "\n";

    if (g_world.hit(pick_ray, 0.001, INF, rec)) {
        g_picked_row = row;
        g_picked_col = col;

        bool in_first_octant = (rec.p.x() > 0.0 && rec.p.y() > 0.0 && rec.p.z() > 0.0);

        // Grava TODAS as informacoes do Pick para exibicao imediata na interface
        PickDetails& pk  = g_ps.pick;
        pk.valid         = true;
        pk.mouse_x       = mouseX;
        pk.mouse_y       = mouseY;
        pk.col           = col;
        pk.row           = row;
        pk.object_id     = rec.object_id;
        pk.object_name   = rec.object_name;
        pk.object_type   = rec.object_type;
        pk.t_hit         = rec.t;
        pk.hit_point     = rec.p;
        pk.hit_normal    = rec.normal;
        pk.u             = rec.u;
        pk.v             = rec.v;
        pk.hit_in_octant = in_first_octant;
        pk.has_material  = (rec.mat != nullptr);
        if (rec.mat != nullptr) {
            pk.material_id   = rec.mat->material_id;
            pk.material_name = rec.mat->name;
            pk.ka            = rec.mat->ka;
            pk.kd            = rec.mat->kd;
            pk.ks            = rec.mat->ks;
            pk.shininess     = rec.mat->shininess;
            pk.has_texture   = rec.mat->has_texture();
        }

        panel_on_object_picked(rec.object_id);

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
        g_picked_row = -1;
        g_picked_col = -1;
        panel_on_object_picked(-1);
        std::cout << " -> RESULTADO: Nenhum objeto atingido (raio foi para o fundo/ceu).\n";
        std::cout << "============================================================\n";
    }

    g_needs_render = true;
    glutPostRedisplay();
}

void mouse_motion_callback(int mouseX, int mouseY) {
    panel_handle_motion(mouseX, mouseY);
}

// ----------------------------------------------------------------------------
// Callback de Exibicao do GLUT
// ----------------------------------------------------------------------------
void display_callback() {
    if (g_needs_render) {
        render_raycasting();
        g_needs_render = false;
        if (g_ps.edit_field < 0) panel_sync_from_camera();
    }

    glClear(GL_COLOR_BUFFER_BIT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glRasterPos2i(0, 0);
    glDrawPixels(g_nCol, g_nLin, GL_RGB, GL_UNSIGNED_BYTE, g_pixel_buffer);
    draw_control_panel();
    glutSwapBuffers();
}

// ----------------------------------------------------------------------------
// Callback de Redimensionamento da Janela
// Garante resolucao minima da CENA >= 500x500 mesmo com o painel lateral aberto
// ----------------------------------------------------------------------------
void reshape_callback(int w, int h) {
    int sidebar = g_panel_visible ? SIDEBAR_WIDTH : 0;
    int min_w   = MIN_WINDOW_WIDTH + sidebar;
    int min_h   = MIN_WINDOW_HEIGHT;

    int new_win_w = std::max(min_w, w);
    int new_win_h = std::max(min_h, h);

    if (new_win_w != w || new_win_h != h) {
        glutReshapeWindow(new_win_w, new_win_h);
    }

    int new_scene_w = new_win_w - sidebar;
    int new_scene_h = new_win_h;

    g_win_w = new_win_w;
    g_win_h = new_win_h;

    if (new_scene_w != g_nCol || new_scene_h != g_nLin) {
        g_nCol = new_scene_w;
        g_nLin = new_scene_h;
        delete[] g_pixel_buffer;
        g_pixel_buffer = new GLubyte[g_nCol * g_nLin * 3];
        g_picked_row = -1;
        g_picked_col = -1;
    }

    glViewport(0, 0, g_win_w, g_win_h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, g_win_w, 0, g_win_h, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    g_needs_render = true;
    glutPostRedisplay();
}

// ----------------------------------------------------------------------------
// Controles de Teclado (preserva 100% dos atalhos existentes)
// ----------------------------------------------------------------------------
void keyboard_callback(unsigned char key, int, int) {
    if (panel_handle_key(key)) return;

    const double move_step = 0.8;
    Vec3 forward_xz(-g_camera.w.x(), 0.0, -g_camera.w.z());
    if (forward_xz.length_squared() > 1e-6) {
        forward_xz = unit_vector(forward_xz);
    } else {
        forward_xz = Vec3(0.0, 0.0, -1.0);
    }
    Vec3 right_xz = unit_vector(Vec3(g_camera.u.x(), 0.0, g_camera.u.z()));

    switch (key) {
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

        case 'g':
        case 'G':
            toggle_auto_spin_360();
            return;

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

        case 'r':
        case 'R':
            g_auto_spin_360 = false;
            g_camera.reset();
            g_picked_object_id = -1;
            g_ps.pick.valid = false;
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
// Teclas Especiais (Setas do Teclado): Orbitam Eye ao redor de At
// ----------------------------------------------------------------------------
void special_keys_callback(int key, int, int) {
    const double orbit_step = M_PI / 18.0;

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
// MENU POP-UP DO GLUT (Botao Direito do Mouse)
// ----------------------------------------------------------------------------
static void glut_menu_handler(int option) {
    auto sel_obj = Cenario::find_object_by_id(g_world, g_picked_object_id);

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
            std::cout << "\n>>> [Menu] Modo Solo: Holofote Spot + Ambiente.\n";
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

        case MENU_OBJ_MOVE_PX:
            apply_live_transform_checked(sel_obj, Mat4::translation(1.0, 0.0, 0.0), "Mover +1 em X");
            break;
        case MENU_OBJ_MOVE_NX:
            apply_live_transform_checked(sel_obj, Mat4::translation(-1.0, 0.0, 0.0), "Mover -1 em X");
            break;
        case MENU_OBJ_MOVE_PZ:
            apply_live_transform_checked(sel_obj, Mat4::translation(0.0, 0.0, 1.0), "Mover +1 em Z");
            break;
        case MENU_OBJ_MOVE_NZ:
            apply_live_transform_checked(sel_obj, Mat4::translation(0.0, 0.0, -1.0), "Mover -1 em Z");
            break;
        case MENU_OBJ_ROT_Y30:
            if (sel_obj) apply_live_transform_checked(sel_obj,
                Transform::around_pivot(sel_obj->current_center(), Mat4::rotation_y(deg_to_rad(30.0))),
                "Rotacao +30deg Y");
            else set_panel_status("Selecione um objeto (Pick) primeiro.", 2);
            break;
        case MENU_OBJ_ROT_X30:
            if (sel_obj) apply_live_transform_checked(sel_obj,
                Transform::around_pivot(sel_obj->current_center(), Mat4::rotation_x(deg_to_rad(30.0))),
                "Rotacao +30deg X");
            else set_panel_status("Selecione um objeto (Pick) primeiro.", 2);
            break;
        case MENU_OBJ_ROT_ARB30:
            if (sel_obj) apply_live_transform_checked(sel_obj,
                Transform::around_pivot(sel_obj->current_center(), Mat4::rotation_axis(Vec3(1.0, 1.0, 1.0), deg_to_rad(30.0))),
                "Rotacao +30deg Eixo (1,1,1)");
            else set_panel_status("Selecione um objeto (Pick) primeiro.", 2);
            break;
        case MENU_OBJ_SCALE_UP:
            if (sel_obj) apply_live_transform_checked(sel_obj,
                Transform::around_pivot(sel_obj->current_center(), Mat4::scale(1.25)),
                "Escala 1.25x");
            else set_panel_status("Selecione um objeto (Pick) primeiro.", 2);
            break;
        case MENU_OBJ_SCALE_DN:
            if (sel_obj) apply_live_transform_checked(sel_obj,
                Transform::around_pivot(sel_obj->current_center(), Mat4::scale(0.80)),
                "Escala 0.80x");
            else set_panel_status("Selecione um objeto (Pick) primeiro.", 2);
            break;
        case MENU_OBJ_MIRROR_X10:
            apply_live_transform_checked(sel_obj, Mat4::reflection(Point3(10.0, 2.0, 10.0), Vec3(1.0, 0.0, 0.0)), "Espelho X=10");
            break;
        case MENU_OBJ_MIRROR_Z10:
            apply_live_transform_checked(sel_obj, Mat4::reflection(Point3(10.0, 2.0, 10.0), Vec3(0.0, 0.0, 1.0)), "Espelho Z=10");
            break;
        case MENU_OBJ_MIRROR_INC:
            apply_live_transform_checked(sel_obj, Mat4::reflection(Point3(10.0, 2.0, 10.0), Vec3(1.0, -0.15, -1.0)), "Espelho Inclinado");
            break;
        case MENU_OBJ_UNDO:
            do_undo_object();
            break;
        case MENU_OBJ_RESET:
            do_reset_object();
            break;

        case MENU_CLEAR_PICK:
            g_picked_row = -1;
            g_picked_col = -1;
            panel_on_object_picked(-1);
            g_needs_render = true;
            glutPostRedisplay();
            break;
        case MENU_TOGGLE_PANEL:
            panel_toggle();
            break;
        case MENU_RESET_CAMERA:
            keyboard_callback('R', 0, 0);
            break;
        case MENU_RESET_ALL_SCENE:
            panel_reset_all_scene();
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

    int submenu_objeto = glutCreateMenu(glut_menu_handler);
    glutAddMenuEntry("Mover +1.0 em X", MENU_OBJ_MOVE_PX);
    glutAddMenuEntry("Mover -1.0 em X", MENU_OBJ_MOVE_NX);
    glutAddMenuEntry("Mover +1.0 em Z", MENU_OBJ_MOVE_PZ);
    glutAddMenuEntry("Mover -1.0 em Z", MENU_OBJ_MOVE_NZ);
    glutAddMenuEntry("Rotacionar +30 deg em Y (Centro Obj)", MENU_OBJ_ROT_Y30);
    glutAddMenuEntry("Rotacionar +30 deg em X (Centro Obj)", MENU_OBJ_ROT_X30);
    glutAddMenuEntry("Rotacionar +30 deg Eixo Arbitrario (1,1,1)", MENU_OBJ_ROT_ARB30);
    glutAddMenuEntry("Escalar 1.25x (Centro Obj)", MENU_OBJ_SCALE_UP);
    glutAddMenuEntry("Escalar 0.80x (Centro Obj)", MENU_OBJ_SCALE_DN);
    glutAddMenuEntry("Espelhar no Plano X = 10", MENU_OBJ_MIRROR_X10);
    glutAddMenuEntry("Espelhar no Plano Z = 10", MENU_OBJ_MIRROR_Z10);
    glutAddMenuEntry("Espelhar em Plano Inclinado", MENU_OBJ_MIRROR_INC);
    glutAddMenuEntry("Desfazer Ultima Transformacao", MENU_OBJ_UNDO);
    glutAddMenuEntry("Resetar Objeto Selecionado", MENU_OBJ_RESET);

    glutCreateMenu(glut_menu_handler);
    glutAddSubMenu("Objeto Selecionado (Pick)", submenu_objeto);
    glutAddSubMenu("Modo de Projecao", submenu_projecao);
    glutAddSubMenu("Presets de Pontos de Fuga", submenu_pontos_fuga);
    glutAddSubMenu("Iluminacao Phong, Sombras e Texturas", submenu_luzes);
    glutAddSubMenu("Zoom e Distancia Focal", submenu_zoom);
    glutAddMenuEntry("Iniciar/Pausar Giro 360 Automatico [Tecla G]", MENU_TOGGLE_AUTO_SPIN_360);
    glutAddMenuEntry("Limpar Selecao do Pick", MENU_CLEAR_PICK);
    glutAddMenuEntry("Mostrar/Ocultar Painel Lateral [Tecla F]", MENU_TOGGLE_PANEL);
    glutAddMenuEntry("Resetar Camera [Tecla R]", MENU_RESET_CAMERA);
    glutAddMenuEntry("Resetar Todo o Cenario", MENU_RESET_ALL_SCENE);
    glutAddMenuEntry("Sair [ESC / X]", MENU_EXIT);

    glutAttachMenu(GLUT_RIGHT_BUTTON);
}

void print_controls_help() {
    std::cout << "\n====================================================================\n";
    std::cout << "   MOTOR DE RAY CASTING EM C++ (CPU + OpenMP)                       \n";
    std::cout << "====================================================================\n";
    std::cout << " [JANELA DIVIDIDA]\n";
    std::cout << "  - Esquerda        : Cena 3D (600x600 inicial, minimo 500x500)\n";
    std::cout << "  - Direita         : Painel Lateral (360x600, 3 abas + Scroll)\n\n";
    std::cout << " [MOUSE]\n";
    std::cout << "  - Clique Esquerdo : FUNCAO DE PICK (mostra dados completos na aba Objeto)\n";
    std::cout << "  - Roda do Mouse   : Rolar opcoes dentro do painel lateral direito\n";
    std::cout << "  - Clique Direito  : Abre MENU POP-UP interativo do GLUT\n\n";
    std::cout << " [PROJECOES E PONTOS DE FUGA]\n";
    std::cout << "  - Teclas P/O/B/C  : Perspectiva / Ortografica / Obliqua Cabinet / Cavaleira\n";
    std::cout << "  - Teclas 1 / 2 / 3: Presets de 1, 2 e 3 Pontos de Fuga\n\n";
    std::cout << " [ILUMINACAO DE PHONG, SOMBRAS E TEXTURAS]\n";
    std::cout << "  - Teclas 4/5/6/7  : Ambiente / Pontual / Direcional / Spot\n";
    std::cout << "  - Teclas 8 / 9 / L: Sombras / Texturas / Reativar Todas\n\n";
    std::cout << " [ZOOM, CAMERA E PAINEL]\n";
    std::cout << "  - + / - e [ / ]   : Zoom (Janela) e Distancia Focal (d)\n";
    std::cout << "  - WASD/QE/Setas   : Mover e Orbitar 360 graus ao redor de At\n";
    std::cout << "  - Teclas G / F / R: Giro 360 Auto / Ocultar Painel / Resetar Camera\n";
    std::cout << "  - Tecla H / ESC   : Ajuda / Encerrar programa\n";
    std::cout << "====================================================================\n";
}

void cleanup_resources() {
    delete[] g_pixel_buffer;
    g_pixel_buffer = nullptr;
}
