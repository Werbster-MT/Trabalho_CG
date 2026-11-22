#ifndef RAY_H
#define RAY_H

#include "../vectors/vec.h"

// ============================================================================
// Modulo: src/ray/ray.h (Pessoa 1)
// Descricao:
//   Representa um raio 3D parametrizado pela semirreta:
//       P(t) = O + t * d,   para t > 0
//   onde:
//     - O (orig) e o ponto de origem do raio (Point3)
//     - d (dir)  e o vetor direcao do raio (Vec3)
//     - t        e o parametro escalar de distancia ao longo do raio
// ============================================================================

class Ray {
public:
    Ray() {}

    Ray(const Point3& origin, const Vec3& direction)
        : orig(origin), dir(direction) {}

    // Retorna a origem O do raio
    const Point3& origin() const { return orig; }

    // Retorna o vetor direcao d do raio
    const Vec3& direction() const { return dir; }

    // Avalia a equacao parametrica do raio no instante/distancia t:
    // P(t) = O + t * d
    Point3 at(double t) const {
        return orig + t * dir;
    }

private:
    Point3 orig;
    Vec3   dir;
};

// Alias em minusculo para compatibilidade com os modulos da Pessoa 2 e Pessoa 3
using ray = Ray;

#endif // RAY_H
