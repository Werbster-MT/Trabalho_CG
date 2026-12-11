#ifndef LIGHT_H
#define LIGHT_H

#include "../vectors/vec.h"
#include <string>

// ============================================================================
// Modulo: src/colors/light.h (Pessoa 3)
// Descricao:
//   Estruturas base para amostragem de fontes luminosas no Modelo de Phong e
//   definicao da Luz Ambiente global.
// ============================================================================

struct LightSample {
    Vec3   L;                   // Versor unitario que aponta do ponto P ate a fonte de luz
    Color  intensity;           // Intensidade RGB efetiva chegando ao ponto P (ja atenuada)
    double max_distance = 0.0;  // Distancia de P ate a fonte (INF para luz direcional)
    bool   illuminates  = false;// Indica se a fonte contribui para o ponto P
};

struct LuzAmbiente {
    Color intensity = Color(0.22, 0.23, 0.27);
    bool  enabled   = true;

    LuzAmbiente() = default;
    explicit LuzAmbiente(const Color& ia, bool is_on = true)
        : intensity(ia), enabled(is_on) {}
};

using AmbientLight = LuzAmbiente;

#endif // LIGHT_H
