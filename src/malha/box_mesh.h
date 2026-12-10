#ifndef BOX_MESH_H
#define BOX_MESH_H

#include "mesh_object.h"

// ============================================================================
// Modulo: src/malha/box_mesh.h (Pessoa 2)
// Caixa ortogonal construida como malha fechada de 12 triangulos + AABB.
// ============================================================================
class BoxMesh : public MeshObject {
public:
    Point3 box_min;
    Point3 box_max;

    BoxMesh(int id, const std::string& name, const Point3& pmin, const Point3& pmax,
            const Color& col, std::shared_ptr<Material> m = nullptr)
        : MeshObject(id, name, col, m),
          box_min(std::min(pmin.x(), pmax.x()), std::min(pmin.y(), pmax.y()), std::min(pmin.z(), pmax.z())),
          box_max(std::max(pmin.x(), pmax.x()), std::max(pmin.y(), pmax.y()), std::max(pmin.z(), pmax.z())) {
        build_faces();
    }

private:
    void add_quad(const Point3& a, const Point3& b, const Point3& c, const Point3& d) {
        add_triangle(Triangulo(obj_id, obj_name, a, b, c, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, obj_color, mat));
        add_triangle(Triangulo(obj_id, obj_name, a, c, d, 0.0, 0.0, 1.0, 1.0, 0.0, 1.0, obj_color, mat));
    }

    void build_faces() {
        double x0 = box_min.x(), y0 = box_min.y(), z0 = box_min.z();
        double x1 = box_max.x(), y1 = box_max.y(), z1 = box_max.z();

        Point3 p000(x0, y0, z0), p100(x1, y0, z0);
        Point3 p110(x1, y1, z0), p010(x0, y1, z0);
        Point3 p001(x0, y0, z1), p101(x1, y0, z1);
        Point3 p111(x1, y1, z1), p011(x0, y1, z1);

        add_quad(p001, p101, p111, p011); // +Z (frente)
        add_quad(p100, p000, p010, p110); // -Z (tras)
        add_quad(p101, p100, p110, p111); // +X (direita)
        add_quad(p000, p001, p011, p010); // -X (esquerda)
        add_quad(p011, p111, p110, p010); // +Y (topo)
        add_quad(p000, p100, p101, p001); // -Y (base)

        build_bbox();
    }
};

#endif // BOX_MESH_H
