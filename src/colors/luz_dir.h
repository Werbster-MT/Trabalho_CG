#ifndef LUZ_DIR_H
#define LUZ_DIR_H

#include "light.h"
#include <limits>
#include <string>

// ============================================================================
// Modulo: src/colors/luz_dir.h (Pessoa 3 - Bonus Estrategico +0.5)
// Descricao:
//   Fonte de Luz Direcional (Fonte no Infinito, ex: Luz Solar).
//
//   EXPLICACAO MATEMATICA PARA ARGUICAO:
//   - Como a fonte esta infinitamente distante, todos os raios luminosos
//     chegam PARALELOS ao cenario com direcao de propagacao constante `dir`.
//   - O versor incidente `L` (que aponta da superficie para a fonte) nao
//     depende da posicao P do ponto atingido:
//         L = normalize(-dir)
//   - Nao sofre atenuacao com a distancia e os Shadow Rays sao disparados na
//     direcao fixa `L` com alcance `t_max = +infinito`, gerando sombras
//     paralelas em todo o patio.
// ============================================================================

class LuzDirecional {
public:
    std::string name;
    Vec3        direction; // Sentido em que os raios de luz viajam (fonte -> cena)
    Color       intensity;
    bool        enabled = true;

    LuzDirecional()
        : name("Luz Direcional Solar"),
          direction(unit_vector(Vec3(-0.55, -0.85, -0.45))),
          intensity(0.50, 0.52, 0.58) {}

    LuzDirecional(const std::string& light_name,
                  const Vec3& propagation_dir,
                  const Color& col)
        : name(light_name),
          direction(unit_vector(propagation_dir)),
          intensity(col),
          enabled(true) {}

    LightSample sample(const Point3&) const {
        LightSample s;
        if (!enabled || direction.length_squared() < 1e-12) return s;

        s.L            = unit_vector(-direction);
        s.intensity    = intensity;
        s.max_distance = std::numeric_limits<double>::infinity();
        s.illuminates  = true;
        return s;
    }
};

using DirectionalLight = LuzDirecional;

#endif // LUZ_DIR_H
