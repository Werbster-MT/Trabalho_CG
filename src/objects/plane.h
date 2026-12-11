#ifndef PLANE_H
#define PLANE_H

#include "hittable.h"

// ============================================================================
// Modulo: src/objects/plane.h (Pessoa 2)
// Plano finito delimitado no 1o Octante (x > 0, y > 0, z > 0)
// Equacao: (P - P0) . n = 0
// ============================================================================
class Plane : public Hittable {
public:
    Point3 point;
    Vec3   normal_vec;
    double min_x, max_x;
    double min_z, max_z;
    bool   checkerboard;

    Plane(int id, const std::string& name, const Point3& p0, const Vec3& n,
          const Color& col, double xmin_bound = 0.5, double xmax_bound = 19.5,
          double zmin_bound = 0.5, double zmax_bound = 19.5,
          bool use_checker = true, std::shared_ptr<Material> m = nullptr)
        : point(p0), normal_vec(unit_vector(n)),
          min_x(xmin_bound), max_x(xmax_bound),
          min_z(zmin_bound), max_z(zmax_bound),
          checkerboard(use_checker) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Plane; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        double denom = dot(normal_vec, r.direction());
        if (std::fabs(denom) < 1e-8) return false;

        double t = dot(point - r.origin(), normal_vec) / denom;
        if (t <= ray_tmin || t >= ray_tmax) return false;

        Point3 p = r.at(t);

        // Delimitacao finita estrita no 1o octante (x > 0, y > 0, z > 0)
        if (p.x() < min_x || p.x() > max_x || p.z() < min_z || p.z() > max_z || p.y() <= 0.0) {
            return false;
        }

        rec.t = t;
        rec.p = p;
        rec.set_face_normal(r, normal_vec);

        double span_x = max_x - min_x;
        double span_z = max_z - min_z;
        rec.u = (span_x > 1e-12) ? clamp_val((p.x() - min_x) / span_x, 0.0, 1.0) : 0.0;
        rec.v = (span_z > 1e-12) ? clamp_val((p.z() - min_z) / span_z, 0.0, 1.0) : 0.0;

        Color surface_col = obj_color;
        if (checkerboard) {
            int ix = static_cast<int>(std::floor(p.x()));
            int iz = static_cast<int>(std::floor(p.z()));
            bool is_even = ((ix + iz) % 2 == 0);
            surface_col = is_even ? obj_color : (obj_color * 0.55);
        }

        fill_hit_metadata(rec, ObjectType::Plane, surface_col);
        return true;
    }
};

#endif // PLANE_H
