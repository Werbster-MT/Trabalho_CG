#ifndef LUZ_PONTUAL_H
#define LUZ_PONTUAL_H

#include "light.h"
#include <cmath>
#include <string>

// ============================================================================
// Modulo: src/colors/luz_pontual.h (Pessoa 3 - Requisito Obrigatorio)
// Descricao:
//   Fonte de Luz Pontual (Omnidirecional) posicionada no espaco 3D
//   estritamente dentro do Primeiro Octante (x > 0, y > 0, z > 0).
//
//   EXPLICACAO MATEMATICA PARA ARGUICAO:
//   - Emite luz igualmente em todas as direcoes a partir da posicao P_luz.
//   - Para um ponto de impacto P na superficie:
//       Vetor direcao da luz : L = normalize(P_luz - P)
//       Distancia ate a fonte: d = ||P_luz - P||
//       Atenuacao radial     : f_att(d) = 1 / (c0 + c1 * d + c2 * d^2)
//   - O Shadow Ray e disparado de (P + eps*N) na direcao L com alcance maximo
//     t_max = d - eps (objetos atras da lampada NAO projetam sombra em P).
// ============================================================================

class LuzPontual {
public:
    std::string name;
    Point3      position;  // Deve estar no 1o octante (x > 0, y > 0, z > 0)
    Color       intensity; // Cor/intensidade RGB da fonte
    double      c0 = 1.0;  // Termo constante de atenuacao
    double      c1 = 0.015;// Termo linear de atenuacao
    double      c2 = 0.0010;// Termo quadratico de atenuacao
    bool        enabled = true;

    LuzPontual()
        : name("Luz Pontual"),
          position(14.5, 10.5, 15.5),
          intensity(0.85, 0.78, 0.66) {}

    LuzPontual(const std::string& light_name,
               const Point3& pos,
               const Color& col,
               double att_c0 = 1.0,
               double att_c1 = 0.015,
               double att_c2 = 0.0010)
        : name(light_name),
          position(pos),
          intensity(col),
          c0(att_c0),
          c1(att_c1),
          c2(att_c2),
          enabled(true) {}

    LightSample sample(const Point3& hit_point) const {
        LightSample s;
        if (!enabled) return s;

        Vec3 to_light = position - hit_point;
        double dist = to_light.length();
        if (dist < 1e-9) return s;

        double denom = c0 + c1 * dist + c2 * dist * dist;
        double att = (denom > 1e-9) ? (1.0 / denom) : 1.0;

        s.L            = to_light / dist;
        s.intensity    = intensity * att;
        s.max_distance = dist;
        s.illuminates  = true;
        return s;
    }
};

using PointLight = LuzPontual;

#endif // LUZ_PONTUAL_H
