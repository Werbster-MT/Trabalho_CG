#ifndef CAM_H
#define CAM_H

#include "../vectors/vec.h"
#include "../ray/ray.h"
#include <cmath>
#include <iostream>
#include <string>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// Modulo: src/camera/cam.h
// Descricao:
//   Implementa a Camera Virtual completa do Motor de Ray Casting:
//   1. Parametros extrinsecos: Eye (posicao), At (ponto de visada) e Up (orientacao)
//   2. Parametros intrinsecos: distancia focal (d) e janela (xmin, xmax, ymin, ymax)
//   3. Calculo da base ortonormal da camera (u, v, w) pela regra da mao direita
//   4. Geracao de raios para 3 tipos de projecao:
//      - Perspectiva (obrigatorio)
//      - Ortografica (bonus)
//      - Obliqua     (bonus: Cavaleira L=1.0 e Cabinet L=0.5, angulo alpha)
//   5. Zoom In e Zoom Out (alterando os limites da janela xmin..xmax, ymin..ymax
//      ou alterando diretamente a distancia focal d)
//   6. Presets para demonstrar 1, 2 e 3 Pontos de Fuga olhando para o centro
//      do cenario no 1o octante (10, 2, 10).
// ============================================================================

enum class Projecao {
    PERSPECTIVA,
    ORTOGRAFICA,
    OBLIQUA
};

class Camera {
public:
    // --- Parametros Extrinsecos (Posicao e Orientacao no Mundo) ---
    Point3 eye; // Posicao do observador / centro de projecao (Eye)
    Point3 at;  // Ponto de visada para onde a camera aponta (LookAt)
    Vec3   up;  // Vetor View-Up que indica a direcao vertical "para cima"

    // --- Base Ortonormal da Camera (Sistema de Coordenadas da Camera) ---
    // u = eixo Xc (aponta para a direita da camera)
    // v = eixo Yc (aponta para cima da camera)
    // w = eixo Zc (aponta na direcao oposta ao olhar, isto e, de At para Eye)
    Vec3 u, v, w;

    // --- Parametros Intrinsecos (Janela de Visualizacao e Distancia Focal) ---
    double d;                      // Distancia focal (distancia de Eye ate o plano da janela)
    double xmin, xmax, ymin, ymax; // Limites da janela no espaco da camera

    // --- Modo de Projecao e Parametros da Projecao Obliqua ---
    Projecao projecao;
    double   obliqua_alpha; // Angulo de inclinacao dos raios obliquos (em radianos)
    double   obliqua_L;     // Fator de escala de profundidade: 0.5 (Cabinet) ou 1.0 (Cavaleira)

    // Construtor padrao: ja inicia no Preset de 3 Pontos de Fuga olhando para (10, 2, 10)
    Camera() {
        reset();
    }

    // ------------------------------------------------------------------------
    // Configura a camera com Eye, At, Up, distancia focal d e janela
    // ------------------------------------------------------------------------
    void configure(const Point3& lookfrom, const Point3& lookat, const Vec3& vup,
                   double focal_d, double win_xmin, double win_xmax,
                   double win_ymin, double win_ymax) {
        eye  = lookfrom;
        at   = lookat;
        up   = vup;
        d    = focal_d;
        xmin = win_xmin;
        xmax = win_xmax;
        ymin = win_ymin;
        ymax = win_ymax;
        update_basis();
    }

    // ------------------------------------------------------------------------
    // ALTERACAO DINAMICA DE Eye / At / Up (usada pelo painel visual da janela)
    // ------------------------------------------------------------------------
    // Mantem inalterados: modo de projecao, distancia focal d e janela
    // (xmin, xmax, ymin, ymax). Recalcula apenas a base (u, v, w).
    // Validacoes (somente estas):
    //   - Eye != At  (senao w = (Eye - At)/||Eye - At|| seria 0/0)
    //   - Up nao nulo (senao cross(Up, w) seria sempre o vetor nulo)
    // NAO restringe o sinal das coordenadas de Eye: a regra do 1o octante
    // vale apenas para os OBJETOS do cenario, nao para a camera.
    // Retorna true se aplicou, false se os dados foram rejeitados.
    // ------------------------------------------------------------------------
    bool set_eye_at(const Point3& eye_new, const Point3& at_new, const Vec3& up_new) {
        const double eps = 1e-12;
        // "!(x > eps)" tambem rejeita NaN
        if (!((eye_new - at_new).length_squared() > eps)) return false;
        if (!(up_new.length_squared() > eps)) return false;

        Vec3 dir_w  = unit_vector(eye_new - at_new);
        Vec3 up_u   = unit_vector(up_new);
        if (std::fabs(dot(dir_w, up_u)) > 0.999) {
            std::cout << "  [Aviso Camera] Up paralelo a (Eye - At) (ex: vista de topo); "
                      << "aplicando vetor de referencia seguro interno.\n";
        }

        eye = eye_new;
        at  = at_new;
        up  = up_new;
        update_basis();
        return true;
    }

    // ------------------------------------------------------------------------
    // ALTERACAO DINAMICA COMPLETA (Eye, At, Up, d, xmin, xmax, ymin, ymax)
    // Mantem o modo de projecao atual, valida Eye != At, Up != 0, d > 0 e
    // limites de janela validos, e protege contra Up paralelo a (Eye - At).
    // ------------------------------------------------------------------------
    bool set_full_params(const Point3& eye_new, const Point3& at_new, const Vec3& up_new,
                         double d_new, double xmin_new, double xmax_new,
                         double ymin_new, double ymax_new) {
        const double eps = 1e-12;
        if (!((eye_new - at_new).length_squared() > eps)) return false;
        if (!(up_new.length_squared() > eps)) return false;
        if (!(std::isfinite(d_new) && d_new > 1e-4)) return false;
        if (!(std::isfinite(xmin_new) && std::isfinite(xmax_new) && xmax_new > xmin_new + 1e-4)) return false;
        if (!(std::isfinite(ymin_new) && std::isfinite(ymax_new) && ymax_new > ymin_new + 1e-4)) return false;

        Vec3 dir_w = unit_vector(eye_new - at_new);
        Vec3 up_u  = unit_vector(up_new);
        if (std::fabs(dot(dir_w, up_u)) > 0.999) {
            std::cout << "  [Aviso Camera] Up paralelo a (Eye - At); "
                      << "aplicando vetor de referencia seguro interno.\n";
        }

        eye  = eye_new;
        at   = at_new;
        up   = up_new;
        d    = d_new;
        xmin = xmin_new;
        xmax = xmax_new;
        ymin = ymin_new;
        ymax = ymax_new;
        update_basis();
        return true;
    }

    // ------------------------------------------------------------------------
    // CALCULO DA BASE ORTONORMAL DA CAMERA (u, v, w)
    // ------------------------------------------------------------------------
    // Dado o ponto do observador (Eye), o ponto alvo (At) e o vetor vertical (Up):
    //
    // 1) Vetor w (eixo +Zc da camera):
    //    Aponta na direcao OPOSTA ao vetor de visada (aponta de At para Eye),
    //    seguindo a convencao classica do OpenGL onde a camera olha para -Zc:
    //        w = normalize(Eye - At)
    //
    // 2) Vetor u (eixo +Xc da camera, aponta para a direita):
    //    Obtido pelo produto vetorial entre o vetor Up do mundo e o vetor w,
    //    pois o produto vetorial (Up x w) gera um vetor perpendicular ao plano
    //    formado por Up e w:
    //        u = normalize(Up x w)
    //
    // 3) Vetor v (eixo +Yc da camera, aponta para cima real da camera):
    //    Obtido pelo produto vetorial (w x u). Como w e u ja sao unitarios e
    //    mutuamente ortogonais, v = w x u ja nasce unitario e ortogonal a ambos!
    // ------------------------------------------------------------------------
    void update_basis() {
        w = unit_vector(eye - at);

        // Protecao contra vetor Up paralelo a direcao de visada (Eye - At):
        // Se |dot(w, unit(up))| > 0.999 (ex: vista de topo com mesmo X e Z),
        // substitui internamente por (0, 0, -1) (ou (1, 0, 0) se paralelo a Z)
        // para nunca gerar divisao por zero ou tela preta.
        Vec3 safe_up = unit_vector(up);
        if (safe_up.length_squared() < 1e-12 || std::fabs(dot(w, safe_up)) > 0.999) {
            safe_up = Vec3(0.0, 0.0, -1.0);
            if (std::fabs(dot(w, safe_up)) > 0.999) {
                safe_up = Vec3(1.0, 0.0, 0.0);
            }
        }

        u = unit_vector(cross(safe_up, w));
        v = cross(w, u);
    }

    // ------------------------------------------------------------------------
    // CONVERSAO DE PIXEL (row, col) PARA COORDENADAS DA JANELA (xc, yc)
    // ------------------------------------------------------------------------
    // A janela no espaco da camera mede [xmin, xmax] na horizontal e
    // [ymin, ymax] na vertical, dividida em (nCol x nLin) pixels.
    // Somamos +0.5 para disparar o raio exatamente pelo CENTRO de cada pixel:
    //   Dx = (xmax - xmin) / nCol
    //   Dy = (ymax - ymin) / nLin
    //   xc = xmin + (col + 0.5) * Dx
    //   yc = ymin + (row + 0.5) * Dy
    // (Observacao: row = 0 corresponde a linha inferior da imagem no OpenGL e
    //  row = nLin - 1 corresponde a linha superior).
    // ------------------------------------------------------------------------
    void pixel_to_window(int row, int col, int nCol, int nLin, double& xc, double& yc) const {
        double dx = (xmax - xmin) / static_cast<double>(nCol);
        double dy = (ymax - ymin) / static_cast<double>(nLin);

        xc = xmin + (static_cast<double>(col) + 0.5) * dx;
        yc = ymin + (static_cast<double>(row) + 0.5) * dy;
    }

    // ------------------------------------------------------------------------
    // GERACAO DE RAIOS NAS 3 PROJECOES (MODELO MATEMATICO)
    // ------------------------------------------------------------------------
    // Recebe a linha (row) e coluna (col) do frame buffer e retorna o raio
    // P(t) = O + t * dir correspondente no espaco do mundo:
    //
    // 1. PROJECAO PERSPECTIVA (Obrigatoria):
    //    - Centro de Projecao finito localizado em Eye.
    //    - Todos os raios tem a MESMA ORIGEM:
    //          O = Eye
    //    - O plano de projecao (janela) fica a uma distancia focal `d` a frente
    //      da camera (no sentido -w). Assim, a DIRECAO varia de pixel para pixel:
    //          dir = normalize(xc * u + yc * v - d * w)
    //    - Consequencia geometrica: causa escorco perspectivo (objetos distantes
    //      diminuem de tamanho) e retas paralelas nao paralelas a janela
    //      convergem para Pontos de Fuga.
    //
    // 2. PROJECAO ORTOGRAFICA (Bonus):
    //    - Centro de Projecao no infinito (projecao paralela ortogonal).
    //    - Todos os raios sao PARALELOS entre si e PERPENDICULARES ao plano da
    //      janela, logo todos tem a MESMA DIRECAO:
    //          dir = -w
    //    - O que varia de pixel para pixel e a ORIGEM do raio sobre o plano da
    //      janela da camera:
    //          O = Eye + Xc * u + Yc * v
    //      (onde Xc, Yc sao escalados pela razao distancia_alvo / d para manter
    //       a cena do mesmo tamanho aparente ao alternar entre Perspectiva e Ortografica).
    //    - Consequencia geometrica: preserva medidas e paralelismo; NAO possui
    //      pontos de fuga.
    //
    // 3. PROJECAO OBLIQUA (Bonus):
    //    - Projecao paralela em que os raios sao PARALELOS entre si, porem
    //      INCLINADOS (obliquos) em relacao a normal do plano de projecao.
    //    - A direcao fixa do raio recebe um deslocamento lateral controlado pelo
    //      fator L (L = 0.5 para Cabinet, L = 1.0 para Cavaleira) e pelo angulo alpha:
    //          dir = normalize(L * cos(alpha) * u + L * sin(alpha) * v - w)
    //    - A origem varia por pixel no plano da camera (com compensacao da
    //      profundidade media ate o ponto At para manter o cenario centralizado):
    //          O = Eye + (Xc - L*cos(alpha)*dist_alvo)*u + (Yc - L*sin(alpha)*dist_alvo)*v
    // ------------------------------------------------------------------------
    Ray get_ray(int row, int col, int nCol, int nLin) const {
        double xc = 0.0, yc = 0.0;
        pixel_to_window(row, col, nCol, nLin, xc, yc);

        if (projecao == Projecao::PERSPECTIVA) {
            Point3 origin = eye;
            Vec3   dir    = unit_vector(xc * u + yc * v - d * w);
            return Ray(origin, dir);
        }

        // Para projecoes paralelas (Ortografica e Obliqua), escalamos a janela
        // pela razao (distancia ate o ponto At / d) para que o campo de visao
        // enquadre exatamente a mesma regiao vista na projecao perspectiva:
        double target_dist = (eye - at).length();
        double parallel_scale = (d > 1e-6) ? (target_dist / d) : 1.0;
        double Xc = xc * parallel_scale;
        double Yc = yc * parallel_scale;

        if (projecao == Projecao::ORTOGRAFICA) {
            Point3 origin = eye + Xc * u + Yc * v;
            Vec3   dir    = -w; // Direcao constante e ortogonal ao plano da janela
            return Ray(origin, dir);
        }

        // Projecao OBLIQUA (Cabinet L=0.5 ou Cavaleira L=1.0)
        double sh_x = obliqua_L * std::cos(obliqua_alpha);
        double sh_y = obliqua_L * std::sin(obliqua_alpha);

        // Compensamos o deslocamento obliquo na distancia do alvo (At) para que
        // o centro do cenario no 1o octante continue centralizado na tela:
        Point3 origin = eye + (Xc - sh_x * target_dist) * u
                            + (Yc - sh_y * target_dist) * v;
        Vec3   dir    = unit_vector(sh_x * u + sh_y * v - w);
        return Ray(origin, dir);
    }

    // ------------------------------------------------------------------------
    // FUNCOES DE ZOOM IN E ZOOM OUT
    // ------------------------------------------------------------------------
    // Metodo 1: Alterando os limites da janela (xmin, xmax, ymin, ymax).
    // Vantagem: Funciona de forma uniforme nas 3 projecoes (Perspectiva,
    // Ortografica e Obliqua).
    // - Zoom In:  estreita a janela (multiplica limites por fator < 1)
    // - Zoom Out: amplia a janela   (multiplica limites por fator > 1)
    // ------------------------------------------------------------------------
    void zoom_in(double factor = 0.85) {
        if ((xmax - xmin) < 0.2) return; // Evita zoom excessivo
        xmin *= factor;
        xmax *= factor;
        ymin *= factor;
        ymax *= factor;
    }

    void zoom_out(double factor = 1.18) {
        if ((xmax - xmin) > 30.0) return; // Evita zoom out excessivo
        xmin *= factor;
        xmax *= factor;
        ymin *= factor;
        ymax *= factor;
    }

    // Metodo 2: Alterando diretamente a distancia focal `d`
    // - Aumentar `d` afasta a janela do Eye -> estreita o FOV (Zoom In / Teleobjetiva)
    // - Diminuir `d` aproxima a janela do Eye -> abre o FOV (Zoom Out / Grande Angular)
    void change_focal_distance(double delta) {
        double new_d = d + delta;
        if (new_d >= 0.3 && new_d <= 15.0) {
            d = new_d;
        }
    }

    // ------------------------------------------------------------------------
    // PRESETS DE PONTOS DE FUGA (1, 2 e 3 Pontos de Fuga no 1o Octante)
    // ------------------------------------------------------------------------
    // O centro logico da cena de teste fica no 1o octante em (10, 2, 10).
    // Todos os pontos (Eye e At) possuem coordenadas (x > 0, y > 0, z > 0).
    //
    // - 1 Ponto de Fuga:
    //   Camera posicionada de frente, paralela a face XY do bloco central:
    //   Eye = (10.0, 2.2, 22.0) olhando para At = (10.0, 2.2, 10.0).
    //   Aqui o vetor w = (0, 0, 1) e paralelo ao eixo Z. As retas paralelas a
    //   X e a Y sao paralelas ao plano da imagem (nao convergem), e APENAS as
    //   retas paralelas ao eixo Z convergem para 1 unico ponto de fuga central!
    //
    // - 2 Pontos de Fuga:
    //   Camera na MESMA altura Y = 2.2 do ponto de visada, mas posicionada na
    //   diagonal horizontal (X e Z diferentes de At):
    //   Eye = (19.5, 2.2, 19.5) olhando para At = (10.0, 2.2, 10.0).
    //   Aqui o plano da janela e vertical (paralelo ao eixo Y), portanto as
    //   arestas verticais (paralelas a Y) continuam verticais na imagem, mas
    //   as retas paralelas aos eixos X e Z cortam o plano da imagem e convergem
    //   para 2 pontos de fuga no horizonte (um a esquerda e outro a direita)!
    //
    // - 3 Pontos de Fuga:
    //   Camera deslocada na diagonal horizontal (X e Z) E inclinada
    //   verticalmente (olhando do alto Y = 12.0 para baixo Y = 2.0):
    //   Eye = (19.0, 12.0, 19.0) olhando para At = (10.0, 2.0, 10.0).
    //   Agora o vetor w tem componentes nao-nulas nos tres eixos (wx, wy, wz != 0).
    //   Nenhum dos eixos X, Y ou Z e paralelo ao plano de projecao, fazendo com
    //   que as retas paralelas a X, Y e Z convirjam para 3 pontos de fuga!
    // ------------------------------------------------------------------------
    void preset_1_ponto_fuga() {
        projecao = Projecao::PERSPECTIVA;
        configure(
            Point3(10.0, 2.2, 22.0), // Eye: alinhado em X=10 e Y=2.2 (1o octante)
            Point3(10.0, 2.2, 10.0), // At:  centro do cenario no 1o octante
            Vec3(0.0, 1.0, 0.0),     // Up:  eixo Y
            2.0,                     // d:   distancia focal
            -1.6, 1.6, -1.6, 1.6     // janela simetrica
        );
    }

    void preset_2_pontos_fuga() {
        projecao = Projecao::PERSPECTIVA;
        configure(
            Point3(19.5, 2.2, 19.5), // Eye: mesma altura Y=2.2, diagonal em X e Z
            Point3(10.0, 2.2, 10.0), // At:  mesma altura Y=2.2 no 1o octante
            Vec3(0.0, 1.0, 0.0),     // Up:  eixo Y
            2.0,
            -1.6, 1.6, -1.6, 1.6
        );
    }

    void preset_3_pontos_fuga() {
        projecao = Projecao::PERSPECTIVA;
        configure(
            Point3(19.0, 12.0, 19.0), // Eye: diagonal em X,Z e elevado em Y=12.0
            Point3(10.0, 2.0, 10.0),  // At:  centro do cenario em Y=2.0
            Vec3(0.0, 1.0, 0.0),      // Up:  eixo Y
            2.0,
            -1.6, 1.6, -1.6, 1.6
        );
    }

    void reset() {
        obliqua_alpha = M_PI / 4.0; // 45 graus
        obliqua_L     = 0.5;        // Cabinet por padrao (0.5 = Cabinet, 1.0 = Cavaleira)
        preset_3_pontos_fuga();
    }

    // ------------------------------------------------------------------------
    // MOVIMENTACAO INTERATIVA DA CAMERA (Teclado WASD / QE / Setas)
    // Permite orbita completa de 360 graus ao redor do cenario no 1o octante,
    // mantendo Eye acima do nivel do piso (y > 0.25).
    // ------------------------------------------------------------------------
    void translate_camera(const Vec3& delta) {
        Point3 new_eye = eye + delta;
        Point3 new_at  = at  + delta;

        if (new_eye.y() > 0.25) {
            eye = new_eye;
            at  = new_at;
            update_basis();
        }
    }

    // Orbita a camera horizontalmente em 360 graus livres em torno do eixo Y passando por At
    void orbit_horizontal(double angle_rad) {
        Vec3 offset = eye - at;
        double cos_a = std::cos(angle_rad);
        double sin_a = std::sin(angle_rad);

        double nx =  offset.x() * cos_a + offset.z() * sin_a;
        double nz = -offset.x() * sin_a + offset.z() * cos_a;

        eye = Point3(at.x() + nx, eye.y(), at.z() + nz);
        update_basis();
    }

    // Altera a altura (eixo Y) do Eye mantendo o foco em At
    void elevate_eye(double dy) {
        if (eye.y() + dy > 0.3) {
            eye[1] += dy;
            update_basis();
        }
    }

    std::string projection_name() const {
        switch (projecao) {
            case Projecao::PERSPECTIVA: return "PERSPECTIVA";
            case Projecao::ORTOGRAFICA: return "ORTOGRAFICA";
            case Projecao::OBLIQUA:
                return (std::fabs(obliqua_L - 0.5) < 0.01)
                    ? "OBLIQUA (Cabinet: L=0.5, alpha=45 graus)"
                    : "OBLIQUA (Cavaleira: L=1.0, alpha=45 graus)";
        }
        return "DESCONHECIDA";
    }

    void print_status() const {
        std::cout << "  [Camera] Projecao: " << projection_name() << "\n"
                  << "           Eye = " << eye << " | At = " << at << " | Up = " << up << "\n"
                  << "           Base Ortonormal: u=" << u << ", v=" << v << ", w=" << w << "\n"
                  << "           d = " << d << " | Janela = [" << xmin << ", " << xmax
                  << "] x [" << ymin << ", " << ymax << "]\n";
    }
};

#endif // CAM_H
