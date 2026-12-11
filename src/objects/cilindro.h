#ifndef CILINDRO_H
#define CILINDRO_H

#include "hittable.h"

// ============================================================================
// Modulo: src/objects/cilindro.h (Pessoa 2)
// Cilindro circular reto finito definido por:
//   - base_center (B): centro da base inferior
//   - axis        (a): eixo unitario da base ate o topo
//   - radius      (R): raio do cilindro
//   - height      (H): altura do cilindro (topo em B + H * a)
// Testa superficie lateral + tampas inferior e superior (discos).
// ============================================================================
class Cilindro : public Hittable {
public:
    Point3 base_center;
    Vec3   axis;
    double radius;
    double height;
    bool   capped;

    Cilindro(int id, const std::string& name, const Point3& base, const Vec3& ax,
             double r, double h, const Color& col,
             std::shared_ptr<Material> m = nullptr, bool is_capped = true)
        : base_center(base), axis(unit_vector(ax)), radius(r), height(h), capped(is_capped) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Cilindro; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        if (radius <= 0.0 || height <= 0.0) return false;

        double closest_t = ray_tmax;
        bool   hit_any   = false;
        Vec3   best_normal;
        double best_u = 0.0, best_v = 0.0;

        // 1. Teste com o corpo cilindrico lateral
        double t_lat = 0.0, u_lat = 0.0, v_lat = 0.0;
        Vec3   n_lat;
        if (hit_lateral(r, ray_tmin, closest_t, t_lat, n_lat, u_lat, v_lat)) {
            hit_any     = true;
            closest_t   = t_lat;
            best_normal = n_lat;
            best_u      = u_lat;
            best_v      = v_lat;
        }

        // 2. Teste com os discos das tampas inferior e superior
        if (capped) {
            double t_cap = 0.0, u_cap = 0.0, v_cap = 0.0;
            if (intersect_disk(r, ray_tmin, closest_t, base_center, -axis, radius, t_cap, u_cap, v_cap)) {
                hit_any     = true;
                closest_t   = t_cap;
                best_normal = -axis;
                best_u      = u_cap;
                best_v      = v_cap;
            }

            Point3 top_center = base_center + height * axis;
            if (intersect_disk(r, ray_tmin, closest_t, top_center, axis, radius, t_cap, u_cap, v_cap)) {
                hit_any     = true;
                closest_t   = t_cap;
                best_normal = axis;
                best_u      = u_cap;
                best_v      = v_cap;
            }
        }

        if (!hit_any) return false;

        rec.t = closest_t;
        rec.p = r.at(closest_t);
        rec.u = best_u;
        rec.v = best_v;
        rec.set_face_normal(r, best_normal);

        fill_hit_metadata(rec, ObjectType::Cilindro, obj_color);
        return true;
    }

private:
    bool hit_lateral(const Ray& r, double ray_tmin, double ray_tmax,
                     double& t_hit, Vec3& outward_normal, double& u_out, double& v_out) const {
        Vec3 dp      = r.origin() - base_center;
        Vec3 d_perp  = r.direction() - dot(r.direction(), axis) * axis;
        Vec3 dp_perp = dp - dot(dp, axis) * axis;

        double a = d_perp.length_squared();
        if (a < 1e-12) return false; // Raio paralelo ao eixo do cilindro

        double half_b = dot(dp_perp, d_perp);
        double c = dp_perp.length_squared() - radius * radius;
        double discriminant = half_b * half_b - a * c;
        if (discriminant < 0.0) return false;

        double sqrtd = std::sqrt(discriminant);
        double roots[2] = { (-half_b - sqrtd) / a, (-half_b + sqrtd) / a };

        for (double root : roots) {
            if (root <= ray_tmin || root >= ray_tmax) continue;

            Point3 p = r.at(root);
            Vec3 rel = p - base_center;
            double proj_h = dot(rel, axis);
            if (proj_h < 0.0 || proj_h > height) continue;

            Vec3 radial = rel - proj_h * axis;
            outward_normal = unit_vector(radial);

            Vec3 e1, e2;
            make_orthonormal_basis(axis, e1, e2);
            double phi = std::atan2(dot(radial, e2), dot(radial, e1)) + M_PI;
            u_out = phi / (2.0 * M_PI);
            v_out = proj_h / height;
            t_hit = root;
            return true;
        }
        return false;
    }
};

#endif // CILINDRO_H
