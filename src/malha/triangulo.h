#ifndef TRIANGULO_H
#define TRIANGULO_H

#include "../objects/hittable.h"

// ============================================================================
// Modulo: src/malha/triangulo.h (Pessoa 2)
// Triangulo 3D com intersecao pelo algoritmo de Moller-Trumbore,
// normal geometrica unitaria e interpolacao baricentrica de coordenadas UV.
// ============================================================================
class Triangulo : public Hittable {
public:
    Point3 v0, v1, v2;
    Vec3   edge1, edge2;
    Vec3   face_normal;
    double uv0[2] = {0.0, 0.0};
    double uv1[2] = {1.0, 0.0};
    double uv2[2] = {0.0, 1.0};

    Triangulo(int id, const std::string& name,
              const Point3& p0, const Point3& p1, const Point3& p2,
              const Color& col, std::shared_ptr<Material> m = nullptr)
        : v0(p0), v1(p1), v2(p2),
          edge1(p1 - p0), edge2(p2 - p0),
          face_normal(unit_vector(cross(edge1, edge2))) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    Triangulo(int id, const std::string& name,
              const Point3& p0, const Point3& p1, const Point3& p2,
              double u0, double v_0, double u1, double v_1, double u2, double v_2,
              const Color& col, std::shared_ptr<Material> m = nullptr)
        : Triangulo(id, name, p0, p1, p2, col, m) {
        uv0[0] = u0; uv0[1] = v_0;
        uv1[0] = u1; uv1[1] = v_1;
        uv2[0] = u2; uv2[1] = v_2;
    }

    ObjectType type() const override { return ObjectType::Triangle; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        if (face_normal.length_squared() < 1e-12) return false;

        Vec3   pvec = cross(r.direction(), edge2);
        double det  = dot(edge1, pvec);

        if (std::fabs(det) < 1e-8) return false;

        double inv_det = 1.0 / det;
        Vec3   tvec    = r.origin() - v0;
        double u_bary  = dot(tvec, pvec) * inv_det;
        if (u_bary < 0.0 || u_bary > 1.0) return false;

        Vec3   qvec   = cross(tvec, edge1);
        double v_bary = dot(r.direction(), qvec) * inv_det;
        if (v_bary < 0.0 || (u_bary + v_bary) > 1.0) return false;

        double t = dot(edge2, qvec) * inv_det;
        if (t <= ray_tmin || t >= ray_tmax) return false;

        double w_bary = 1.0 - u_bary - v_bary;
        rec.t = t;
        rec.p = r.at(t);
        rec.u = w_bary * uv0[0] + u_bary * uv1[0] + v_bary * uv2[0];
        rec.v = w_bary * uv0[1] + u_bary * uv1[1] + v_bary * uv2[1];
        rec.set_face_normal(r, face_normal);

        fill_hit_metadata(rec, ObjectType::Triangle, obj_color);
        return true;
    }
};

#endif // TRIANGULO_H
