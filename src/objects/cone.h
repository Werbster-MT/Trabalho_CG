#ifndef CONE_H
#define CONE_H

#include "hittable.h"

// ============================================================================
// Modulo: src/objects/cone.h (Pessoa 2)
// Cone circular reto finito definido por:
//   - base_center (B): centro do disco da base
//   - axis        (a): eixo unitario da base ate o apice (vertice)
//   - radius      (R): raio da base
//   - height      (H): altura ate o apice V = B + H * a
// Testa superficie conica lateral (apenas folha valida s in [0, H]) e base.
// ============================================================================
class Cone : public Hittable {
public:
    Point3 base_center;
    Vec3   axis;
    double radius;
    double height;
    bool   capped;

    Cone(int id, const std::string& name, const Point3& base, const Vec3& ax,
         double r, double h, const Color& col,
         std::shared_ptr<Material> m = nullptr, bool is_capped = true)
        : base_center(base), axis(unit_vector(ax)), radius(r), height(h), capped(is_capped) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Cone; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        if (radius <= 0.0 || height <= 0.0) return false;

        double closest_t = ray_tmax;
        bool   hit_any   = false;
        Vec3   best_normal;
        double best_u = 0.0, best_v = 0.0;

        // 1. Teste com a superficie conica lateral
        double t_lat = 0.0, u_lat = 0.0, v_lat = 0.0;
        Vec3   n_lat;
        if (hit_lateral(r, ray_tmin, closest_t, t_lat, n_lat, u_lat, v_lat)) {
            hit_any     = true;
            closest_t   = t_lat;
            best_normal = n_lat;
            best_u      = u_lat;
            best_v      = v_lat;
        }

        // 2. Teste com o disco da base
        if (capped) {
            double t_cap = 0.0, u_cap = 0.0, v_cap = 0.0;
            if (intersect_disk(r, ray_tmin, closest_t, base_center, -axis, radius, t_cap, u_cap, v_cap)) {
                hit_any     = true;
                closest_t   = t_cap;
                best_normal = -axis;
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

        fill_hit_metadata(rec, ObjectType::Cone, obj_color);
        return true;
    }

private:
    bool hit_lateral(const Ray& r, double ray_tmin, double ray_tmax,
                     double& t_hit, Vec3& outward_normal, double& u_out, double& v_out) const {
        Point3 apex      = base_center + height * axis;
        Vec3   down_axis = -axis; // Vetor unitario do apice para a base

        double hyp_sq = height * height + radius * radius;
        double cos2   = (height * height) / hyp_sq;
        double sin2   = (radius * radius) / hyp_sq;

        Vec3   co   = r.origin() - apex;
        double d_v  = dot(r.direction(), down_axis);
        double co_v = dot(co, down_axis);

        double a      = d_v * d_v - cos2 * r.direction().length_squared();
        double half_b = d_v * co_v - cos2 * dot(r.direction(), co);
        double c      = co_v * co_v - cos2 * co.length_squared();

        double candidates[2];
        int    num_candidates = 0;

        if (std::fabs(a) < 1e-12) {
            // Caso degenerado: raio paralelo a uma geratriz do cone (equacao linear)
            if (std::fabs(half_b) > 1e-12) {
                candidates[num_candidates++] = -c / (2.0 * half_b);
            }
        } else {
            double discriminant = half_b * half_b - a * c;
            if (discriminant < 0.0) return false;

            double sqrtd = std::sqrt(discriminant);
            double r1 = (-half_b - sqrtd) / a;
            double r2 = (-half_b + sqrtd) / a;
            if (r1 > r2) std::swap(r1, r2);
            candidates[num_candidates++] = r1;
            candidates[num_candidates++] = r2;
        }

        for (int i = 0; i < num_candidates; i++) {
            double root = candidates[i];
            if (root <= ray_tmin || root >= ray_tmax) continue;

            Point3 p = r.at(root);
            Vec3   q = p - apex;
            double s = dot(q, down_axis); // Distancia axial a partir do apice

            // Filtra apenas a folha finita [0, height] (rejeita folha espelho s < 0)
            if (s < 0.0 || s > height) continue;

            Vec3 q_perp = q - s * down_axis;
            Vec3 grad   = cos2 * q_perp - sin2 * s * down_axis;
            outward_normal = (grad.length_squared() > 1e-16) ? unit_vector(grad) : axis;

            Vec3 e1, e2;
            make_orthonormal_basis(axis, e1, e2);
            double phi = std::atan2(dot(q_perp, e2), dot(q_perp, e1)) + M_PI;
            u_out = phi / (2.0 * M_PI);
            v_out = 1.0 - (s / height);
            t_hit = root;
            return true;
        }
        return false;
    }
};

#endif // CONE_H
