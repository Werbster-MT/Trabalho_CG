#ifndef MESH_OBJECT_H
#define MESH_OBJECT_H

#include "triangulo.h"
#include <limits>
#include <vector>

// ============================================================================
// Modulo: src/malha/mesh_object.h (Pessoa 2)
// Caixa envoltoria (AABB) + Malha composta por lista de triangulos (MeshObject).
// ============================================================================
struct AABB {
    Point3 min_pt;
    Point3 max_pt;

    AABB() {
        const double inf = std::numeric_limits<double>::infinity();
        min_pt = Point3(inf, inf, inf);
        max_pt = Point3(-inf, -inf, -inf);
    }

    AABB(const Point3& pmin, const Point3& pmax) : min_pt(pmin), max_pt(pmax) {}

    void expand(const Point3& p) {
        min_pt[0] = std::min(min_pt[0], p.x());
        min_pt[1] = std::min(min_pt[1], p.y());
        min_pt[2] = std::min(min_pt[2], p.z());

        max_pt[0] = std::max(max_pt[0], p.x());
        max_pt[1] = std::max(max_pt[1], p.y());
        max_pt[2] = std::max(max_pt[2], p.z());
    }

    void pad(double eps = 1e-5) {
        for (int a = 0; a < 3; a++) {
            if ((max_pt[a] - min_pt[a]) < eps) {
                min_pt[a] -= eps * 0.5;
                max_pt[a] += eps * 0.5;
            }
        }
    }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax) const {
        double tmin = ray_tmin;
        double tmax = ray_tmax;

        for (int a = 0; a < 3; a++) {
            double dir_a = r.direction()[a];
            if (std::fabs(dir_a) < 1e-12) {
                if (r.origin()[a] < min_pt[a] || r.origin()[a] > max_pt[a]) {
                    return false;
                }
                continue;
            }

            double inv_d = 1.0 / dir_a;
            double t0 = (min_pt[a] - r.origin()[a]) * inv_d;
            double t1 = (max_pt[a] - r.origin()[a]) * inv_d;
            if (inv_d < 0.0) std::swap(t0, t1);

            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);
            if (tmax <= tmin) return false;
        }
        return true;
    }
};

class MeshObject : public Hittable {
public:
    std::vector<Triangulo> triangles;
    AABB bbox;
    bool has_bbox = false;

    MeshObject(int id, const std::string& name, const Color& col,
               std::shared_ptr<Material> m = nullptr) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Mesh; }

    void clear_triangles() {
        triangles.clear();
        bbox = AABB();
        has_bbox = false;
    }

    void add_triangle(const Triangulo& tri) {
        triangles.push_back(tri);
    }

    void build_bbox() {
        if (triangles.empty()) {
            has_bbox = false;
            return;
        }
        bbox = AABB();
        for (const auto& tri : triangles) {
            bbox.expand(tri.v0);
            bbox.expand(tri.v1);
            bbox.expand(tri.v2);
        }
        bbox.pad(1e-5);
        has_bbox = true;
    }

    std::size_t triangle_count() const {
        return triangles.size();
    }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        if (triangles.empty()) return false;
        if (has_bbox && !bbox.hit(r, ray_tmin, ray_tmax)) return false;

        HitRecord temp_rec;
        bool   hit_anything   = false;
        double closest_so_far = ray_tmax;

        for (const auto& tri : triangles) {
            if (tri.hit(r, ray_tmin, closest_so_far, temp_rec)) {
                hit_anything   = true;
                closest_so_far = temp_rec.t;
                rec            = temp_rec;
            }
        }

        if (!hit_anything) return false;

        fill_hit_metadata(rec, ObjectType::Mesh, obj_color);
        return true;
    }
};

#endif // MESH_OBJECT_H
