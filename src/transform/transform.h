#ifndef TRANSFORM_H
#define TRANSFORM_H

#include "../vectors/vec.h"
#include <cmath>
#include <algorithm>
#include <iostream>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// Modulo: src/transform/transform.h (Pessoa 2)
// Matrizes homogeneas 4x4 (row-major, convencao vetor-coluna: p' = M * p)
//   - Multiplicacao matriz-matriz, matriz-ponto (w=1), matriz-vetor (w=0)
//   - Transposta, determinante 3x3 e inversa geral 4x4 (Gauss-Jordan)
//   - Translacao, Escala, Rotacao X/Y/Z e Rotacao em eixo arbitrario (Quaternio)
//   - Bonus: Cisalhamento (Shear nas 6 direcoes) e Espelho em plano arbitrario
// ============================================================================

inline double deg_to_rad(double degrees) {
    return degrees * (M_PI / 180.0);
}

class Mat4 {
public:
    double m[4][4];

    // Construtor padrao: Matriz Identidade 4x4
    Mat4() {
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                m[r][c] = (r == c) ? 1.0 : 0.0;
            }
        }
    }

    static Mat4 identity() {
        return Mat4();
    }

    static Mat4 zero() {
        Mat4 res;
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                res.m[r][c] = 0.0;
            }
        }
        return res;
    }

    double operator()(int r, int c) const { return m[r][c]; }
    double& operator()(int r, int c) { return m[r][c]; }

    // Multiplicacao Matriz x Matriz (4x4)
    Mat4 operator*(const Mat4& rhs) const {
        Mat4 res = Mat4::zero();
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                double sum = 0.0;
                for (int k = 0; k < 4; k++) {
                    sum += m[r][k] * rhs.m[k][c];
                }
                res.m[r][c] = sum;
            }
        }
        return res;
    }

    // Multiplicacao Matriz x Ponto (w = 1)
    Point3 transform_point(const Point3& p) const {
        double x = m[0][0] * p.x() + m[0][1] * p.y() + m[0][2] * p.z() + m[0][3];
        double y = m[1][0] * p.x() + m[1][1] * p.y() + m[1][2] * p.z() + m[1][3];
        double z = m[2][0] * p.x() + m[2][1] * p.y() + m[2][2] * p.z() + m[2][3];
        double w = m[3][0] * p.x() + m[3][1] * p.y() + m[3][2] * p.z() + m[3][3];

        if (std::fabs(w - 1.0) > 1e-12 && std::fabs(w) > 1e-12) {
            double inv_w = 1.0 / w;
            return Point3(x * inv_w, y * inv_w, z * inv_w);
        }
        return Point3(x, y, z);
    }

    // Multiplicacao Matriz x Vetor (w = 0, ignora translacao)
    Vec3 transform_vector(const Vec3& v) const {
        double x = m[0][0] * v.x() + m[0][1] * v.y() + m[0][2] * v.z();
        double y = m[1][0] * v.x() + m[1][1] * v.y() + m[1][2] * v.z();
        double z = m[2][0] * v.x() + m[2][1] * v.y() + m[2][2] * v.z();
        return Vec3(x, y, z);
    }

    // Transposta da matriz 4x4
    Mat4 transpose() const {
        Mat4 res;
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                res.m[r][c] = m[c][r];
            }
        }
        return res;
    }

    // Determinante da submatriz linear 3x3 (detecta reflexoes quando < 0)
    double determinant_3x3() const {
        return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
             - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
             + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    }

    // Inversa geral 4x4 por eliminacao de Gauss-Jordan com pivoteamento parcial
    bool inverse(Mat4& out) const {
        double aug[4][8];
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                aug[r][c]     = m[r][c];
                aug[r][c + 4] = (r == c) ? 1.0 : 0.0;
            }
        }

        for (int col = 0; col < 4; col++) {
            int pivot_row = col;
            double max_val = std::fabs(aug[col][col]);
            for (int r = col + 1; r < 4; r++) {
                double val = std::fabs(aug[r][col]);
                if (val > max_val) {
                    max_val   = val;
                    pivot_row = r;
                }
            }

            if (max_val < 1e-12) {
                return false; // Matriz singular (nao inversivel)
            }

            if (pivot_row != col) {
                for (int c = 0; c < 8; c++) {
                    std::swap(aug[col][c], aug[pivot_row][c]);
                }
            }

            double inv_pivot = 1.0 / aug[col][col];
            for (int c = 0; c < 8; c++) {
                aug[col][c] *= inv_pivot;
            }

            for (int r = 0; r < 4; r++) {
                if (r == col) continue;
                double factor = aug[r][col];
                if (std::fabs(factor) < 1e-15) continue;
                for (int c = 0; c < 8; c++) {
                    aug[r][c] -= factor * aug[col][c];
                }
            }
        }

        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                out.m[r][c] = aug[r][c + 4];
            }
        }
        return true;
    }

    Mat4 inverse() const {
        Mat4 out;
        if (!inverse(out)) {
            std::cerr << "[Aviso Mat4] Matriz singular nao inversivel; retornando identidade.\n";
            return Mat4::identity();
        }
        return out;
    }

    // ------------------------------------------------------------------------
    // Transformacoes Obrigatorias
    // ------------------------------------------------------------------------

    static Mat4 translation(double tx, double ty, double tz) {
        Mat4 res;
        res.m[0][3] = tx;
        res.m[1][3] = ty;
        res.m[2][3] = tz;
        return res;
    }

    static Mat4 translation(const Vec3& t) {
        return translation(t.x(), t.y(), t.z());
    }

    static Mat4 scale(double sx, double sy, double sz) {
        Mat4 res;
        res.m[0][0] = sx;
        res.m[1][1] = sy;
        res.m[2][2] = sz;
        return res;
    }

    static Mat4 scale(double s) {
        return scale(s, s, s);
    }

    static Mat4 rotation_x(double rad) {
        Mat4 res;
        double c = std::cos(rad);
        double s = std::sin(rad);
        res.m[1][1] =  c; res.m[1][2] = -s;
        res.m[2][1] =  s; res.m[2][2] =  c;
        return res;
    }

    static Mat4 rotation_y(double rad) {
        Mat4 res;
        double c = std::cos(rad);
        double s = std::sin(rad);
        res.m[0][0] =  c; res.m[0][2] =  s;
        res.m[2][0] = -s; res.m[2][2] =  c;
        return res;
    }

    static Mat4 rotation_z(double rad) {
        Mat4 res;
        double c = std::cos(rad);
        double s = std::sin(rad);
        res.m[0][0] =  c; res.m[0][1] = -s;
        res.m[1][0] =  s; res.m[1][1] =  c;
        return res;
    }

    // Rotacao em torno de um eixo arbitrario via Quaternio unitario
    // q = (cos(theta/2), u * sin(theta/2)), equivalente a formula de Rodrigues
    static Mat4 rotation_axis(const Vec3& axis, double rad) {
        Vec3 u = unit_vector(axis);
        if (u.length_squared() < 1e-12) return Mat4::identity();

        double half = 0.5 * rad;
        double qw   = std::cos(half);
        double s    = std::sin(half);
        double qx   = u.x() * s;
        double qy   = u.y() * s;
        double qz   = u.z() * s;

        Mat4 res;
        res.m[0][0] = 1.0 - 2.0 * (qy * qy + qz * qz);
        res.m[0][1] = 2.0 * (qx * qy - qw * qz);
        res.m[0][2] = 2.0 * (qx * qz + qw * qy);

        res.m[1][0] = 2.0 * (qx * qy + qw * qz);
        res.m[1][1] = 1.0 - 2.0 * (qx * qx + qz * qz);
        res.m[1][2] = 2.0 * (qy * qz - qw * qx);

        res.m[2][0] = 2.0 * (qx * qz - qw * qy);
        res.m[2][1] = 2.0 * (qy * qz + qw * qx);
        res.m[2][2] = 1.0 - 2.0 * (qx * qx + qy * qy);
        return res;
    }

    // ------------------------------------------------------------------------
    // Transformacoes Bonus: Cisalhamento (Shear) e Espelho em Plano Arbitrario
    // ------------------------------------------------------------------------

    // Cisalhamento geral: x' = x + xy*y + xz*z, y' = y + yx*x + yz*z, z' = z + zx*x + zy*y
    static Mat4 shear(double xy, double xz, double yx, double yz, double zx, double zy) {
        Mat4 res;
        res.m[0][1] = xy; res.m[0][2] = xz;
        res.m[1][0] = yx; res.m[1][2] = yz;
        res.m[2][0] = zx; res.m[2][1] = zy;
        return res;
    }

    static Mat4 shear_xy(double k) { return shear(k, 0.0, 0.0, 0.0, 0.0, 0.0); }
    static Mat4 shear_xz(double k) { return shear(0.0, k, 0.0, 0.0, 0.0, 0.0); }
    static Mat4 shear_yx(double k) { return shear(0.0, 0.0, k, 0.0, 0.0, 0.0); }
    static Mat4 shear_yz(double k) { return shear(0.0, 0.0, 0.0, k, 0.0, 0.0); }
    static Mat4 shear_zx(double k) { return shear(0.0, 0.0, 0.0, 0.0, k, 0.0); }
    static Mat4 shear_zy(double k) { return shear(0.0, 0.0, 0.0, 0.0, 0.0, k); }

    // Espelho / Reflexao em relacao a um plano arbitrario (plane_point, plane_normal)
    // Matriz de Householder: P' = P - 2 * ((P - P0) . n) * n
    static Mat4 reflection(const Point3& plane_point, const Vec3& plane_normal) {
        Vec3 n = unit_vector(plane_normal);
        if (n.length_squared() < 1e-12) return Mat4::identity();

        double d = -dot(n, plane_point);
        double nx = n.x(), ny = n.y(), nz = n.z();

        Mat4 res;
        res.m[0][0] = 1.0 - 2.0 * nx * nx;
        res.m[0][1] = -2.0 * nx * ny;
        res.m[0][2] = -2.0 * nx * nz;
        res.m[0][3] = -2.0 * d * nx;

        res.m[1][0] = -2.0 * ny * nx;
        res.m[1][1] = 1.0 - 2.0 * ny * ny;
        res.m[1][2] = -2.0 * ny * nz;
        res.m[1][3] = -2.0 * d * ny;

        res.m[2][0] = -2.0 * nz * nx;
        res.m[2][1] = -2.0 * nz * ny;
        res.m[2][2] = 1.0 - 2.0 * nz * nz;
        res.m[2][3] = -2.0 * d * nz;
        return res;
    }
};

#endif // TRANSFORM_H
