#ifndef CUBE_MESH_H
#define CUBE_MESH_H

#include "box_mesh.h"

// ============================================================================
// Modulo: src/malha/cube_mesh.h (Pessoa 2)
// Cubo em malha de 12 triangulos centrado em `center` com aresta `side_length`.
// ============================================================================
class CubeMesh : public BoxMesh {
public:
    Point3 center;
    double side_length;

    CubeMesh(int id, const std::string& name, const Point3& c, double side,
             const Color& col, std::shared_ptr<Material> m = nullptr)
        : BoxMesh(id, name,
                  c - Vec3(side * 0.5, side * 0.5, side * 0.5),
                  c + Vec3(side * 0.5, side * 0.5, side * 0.5),
                  col, m),
          center(c), side_length(side) {}
};

#endif // CUBE_MESH_H
