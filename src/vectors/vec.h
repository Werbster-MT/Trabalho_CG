#ifndef VEC_H
#define VEC_H

#include <cmath>
#include <iostream>
#include <algorithm>

// ============================================================================
// Modulo: src/vectors/vec.h (Pessoa 1)
// Descricao:
//   Implementa a classe matematica Vec3 (tambem usada como Point3 e Color)
//   com todas as operacoes vetoriais fundamentais para o Ray Casting:
//   - Soma (+), Subtracao (-), Multiplicacao/Divisao por escalar (*, /)
//   - Produto componente a componente / Hadamard (*) para cores RGB
//   - Produto Escalar (dot) -> projecao, angulo entre vetores, equacao da esfera
//   - Produto Vetorial (cross) -> construcao da base ortonormal (u, v, w) e normais
//   - Comprimento (length) e Normalizacao (unit_vector / normalize)
//
//   Nota de compatibilidade com a Equipe (Pessoa 2 e Pessoa 3):
//   Armazena internamente 4 componentes (x, y, z, w) para facilitar a futura
//   multiplicacao por matrizes homogeneas 4x4 da Pessoa 2, mantendo todas as
//   operacoes geometricas 3D (dot, cross, length) estritamente sobre (x, y, z).
// ============================================================================

class Vec3 {
public:
    double e[4];

    // Construtores
    Vec3() : e{0.0, 0.0, 0.0, 0.0} {}
    Vec3(double e0, double e1, double e2) : e{e0, e1, e2, 0.0} {}
    Vec3(double e0, double e1, double e2, double e3) : e{e0, e1, e2, e3} {}

    // Acessores de coordenadas (x, y, z, w) e canais de cor (r, g, b)
    double x() const { return e[0]; }
    double y() const { return e[1]; }
    double z() const { return e[2]; }
    double w() const { return e[3]; }

    double r() const { return e[0]; }
    double g() const { return e[1]; }
    double b() const { return e[2]; }

    // Operador unario de inversao de sentido (-v)
    Vec3 operator-() const {
        return Vec3(-e[0], -e[1], -e[2], -e[3]);
    }

    // Acesso por indice
    double operator[](int i) const { return e[i]; }
    double& operator[](int i) { return e[i]; }

    // Soma acumulada (+=)
    Vec3& operator+=(const Vec3& v) {
        e[0] += v.e[0];
        e[1] += v.e[1];
        e[2] += v.e[2];
        e[3] += v.e[3];
        return *this;
    }

    // Subtracao acumulada (-=)
    Vec3& operator-=(const Vec3& v) {
        e[0] -= v.e[0];
        e[1] -= v.e[1];
        e[2] -= v.e[2];
        e[3] -= v.e[3];
        return *this;
    }

    // Multiplicacao por escalar acumulada (*=)
    Vec3& operator*=(double t) {
        e[0] *= t;
        e[1] *= t;
        e[2] *= t;
        e[3] *= t;
        return *this;
    }

    // Divisao por escalar acumulada (/=)
    Vec3& operator/=(double t) {
        return *this *= (1.0 / t);
    }

    // Norma ao quadrado: ||v||^2 = x^2 + y^2 + z^2
    double length_squared() const {
        return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
    }

    // Comprimento (norma euclidiana 3D): ||v|| = sqrt(x^2 + y^2 + z^2)
    double length() const {
        return std::sqrt(length_squared());
    }
};

// Aliases semanticos (facilitam leitura e integracao com Pessoa 2 e Pessoa 3)
using Point3 = Vec3;   // Ponto 3D no espaco (ex: Eye, At, centro da esfera)
using Color  = Vec3;   // Cor RGB no intervalo [0.0, 1.0]

// Aliases em minusculo e 4D para compatibilidade total com a referencia
using vec3   = Vec3;
using point3 = Point3;
using color  = Color;
using vec4   = Vec3;
using point4 = Point3;

// ============================================================================
// Operadores e Funcoes Vetoriais Utilitarias
// ============================================================================

inline std::ostream& operator<<(std::ostream& out, const Vec3& v) {
    return out << "(" << v.e[0] << ", " << v.e[1] << ", " << v.e[2] << ")";
}

// Soma vetorial: u + v
inline Vec3 operator+(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[0] + v.e[0], u.e[1] + v.e[1], u.e[2] + v.e[2], u.e[3] + v.e[3]);
}

// Subtracao vetorial: u - v (ex: vetor que vai do ponto v ate o ponto u)
inline Vec3 operator-(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[0] - v.e[0], u.e[1] - v.e[1], u.e[2] - v.e[2], u.e[3] - v.e[3]);
}

// Produto componente a componente (Hadamard): usado na modulacao de cores RGB
inline Vec3 operator*(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[0] * v.e[0], u.e[1] * v.e[1], u.e[2] * v.e[2], u.e[3] * v.e[3]);
}

// Multiplicacao de escalar por vetor: t * v
inline Vec3 operator*(double t, const Vec3& v) {
    return Vec3(t * v.e[0], t * v.e[1], t * v.e[2], t * v.e[3]);
}

// Multiplicacao de vetor por escalar: v * t
inline Vec3 operator*(const Vec3& v, double t) {
    return t * v;
}

// Divisao de vetor por escalar: v / t
inline Vec3 operator/(const Vec3& v, double t) {
    return (1.0 / t) * v;
}

// Produto Escalar (Dot Product): u . v = ux*vx + uy*vy + uz*vz
// Geometricamente: u . v = ||u|| ||v|| cos(theta)
inline double dot(const Vec3& u, const Vec3& v) {
    return u.e[0] * v.e[0] + u.e[1] * v.e[1] + u.e[2] * v.e[2];
}

// Produto Vetorial (Cross Product): u x v
// Retorna um vetor simultaneamente ortogonal a u e a v (regra da mao direita).
// Essencial para construir a base ortonormal (u, v, w) da camera!
inline Vec3 cross(const Vec3& u, const Vec3& v) {
    return Vec3(
        u.e[1] * v.e[2] - u.e[2] * v.e[1],
        u.e[2] * v.e[0] - u.e[0] * v.e[2],
        u.e[0] * v.e[1] - u.e[1] * v.e[0],
        0.0
    );
}

// Normalizacao de um vetor: retorna o versor (vetor unitario de comprimento 1)
inline Vec3 unit_vector(const Vec3& v) {
    double len = v.length();
    if (len < 1e-12) return Vec3(0.0, 0.0, 0.0);
    return v / len;
}

inline Vec3 normalize(const Vec3& v) {
    return unit_vector(v);
}

// Reflexao de um vetor incidente v em torno de uma normal unitaria n
// Util para a Pessoa 3 no calculo da componente especular de Phong
inline Vec3 reflect(const Vec3& v, const Vec3& n) {
    return v - 2.0 * dot(v, n) * n;
}

// Limita um valor escalar ao intervalo [min_val, max_val]
inline double clamp_val(double x, double min_val, double max_val) {
    if (x < min_val) return min_val;
    if (x > max_val) return max_val;
    return x;
}

#endif // VEC_H
