#ifndef PHONG_H
#define PHONG_H

#include "../vectors/vec.h"
#include "../ray/ray.h"
#include "../objects/hittable.h"
#include "../material/material.h"
#include "light.h"
#include "luz_pontual.h"
#include "luz_dir.h"
#include "luz_spot.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

// ============================================================================
// Modulo: src/colors/phong.h (Pessoa 3)
// Descricao:
//   Implementa o Modelo de Reflexao Local de Phong completo acoplado ao
//   lancamento de Raios de Sombra (Shadow Rays) para multiplas fontes de luz:
//   - Luz Ambiente   (obrigatoria)
//   - Luz Pontual    (obrigatoria)
//   - Luz Direcional (bonus +0.5)
//   - Luz Spot       (bonus +1.0)
//
//   EXPLICACAO MATEMATICA PARA ARGUICAO (Phong + Shadow Rays):
//   Para um ponto de intersecao P com normal unitaria N e observador na
//   direcao V = normalize(-raio.dir):
//
//     I = Ka * Ia + SUM_i [ S_i * ( Kd * IL_i * max(N.L_i, 0)
//                                 + Ks * IL_i * max(R_i.V, 0)^m ) ]
//
//   onde:
//   - Ka, Kd, Ks : coeficientes ambiente, difuso e especular do Material
//                  (com Ka e Kd modulados pela textura stb_image em (u, v)).
//   - m          : expoente de brilho especular (`shininess`).
//   - R_i        : vetor de reflexao especular perfeita da luz incidente:
//                      R_i = reflect(-L_i, N) = 2 * (N . L_i) * N - L_i
//   - S_i in {0,1}: termo de visibilidade obtido via SHADOW RAY:
//       Disparamos um raio secundario `P_origem = P + eps * N` na direcao `L_i`.
//       * O deslocamento `eps = 0.002` ao longo da normal evita "Shadow Acne"
//         (auto-intersecao numerica do ponto com a propria superficie).
//       * Para Luz Pontual e Luz Spot, testamos `t in (0.001, dist_luz - 0.002)`.
//       * Para Luz Direcional, testamos `t in (0.001, +infinito)`.
//       Se atingir qualquer objeto nesse intervalo, `S_i = 0` (ponto em sombra
//       para a fonte i); caso contrario, `S_i = 1`.
// ============================================================================

class LightingSystem {
public:
    static constexpr double SHADOW_BIAS = 0.002;

    LuzAmbiente                ambient;
    std::vector<LuzPontual>    point_lights;
    std::vector<LuzDirecional> dir_lights;
    std::vector<LuzSpot>       spot_lights;

    // Chaves interativas para ligar/desligar ao vivo durante a apresentacao!
    bool enable_ambient     = true;
    bool enable_point       = true;
    bool enable_directional = true;
    bool enable_spot        = true;
    bool enable_shadows     = true;
    bool enable_textures    = true;

    void clear() {
        point_lights.clear();
        dir_lights.clear();
        spot_lights.clear();
    }

    void reset_toggles() {
        enable_ambient     = true;
        enable_point       = true;
        enable_directional = true;
        enable_spot        = true;
        enable_shadows     = true;
        enable_textures    = true;
    }

    // Testa se o segmento entre `p` e a fonte amostrada `sample` esta obstruido
    bool is_in_shadow(const Point3& p,
                      const Vec3& N,
                      const LightSample& sample,
                      const HittableList& world) const {
        if (!enable_shadows) return false;

        double t_max = std::isinf(sample.max_distance)
            ? std::numeric_limits<double>::infinity()
            : (sample.max_distance - SHADOW_BIAS);

        if (t_max <= 0.001) return false;

        Ray shadow_ray(p + SHADOW_BIAS * N, sample.L);
        HitRecord shadow_rec;
        return world.hit(shadow_ray, 0.001, t_max, shadow_rec);
    }

    // Acumula a contribuicao Difusa + Especular de uma amostra luminosa valida
    Color evaluate_light_sample(const LightSample& sample,
                                const Point3& p,
                                const Vec3& N,
                                const Vec3& V,
                                const Color& kd_eff,
                                const Color& ks_eff,
                                double shininess,
                                const HittableList& world) const {
        if (!sample.illuminates) return Color(0.0, 0.0, 0.0);

        double n_dot_l = dot(N, sample.L);
        if (n_dot_l <= 0.0) {
            // Superficie voltada para o lado oposto da fonte (auto-oclusao)
            return Color(0.0, 0.0, 0.0);
        }

        if (is_in_shadow(p, N, sample, world)) {
            return Color(0.0, 0.0, 0.0);
        }

        // 1. Termo Difuso de Lambert: Kd * I_L * (N . L)
        Color diffuse = (kd_eff * sample.intensity) * n_dot_l;

        // 2. Termo Especular de Phong: Ks * I_L * max(R . V, 0)^m
        Vec3 R = reflect(-sample.L, N);
        double r_dot_v = std::max(0.0, dot(R, V));
        double spec_factor = (shininess > 0.0) ? std::pow(r_dot_v, shininess) : 0.0;
        Color specular = (ks_eff * sample.intensity) * spec_factor;

        return diffuse + specular;
    }

    // Calcula a cor final de um raio disparado na cena
    Color shade_ray(const Ray& r, const HittableList& world, int picked_id = -1) const {
        HitRecord rec;
        const double INF = std::numeric_limits<double>::infinity();

        if (!world.hit(r, 0.001, INF, rec)) {
            return sky_background(r);
        }

        Vec3 N = unit_vector(rec.normal);
        Vec3 V = unit_vector(-r.direction());

        // Extrai propriedades opticas do Material (ou fallback da cor base do objeto)
        Color  ka_eff;
        Color  kd_eff;
        Color  ks_eff;
        double shininess = 32.0;

        if (rec.mat != nullptr) {
            ka_eff    = rec.mat->effective_ka(rec.u, rec.v, rec.p, enable_textures);
            kd_eff    = rec.mat->effective_kd(rec.u, rec.v, rec.p, enable_textures);
            ks_eff    = rec.mat->ks;
            shininess = rec.mat->shininess;
        } else {
            ka_eff    = rec.base_color * 0.28;
            kd_eff    = rec.base_color;
            ks_eff    = Color(0.35, 0.35, 0.35);
            shininess = 32.0;
        }

        Color final_color(0.0, 0.0, 0.0);

        // 1. Componente Ambiente: Ka * Ia
        if (enable_ambient && ambient.enabled) {
            final_color += ka_eff * ambient.intensity;
        }

        // 2. Fontes de Luz Pontual
        if (enable_point) {
            for (const auto& light : point_lights) {
                final_color += evaluate_light_sample(
                    light.sample(rec.p), rec.p, N, V, kd_eff, ks_eff, shininess, world
                );
            }
        }

        // 3. Fontes de Luz Direcional (Bonus)
        if (enable_directional) {
            for (const auto& light : dir_lights) {
                final_color += evaluate_light_sample(
                    light.sample(rec.p), rec.p, N, V, kd_eff, ks_eff, shininess, world
                );
            }
        }

        // 4. Fontes de Luz Spot (Bonus)
        if (enable_spot) {
            for (const auto& light : spot_lights) {
                final_color += evaluate_light_sample(
                    light.sample(rec.p), rec.p, N, V, kd_eff, ks_eff, shininess, world
                );
            }
        }

        // Realce visual de selecao do objeto clicado na Funcao de Pick (Pessoa 1)
        if (picked_id != -1 && rec.object_id == picked_id) {
            double rim = 1.0 - std::fabs(dot(N, V));
            Color highlight_tint(1.0, 0.85, 0.15);
            final_color = final_color * 0.70 + highlight_tint * (0.30 + 0.45 * rim * rim);
        }

        return Color(
            clamp_val(final_color.r(), 0.0, 1.0),
            clamp_val(final_color.g(), 0.0, 1.0),
            clamp_val(final_color.b(), 0.0, 1.0)
        );
    }

    // Gradiente atmosferico do ceu do observatorio
    Color sky_background(const Ray& r) const {
        Vec3 unit_dir = unit_vector(r.direction());
        double t = clamp_val(0.5 * (unit_dir.y() + 1.0), 0.0, 1.0);
        Color horizon(0.92, 0.88, 0.82);
        Color zenith(0.24, 0.44, 0.76);
        Color sky = (1.0 - t) * horizon + t * zenith;

        // Se apenas a Luz Spot estiver ligada (modo demonstracao noturna), escurece o ceu
        if (!enable_directional && !enable_point) {
            return sky * 0.22;
        }
        return sky;
    }

    void print_status() const {
        auto state_str = [](bool on) { return on ? "[ON ]" : "[OFF]"; };
        std::cout << "  [Iluminacao Phong] "
                  << "Ambiente(4):" << state_str(enable_ambient) << " | "
                  << "Pontual(5):"  << state_str(enable_point) << " | "
                  << "Direcional(6):" << state_str(enable_directional) << " | "
                  << "Spot(7):"     << state_str(enable_spot) << "\n"
                  << "                     "
                  << "Sombras(8):"  << state_str(enable_shadows) << " | "
                  << "Texturas(9):" << state_str(enable_textures) << "\n";
    }
};

#endif // PHONG_H
