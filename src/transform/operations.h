#ifndef TRANSFORM_OPERATIONS_H
#define TRANSFORM_OPERATIONS_H

#include "transform.h"
#include "../objects/hittable.h"
#include "../malha/mesh_object.h"
#include <memory>
#include <string>

// ============================================================================
// Modulo: src/transform/operations.h
// Composicao de transformacoes, aplicacao direta em malhas triangulares e
// wrapper `TransformedObject` para primitivas/objetos Hittable.
// ============================================================================

// Construtor encadeavel de transformacoes compostas (aplica na ordem chamada:
// ex: Transform().scale(...).rotate_axis(...).translate(...) produz T * R * S)
class Transform {
public:
    Mat4 mat;

    Transform() = default;
    explicit Transform(const Mat4& initial) : mat(initial) {}

    // Aplica uma transformacao linear ao redor de um ponto pivo arbitrario:
    // T(pivot) * M * T(-pivot)
    static Mat4 around_pivot(const Point3& pivot, const Mat4& linear_op) {
        return Mat4::translation(pivot) * linear_op * Mat4::translation(-pivot);
    }

    Transform& apply(const Mat4& op) {
        mat = op * mat;
        return *this;
    }

    Transform& translate(double tx, double ty, double tz) {
        return apply(Mat4::translation(tx, ty, tz));
    }

    Transform& translate(const Vec3& t) {
        return apply(Mat4::translation(t));
    }

    Transform& scale(double sx, double sy, double sz) {
        return apply(Mat4::scale(sx, sy, sz));
    }

    Transform& scale_around(const Point3& pivot, double sx, double sy, double sz) {
        return apply(around_pivot(pivot, Mat4::scale(sx, sy, sz)));
    }

    Transform& rotate_x(double rad) { return apply(Mat4::rotation_x(rad)); }
    Transform& rotate_y(double rad) { return apply(Mat4::rotation_y(rad)); }
    Transform& rotate_z(double rad) { return apply(Mat4::rotation_z(rad)); }

    Transform& rotate_axis(const Vec3& axis, double rad) {
        return apply(Mat4::rotation_axis(axis, rad));
    }

    Transform& rotate_axis_around(const Point3& pivot, const Vec3& axis, double rad) {
        return apply(around_pivot(pivot, Mat4::rotation_axis(axis, rad)));
    }

    Transform& shear(double xy, double xz, double yx, double yz, double zx, double zy) {
        return apply(Mat4::shear(xy, xz, yx, yz, zx, zy));
    }

    Transform& shear_around(const Point3& pivot,
                            double xy, double xz, double yx, double yz, double zx, double zy) {
        return apply(around_pivot(pivot, Mat4::shear(xy, xz, yx, yz, zx, zy)));
    }

    Transform& reflect(const Point3& plane_point, const Vec3& plane_normal) {
        return apply(Mat4::reflection(plane_point, plane_normal));
    }

    const Mat4& matrix() const { return mat; }
    operator Mat4() const { return mat; }
};

// ============================================================================
// Aplicacao direta de matriz 4x4 sobre uma malha triangular (MeshObject)
// Transforma vertices, corrige orientacao em reflexoes (det < 0),
// recalcula arestas/normais e reconstroi a caixa envoltoria (AABB).
// ============================================================================
inline void apply_transform(MeshObject& mesh, const Mat4& m) {
    bool flip_winding = (m.determinant_3x3() < 0.0);

    for (auto& tri : mesh.triangles) {
        tri.v0 = m.transform_point(tri.v0);
        tri.v1 = m.transform_point(tri.v1);
        tri.v2 = m.transform_point(tri.v2);

        if (flip_winding) {
            std::swap(tri.v1, tri.v2);
            std::swap(tri.uv1[0], tri.uv2[0]);
            std::swap(tri.uv1[1], tri.uv2[1]);
        }

        tri.edge1       = tri.v1 - tri.v0;
        tri.edge2       = tri.v2 - tri.v0;
        tri.face_normal = unit_vector(cross(tri.edge1, tri.edge2));
    }

    mesh.build_bbox();
}

// ============================================================================
// Wrapper `TransformedObject`: aplica qualquer matriz 4x4 a primitivas/objetos
// Suporta tanto a transformacao inicial do cenario (`base_M`) quanto uma
// transformacao dinamica acumulada/redefinida em tempo de execucao (`dynamic_M`)
// via Pick + Painel/Menu, preservando o centro geometrico original do objeto.
//
// Converte o raio para o espaco local via M^-1 (sem normalizar a direcao para
// preservar o parametro t identico entre mundo e espaco local) e transforma
// ponto de impacto (M) e normal ((M^-1)^T) de volta para o espaco do mundo.
// ============================================================================
class TransformedObject : public Hittable {
public:
    std::shared_ptr<Hittable> inner;
    Mat4   base_M;
    Mat4   dynamic_M;
    Mat4   M;
    Mat4   M_inv;
    Mat4   normal_matrix;
    bool   override_color = false;
    bool   is_identity    = false;
    Point3 original_center;

    TransformedObject(int id, const std::string& name,
                      std::shared_ptr<Hittable> object,
                      const Mat4& transform_matrix,
                      std::shared_ptr<Material> m = nullptr)
        : inner(std::move(object)),
          base_M(transform_matrix),
          dynamic_M(Mat4::identity()),
          M(transform_matrix),
          M_inv(M.inverse()),
          normal_matrix(M_inv.transpose()),
          override_color(false),
          is_identity(is_matrix_identity(transform_matrix)),
          original_center(0.0, 0.0, 0.0) {
        obj_id   = id;
        obj_name = name;
        mat      = m ? m : (inner ? inner->get_material() : nullptr);
    }

    TransformedObject(int id, const std::string& name,
                      std::shared_ptr<Hittable> object,
                      const Mat4& transform_matrix,
                      const Color& color_override,
                      std::shared_ptr<Material> m = nullptr)
        : TransformedObject(id, name, std::move(object), transform_matrix, m) {
        obj_color      = color_override;
        override_color = true;
    }

    static bool is_matrix_identity(const Mat4& mat_check) {
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                double expected = (r == c) ? 1.0 : 0.0;
                if (std::fabs(mat_check(r, c) - expected) > 1e-12) return false;
            }
        }
        return true;
    }

    // Define uma nova matriz dinamica `new_dyn` sobre a transformacao base: M = new_dyn * base_M
    // Rejeita matrizes singulares (ex: escala 0) sem corromper o objeto.
    bool set_dynamic_transform(const Mat4& new_dyn) {
        Mat4 candidate = new_dyn * base_M;
        Mat4 candidate_inv;
        if (!candidate.inverse(candidate_inv)) {
            return false;
        }
        dynamic_M     = new_dyn;
        M             = candidate;
        M_inv         = candidate_inv;
        normal_matrix = M_inv.transpose();
        is_identity   = is_matrix_identity(M);
        return true;
    }

    // Acumula uma transformacao `op` no espaco do mundo a esquerda: dynamic_M' = op * dynamic_M
    bool apply_dynamic_transform(const Mat4& op) {
        return set_dynamic_transform(op * dynamic_M);
    }

    // Restaura o objeto exatamente a sua transformacao original do cenario
    void reset_dynamic_transform() {
        set_dynamic_transform(Mat4::identity());
    }

    bool has_dynamic_transform() const {
        return !is_matrix_identity(dynamic_M);
    }

    // Centro geometrico atual do objeto no espaco do mundo
    Point3 current_center() const {
        return dynamic_M.transform_point(original_center);
    }

    ObjectType type() const override {
        return inner ? inner->type() : ObjectType::Unknown;
    }

    bool hit(const Ray& r_world, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        if (!inner) return false;

        if (is_identity) {
            if (!inner->hit(r_world, ray_tmin, ray_tmax, rec)) {
                return false;
            }
            Color surface_col = override_color ? obj_color : rec.base_color;
            if (mat != nullptr) {
                fill_hit_metadata(rec, type(), surface_col);
            } else {
                rec.object_id   = obj_id;
                rec.object_name = obj_name;
                rec.object_type = type();
                rec.base_color  = surface_col;
                rec.obj         = this;
            }
            return true;
        }

        // Direcao NAO e normalizada para manter P_local(t) = M^-1 * P_world(t) com o mesmo t
        Point3 local_origin = M_inv.transform_point(r_world.origin());
        Vec3   local_dir    = M_inv.transform_vector(r_world.direction());
        Ray    r_local(local_origin, local_dir);

        if (!inner->hit(r_local, ray_tmin, ray_tmax, rec)) {
            return false;
        }

        rec.p = M.transform_point(rec.p);

        Vec3 world_normal = unit_vector(normal_matrix.transform_vector(rec.normal));
        rec.set_face_normal(r_world, world_normal);

        Color surface_col = override_color ? obj_color : rec.base_color;
        if (mat != nullptr) {
            fill_hit_metadata(rec, type(), surface_col);
        } else {
            rec.object_id   = obj_id;
            rec.object_name = obj_name;
            rec.object_type = type();
            rec.base_color  = surface_col;
            rec.obj         = this;
        }
        return true;
    }
};

#endif // TRANSFORM_OPERATIONS_H
