#ifndef LUZ_SPOT_H
#define LUZ_SPOT_H

#include "light.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// Modulo: src/colors/luz_spot.h (Pessoa 3 - Bonus Estrategico +1.0)
// Descricao:
//   Fonte de Luz Spot (Holofote Conico Direcionado) posicionada no 1o Octante.
//
//   EXPLICACAO MATEMATICA PARA ARGUICAO:
//   - Possui uma posicao `P_luz` (no 1o octante), um eixo central unitario
//     `axis_dir = normalize(target - P_luz)` e angulos de abertura:
//       * `inner_cutoff` (theta_in) : nucleo de iluminacao maxima do cone
//       * `outer_cutoff` (theta_out): borda limite externa do cone
//       * `exponent` (e)            : concentracao angular de Phong cos^e(theta)
//   - Para um ponto P da cena, calculamos `D = normalize(P - P_luz) = -L` e
//     o cosseno do angulo entre o raio luminoso e o eixo do holofote:
//         cos(theta) = D . axis_dir
//   - Se `cos(theta) < cos(theta_out)`, o ponto esta FORA do cone -> luz = 0!
//   - Se estiver dentro do cone, modulamos a intensidade pela transicao suave
//     da penumbra (smoothstep entre theta_out e theta_in), pelo decaimento
//     angular `cos^e(theta)` e pela atenuacao com a distancia `f_att(d)`.
// ============================================================================

class LuzSpot {
public:
    std::string name;
    Point3      position;       // Posicao do holofote (x > 0, y > 0, z > 0)
    Vec3        axis_dir;       // Direcao central para onde o holofote aponta
    Color       intensity;      // Cor/intensidade RGB no eixo central
    double      cos_inner;      // cos(theta_in)
    double      cos_outer;      // cos(theta_out)
    double      spot_exponent;  // Expoente de concentracao angular (e)
    double      c0 = 1.0;
    double      c1 = 0.010;
    double      c2 = 0.0006;
    bool        enabled = true;

    LuzSpot()
        : name("Luz Spot Central"),
          position(10.0, 12.8, 12.2),
          axis_dir(unit_vector(Point3(10.0, 3.2, 10.0) - Point3(10.0, 12.8, 12.2))),
          intensity(1.05, 0.96, 0.78),
          cos_inner(std::cos(15.0 * M_PI / 180.0)),
          cos_outer(std::cos(26.0 * M_PI / 180.0)),
          spot_exponent(2.0) {}

    LuzSpot(const std::string& light_name,
            const Point3& pos,
            const Point3& look_at_target,
            const Color& col,
            double inner_angle_deg = 15.0,
            double outer_angle_deg = 26.0,
            double exponent = 2.0,
            double att_c0 = 1.0,
            double att_c1 = 0.010,
            double att_c2 = 0.0006)
        : name(light_name),
          position(pos),
          axis_dir(unit_vector(look_at_target - pos)),
          intensity(col),
          cos_inner(std::cos(inner_angle_deg * M_PI / 180.0)),
          cos_outer(std::cos(outer_angle_deg * M_PI / 180.0)),
          spot_exponent(exponent),
          c0(att_c0),
          c1(att_c1),
          c2(att_c2),
          enabled(true) {
        if (cos_inner < cos_outer) {
            std::swap(cos_inner, cos_outer);
        }
    }

    LightSample sample(const Point3& hit_point) const {
        LightSample s;
        if (!enabled) return s;

        Vec3 to_light = position - hit_point;
        double dist = to_light.length();
        if (dist < 1e-9) return s;

        Vec3 L = to_light / dist;
        Vec3 light_to_point = -L;

        // Cosseno do angulo entre o eixo do spot e o vetor ate o ponto atingido
        double cos_theta = dot(light_to_point, axis_dir);
        if (cos_theta < cos_outer) {
            // Fora do cone de iluminacao do Spot
            return s;
        }

        // Suavizacao de borda (penumbra entre cone externo e interno)
        double cone_span = cos_inner - cos_outer;
        double t = (cone_span > 1e-9)
            ? clamp_val((cos_theta - cos_outer) / cone_span, 0.0, 1.0)
            : 1.0;
        double smooth_edge = t * t * (3.0 - 2.0 * t);

        // Concentracao angular de Phong cos^e(theta) + atenuacao com a distancia
        double angular_factor = smooth_edge * std::pow(std::max(0.0, cos_theta), spot_exponent);
        double denom = c0 + c1 * dist + c2 * dist * dist;
        double dist_att = (denom > 1e-9) ? (1.0 / denom) : 1.0;

        s.L            = L;
        s.intensity    = intensity * (angular_factor * dist_att);
        s.max_distance = dist;
        s.illuminates  = (angular_factor > 1e-6);
        return s;
    }
};

using SpotLight = LuzSpot;

#endif // LUZ_SPOT_H
