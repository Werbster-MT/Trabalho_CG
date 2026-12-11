#ifndef SPHERE_H
#define SPHERE_H

#include "hittable.h"

// ============================================================================
// Modulo: src/objects/sphere.h (Pessoa 2)
// Esfera analitica: (P - C) . (P - C) = R^2
// ============================================================================
class Sphere : public Hittable {
public:
    Point3 center;
    double radius;

    Sphere(int id, const std::string& name, const Point3& c, double r,
           const Color& col, std::shared_ptr<Material> m = nullptr)
        : center(c), radius(r) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Sphere; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        if (radius <= 0.0) return false;

        Vec3 oc = r.origin() - center;
        double a = r.direction().length_squared();
        double half_b = dot(oc, r.direction());
        double c = oc.length_squared() - radius * radius;

        double discriminant = half_b * half_b - a * c;
        if (discriminant < 0.0) return false;

        double sqrtd = std::sqrt(discriminant);

        // Menor raiz valida dentro do intervalo (ray_tmin, ray_tmax)
        double root = (-half_b - sqrtd) / a;
        if (root <= ray_tmin || root >= ray_tmax) {
            root = (-half_b + sqrtd) / a;
            if (root <= ray_tmin || root >= ray_tmax) {
                return false;
            }
        }

        rec.t = root;
        rec.p = r.at(rec.t);

        Vec3 outward_normal = (rec.p - center) / radius;
        rec.set_face_normal(r, outward_normal);
        compute_sphere_uv(outward_normal, rec.u, rec.v);

        fill_hit_metadata(rec, ObjectType::Sphere, obj_color);
        return true;
    }

private:
    static void compute_sphere_uv(const Vec3& p, double& u, double& v) {
        double theta = std::acos(clamp_val(-p.y(), -1.0, 1.0));
        double phi   = std::atan2(-p.z(), p.x()) + M_PI;
        u = phi / (2.0 * M_PI);
        v = theta / M_PI;
    }
};

#endif // SPHERE_H
