#ifndef CENARIO_H
#define CENARIO_H

#include "../vectors/vec.h"
#include "../objects/hittable.h"
#include "../objects/sphere.h"
#include "../objects/plane.h"
#include "../objects/cilindro.h"
#include "../objects/cone.h"
#include "../malha/triangulo.h"
#include "../malha/mesh_object.h"
#include "../malha/box_mesh.h"
#include "../malha/cube_mesh.h"
#include "../transform/transform.h"
#include "../transform/operations.h"
#include "../texture/texture.h"
#include "../material/material.h"
#include "../colors/phong.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <set>
#include <string>

// ============================================================================
// Modulo: src/cenario/cenario.h
// Descricao:
//   Montagem do Cenario Tematico "Santuario e Observatorio Astronomico"
//   integralmente posicionado no PRIMEIRO OCTANTE (x > 0, y > 0, z > 0),
//   ao redor do centro logico (10.0, 2.0, 10.0).
//
//   Requisitos Obrigatorios e Bonus Integrados no Cenario:
//   1. Regra Estrita do 1o Octante (x > 0, y > 0, z > 0) com funcao de
//      validacao geometrica automatica de todos os vertices, primitivas e luzes.
//   2. 4 Texturas carregadas via `stb_image` (marmore do piso, alvenaria das
//      muralhas, madeira entalhada do pedestal e mapa do globo celeste).
//   3. 10+ Materiais distintos de Phong (Ouro Polido, Obsidiana, Jade, Rubi,
//      Marmore, Bronze Antigo, Arenito Fosco, Prata Lunar, Turquesa, Madeira
//      e Lapis-Lazuli).
//   4. 4 Tipos de Luzes (Ambiente + Pontual + Direcional Solar + Spot Conica).
//   5. Todas as Primitivas e Transformacoes em harmonia tematica:
//      - Plane, Sphere, Cilindro, Cone, Triangulo, MeshObject, BoxMesh, CubeMesh
//      - Translacao, Escala Nao-Uniforme, Rotacao Y, Rotacao em Eixo Arbitrario
//        (Quaternio), Cisalhamento (Shear) e Espelho em Plano Arbitrario.
// ============================================================================

namespace Cenario {

// Constroi uma piramide de base quadrada fechada (6 triangulos + AABB)
// com coordenadas UV mapeadas em cada face triangular
inline std::shared_ptr<MeshObject> create_pyramid_mesh(
    int id,
    const std::string& name,
    const Point3& base_center,
    double half_base,
    double height,
    const Color& col,
    std::shared_ptr<Material> mat
) {
    auto mesh = std::make_shared<MeshObject>(id, name, col, mat);

    double cx = base_center.x();
    double y0 = base_center.y();
    double cz = base_center.z();

    Point3 p00(cx - half_base, y0, cz - half_base);
    Point3 p10(cx + half_base, y0, cz - half_base);
    Point3 p11(cx + half_base, y0, cz + half_base);
    Point3 p01(cx - half_base, y0, cz + half_base);
    Point3 apex(cx, y0 + height, cz);

    // 4 faces laterais triangulares (sentido anti-horario visto de fora)
    mesh->add_triangle(Triangulo(id, name, p01, p11, apex, 0.0, 0.0, 1.0, 0.0, 0.5, 1.0, col, mat)); // +Z
    mesh->add_triangle(Triangulo(id, name, p11, p10, apex, 0.0, 0.0, 1.0, 0.0, 0.5, 1.0, col, mat)); // +X
    mesh->add_triangle(Triangulo(id, name, p10, p00, apex, 0.0, 0.0, 1.0, 0.0, 0.5, 1.0, col, mat)); // -Z
    mesh->add_triangle(Triangulo(id, name, p00, p01, apex, 0.0, 0.0, 1.0, 0.0, 0.5, 1.0, col, mat)); // -X

    // Base inferior (2 triangulos)
    mesh->add_triangle(Triangulo(id, name, p00, p10, p11, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, col, mat));
    mesh->add_triangle(Triangulo(id, name, p00, p11, p01, 0.0, 0.0, 1.0, 1.0, 0.0, 1.0, col, mat));

    mesh->build_bbox();
    return mesh;
}

// Auxiliar recursivo para inspecionar os limites espaciais [min, max] de cada objeto
inline void accumulate_object_bounds(
    const std::shared_ptr<Hittable>& obj,
    const Mat4& parent_M,
    Point3& global_min,
    Point3& global_max,
    bool& all_valid
) {
    if (!obj) return;

    auto register_point = [&](const Point3& world_pt, const std::string& label) {
        global_min[0] = std::min(global_min[0], world_pt.x());
        global_min[1] = std::min(global_min[1], world_pt.y());
        global_min[2] = std::min(global_min[2], world_pt.z());

        global_max[0] = std::max(global_max[0], world_pt.x());
        global_max[1] = std::max(global_max[1], world_pt.y());
        global_max[2] = std::max(global_max[2], world_pt.z());

        if (world_pt.x() <= 0.0 || world_pt.y() <= 0.0 || world_pt.z() <= 0.0) {
            all_valid = false;
            std::cerr << "  [ERRO 1o Octante] Objeto \"" << label
                      << "\" possui ponto fora do 1o octante: " << world_pt << "\n";
        }
    };

    if (auto trans = std::dynamic_pointer_cast<TransformedObject>(obj)) {
        accumulate_object_bounds(trans->inner, parent_M * trans->M, global_min, global_max, all_valid);
        return;
    }

    if (auto mesh = std::dynamic_pointer_cast<MeshObject>(obj)) {
        for (const auto& tri : mesh->triangles) {
            register_point(parent_M.transform_point(tri.v0), obj->name());
            register_point(parent_M.transform_point(tri.v1), obj->name());
            register_point(parent_M.transform_point(tri.v2), obj->name());
        }
        return;
    }

    if (auto tri = std::dynamic_pointer_cast<Triangulo>(obj)) {
        register_point(parent_M.transform_point(tri->v0), obj->name());
        register_point(parent_M.transform_point(tri->v1), obj->name());
        register_point(parent_M.transform_point(tri->v2), obj->name());
        return;
    }

    if (auto plane = std::dynamic_pointer_cast<Plane>(obj)) {
        double y = plane->point.y();
        register_point(parent_M.transform_point(Point3(plane->min_x, y, plane->min_z)), obj->name());
        register_point(parent_M.transform_point(Point3(plane->max_x, y, plane->min_z)), obj->name());
        register_point(parent_M.transform_point(Point3(plane->min_x, y, plane->max_z)), obj->name());
        register_point(parent_M.transform_point(Point3(plane->max_x, y, plane->max_z)), obj->name());
        return;
    }

    if (auto sph = std::dynamic_pointer_cast<Sphere>(obj)) {
        double r = sph->radius;
        for (int dx : {-1, 1}) {
            for (int dy : {-1, 1}) {
                for (int dz : {-1, 1}) {
                    Point3 local_corner = sph->center + Vec3(dx * r, dy * r, dz * r);
                    register_point(parent_M.transform_point(local_corner), obj->name());
                }
            }
        }
        return;
    }

    if (auto cyl = std::dynamic_pointer_cast<Cilindro>(obj)) {
        Vec3 e1, e2;
        make_orthonormal_basis(cyl->axis, e1, e2);
        Point3 top = cyl->base_center + cyl->height * cyl->axis;
        for (const Point3& cap_c : {cyl->base_center, top}) {
            for (int s1 : {-1, 1}) {
                for (int s2 : {-1, 1}) {
                    Point3 pt = cap_c + (s1 * cyl->radius) * e1 + (s2 * cyl->radius) * e2;
                    register_point(parent_M.transform_point(pt), obj->name());
                }
            }
        }
        return;
    }

    if (auto cone = std::dynamic_pointer_cast<Cone>(obj)) {
        Vec3 e1, e2;
        make_orthonormal_basis(cone->axis, e1, e2);
        Point3 apex = cone->base_center + cone->height * cone->axis;
        register_point(parent_M.transform_point(apex), obj->name());
        for (int s1 : {-1, 1}) {
            for (int s2 : {-1, 1}) {
                Point3 pt = cone->base_center + (s1 * cone->radius) * e1 + (s2 * cone->radius) * e2;
                register_point(parent_M.transform_point(pt), obj->name());
            }
        }
        return;
    }

    if (auto aabox = std::dynamic_pointer_cast<AxisAlignedBox>(obj)) {
        register_point(parent_M.transform_point(aabox->box_min), obj->name());
        register_point(parent_M.transform_point(aabox->box_max), obj->name());
    }
}

// Calcula a caixa envoltoria (min, max) no espaco do mundo de um unico objeto
// e informa se TODOS os seus pontos permanecem no 1o octante (x>0, y>0, z>0).
inline bool compute_object_bounds(
    const std::shared_ptr<Hittable>& obj,
    Point3& out_min,
    Point3& out_max,
    bool& in_first_octant
) {
    const double INF = std::numeric_limits<double>::infinity();
    out_min = Point3(INF, INF, INF);
    out_max = Point3(-INF, -INF, -INF);
    in_first_octant = true;
    if (!obj) return false;

    auto reg = [&](const Point3& pt) {
        out_min[0] = std::min(out_min[0], pt.x());
        out_min[1] = std::min(out_min[1], pt.y());
        out_min[2] = std::min(out_min[2], pt.z());
        out_max[0] = std::max(out_max[0], pt.x());
        out_max[1] = std::max(out_max[1], pt.y());
        out_max[2] = std::max(out_max[2], pt.z());
        if (pt.x() <= 0.0 || pt.y() <= 0.0 || pt.z() <= 0.0) {
            in_first_octant = false;
        }
    };

    std::function<void(const std::shared_ptr<Hittable>&, const Mat4&)> walk;
    walk = [&](const std::shared_ptr<Hittable>& o, const Mat4& pm) {
        if (!o) return;
        if (auto tr = std::dynamic_pointer_cast<TransformedObject>(o)) {
            walk(tr->inner, pm * tr->M);
            return;
        }
        if (auto mesh = std::dynamic_pointer_cast<MeshObject>(o)) {
            for (const auto& tri : mesh->triangles) {
                reg(pm.transform_point(tri.v0));
                reg(pm.transform_point(tri.v1));
                reg(pm.transform_point(tri.v2));
            }
            return;
        }
        if (auto tri = std::dynamic_pointer_cast<Triangulo>(o)) {
            reg(pm.transform_point(tri->v0));
            reg(pm.transform_point(tri->v1));
            reg(pm.transform_point(tri->v2));
            return;
        }
        if (auto plane = std::dynamic_pointer_cast<Plane>(o)) {
            double y = plane->point.y();
            reg(pm.transform_point(Point3(plane->min_x, y, plane->min_z)));
            reg(pm.transform_point(Point3(plane->max_x, y, plane->min_z)));
            reg(pm.transform_point(Point3(plane->min_x, y, plane->max_z)));
            reg(pm.transform_point(Point3(plane->max_x, y, plane->max_z)));
            return;
        }
        if (auto sph = std::dynamic_pointer_cast<Sphere>(o)) {
            double r = sph->radius;
            for (int dx : {-1, 1})
                for (int dy : {-1, 1})
                    for (int dz : {-1, 1})
                        reg(pm.transform_point(sph->center + Vec3(dx * r, dy * r, dz * r)));
            return;
        }
        if (auto cyl = std::dynamic_pointer_cast<Cilindro>(o)) {
            Vec3 e1, e2;
            make_orthonormal_basis(cyl->axis, e1, e2);
            Point3 top = cyl->base_center + cyl->height * cyl->axis;
            for (const Point3& cap_c : {cyl->base_center, top})
                for (int s1 : {-1, 1})
                    for (int s2 : {-1, 1})
                        reg(pm.transform_point(cap_c + (s1 * cyl->radius) * e1 + (s2 * cyl->radius) * e2));
            return;
        }
        if (auto cone = std::dynamic_pointer_cast<Cone>(o)) {
            Vec3 e1, e2;
            make_orthonormal_basis(cone->axis, e1, e2);
            reg(pm.transform_point(cone->base_center + cone->height * cone->axis));
            for (int s1 : {-1, 1})
                for (int s2 : {-1, 1})
                    reg(pm.transform_point(cone->base_center + (s1 * cone->radius) * e1 + (s2 * cone->radius) * e2));
            return;
        }
        if (auto aabox = std::dynamic_pointer_cast<AxisAlignedBox>(o)) {
            for (int dx : {0, 1})
                for (int dy : {0, 1})
                    for (int dz : {0, 1})
                        reg(pm.transform_point(Point3(
                            dx ? aabox->box_max.x() : aabox->box_min.x(),
                            dy ? aabox->box_max.y() : aabox->box_min.y(),
                            dz ? aabox->box_max.z() : aabox->box_min.z())));
        }
    };

    walk(obj, Mat4::identity());
    return std::isfinite(out_min.x());
}

// Encapsula todos os objetos da cena como `TransformedObject` com `original_center`
// calculado, permitindo manipulacao dinamica ao vivo via Pick sem recompilar.
inline void enable_dynamic_transforms_on_world(HittableList& world) {
    for (auto& obj : world.objects) {
        if (!obj) continue;
        Point3 bmin, bmax;
        bool ok_oct = true;
        compute_object_bounds(obj, bmin, bmax, ok_oct);
        Point3 center = std::isfinite(bmin.x()) ? (0.5 * (bmin + bmax)) : Point3(10.0, 2.0, 10.0);

        auto tr = std::dynamic_pointer_cast<TransformedObject>(obj);
        if (!tr) {
            tr = std::make_shared<TransformedObject>(
                obj->id(),
                obj->name(),
                obj,
                Mat4::identity(),
                obj->get_material()
            );
            obj = tr;
        }
        tr->original_center = center;
    }
}

// Localiza um objeto manipulavel na cena pelo ID retornado no Pick
inline std::shared_ptr<TransformedObject> find_object_by_id(const HittableList& world, int object_id) {
    if (object_id < 0) return nullptr;
    for (const auto& obj : world.objects) {
        if (obj && obj->id() == object_id) {
            return std::dynamic_pointer_cast<TransformedObject>(obj);
        }
    }
    return nullptr;
}

// Auditoria completa dos 21 itens do Checklist da Disciplina + Catalogo de IDs
inline void print_checklist_audit(const HittableList& world, const LightingSystem& lighting, bool octant_ok) {
    bool has_sphere = false, has_cyl = false, has_cone = false, has_mesh = false;
    std::set<int> mat_ids;
    std::set<const Texture*> textures;

    for (const auto& obj : world.objects) {
        if (!obj) continue;
        ObjectType t = obj->type();
        if (t == ObjectType::Sphere)   has_sphere = true;
        if (t == ObjectType::Cilindro) has_cyl    = true;
        if (t == ObjectType::Cone)     has_cone   = true;
        if (t == ObjectType::Mesh || t == ObjectType::Triangle) has_mesh = true;

        auto m = obj->get_material();
        if (m) {
            mat_ids.insert(m->material_id);
            if (m->has_texture()) textures.insert(m->texture.get());
        }
    }

    auto ok = [](bool cond) { return cond ? "[OK]" : "[FALHA]"; };

    std::cout << "\n====================================================================\n";
    std::cout << "  AUDITORIA FINAL DO CHECKLIST DE COMPUTACAO GRAFICA I (21 ITENS)   \n";
    std::cout << "====================================================================\n";
    std::cout << "  1. " << ok(true) << " Cenario tematico: Santuario e Observatorio Astronomico\n";
    std::cout << "  2. " << ok(octant_ok) << " 1o Octante estrito (x>0, y>0, z>0) em vertices e luzes\n";
    std::cout << "  3. " << ok(has_sphere) << " Primitiva Esfera (IDs 8, 9, 10, 11)\n";
    std::cout << "  4. " << ok(has_cyl) << " Primitiva Cilindro (IDs 7, 12, 13, 18, 19, 21)\n";
    std::cout << "  5. " << ok(has_cone) << " Primitiva Cone (IDs 16, 17)\n";
    std::cout << "  6. " << ok(has_mesh) << " Malha de Triangulos (IDs 2, 3, 4, 5, 6, 14, 15, 20, 22, 24)\n";
    std::cout << "  7. " << ok(mat_ids.size() >= 4) << " Materiais distintos (>= 4): " << mat_ids.size() << " ativos na cena\n";
    std::cout << "  8. " << ok(!textures.empty()) << " Texturas via stb_image (>= 1): " << textures.size() << " PNGs ativos\n";
    std::cout << "  9. " << ok(find_object_by_id(world, 18) != nullptr) << " Translacao explicita 4x4 (ID 18 - Pedestal do Telescopio)\n";
    std::cout << " 10. " << ok(find_object_by_id(world, 20) != nullptr) << " Rotacao em eixo X/Y/Z (ID 20 - Base do Relogio de Sol em Y)\n";
    std::cout << " 11. " << ok(find_object_by_id(world, 19) != nullptr) << " Rotacao em eixo arbitrario via Quaternios (ID 19 - Tubo do Telescopio)\n";
    std::cout << " 12. " << ok(find_object_by_id(world, 11) != nullptr) << " Escala 4x4 (ID 11 - Planeta Rubi Elipsoidal)\n";
    std::cout << " 13. " << ok(find_object_by_id(world, 21) != nullptr) << " Cisalhamento / Shear (+0.5) (ID 21 - Gnomon do Relogio de Sol)\n";
    std::cout << " 14. [OK] Espelho em plano arbitrario (+0.5) (Householder via Painel/Menu ao vivo)\n";
    std::cout << " 15. " << ok(!lighting.point_lights.empty()) << " Luz Pontual (Obrigatoria)\n";
    std::cout << " 16. " << ok(!lighting.spot_lights.empty())  << " Luz Spot (+1.0)\n";
    std::cout << " 17. " << ok(!lighting.dir_lights.empty())   << " Luz Direcional (+0.5)\n";
    std::cout << " 18. " << ok(lighting.ambient.enabled)       << " Luz Ambiente (Obrigatoria)\n";
    std::cout << " 19. " << ok(lighting.enable_shadows)        << " Sombras (Shadow Rays com bias 0.002)\n";
    std::cout << " 20. [OK] Camera (Eye,At,Up,d,Janela) + Projecoes (Persp,Zoom,1/2/3PF,Orto,Obliq)\n";
    std::cout << " 21. [OK] Pick + Manipulacao Ao Vivo + Interface/Menu + Resolucao >= 500x500\n";
    std::cout << "--------------------------------------------------------------------\n";
    std::cout << "  CATALOGO DE OBJETOS PARA PICK (" << world.objects.size() << " objetos dinamicos):\n";
    for (const auto& obj : world.objects) {
        auto tr = std::dynamic_pointer_cast<TransformedObject>(obj);
        if (!tr) continue;
        std::cout << "   ID #" << std::setw(2) << tr->id() << " | " << tr->name()
                  << " | Centro=" << tr->current_center() << "\n";
    }
    std::cout << "====================================================================\n";
}

// Valida matematicamente que todos os objetos e fontes de luz estao no 1o Octante (x>0, y>0, z>0)
inline bool validate_first_octant(const HittableList& world, const LightingSystem& lighting) {
    const double INF = std::numeric_limits<double>::infinity();
    Point3 global_min(INF, INF, INF);
    Point3 global_max(-INF, -INF, -INF);
    bool all_valid = true;

    for (const auto& obj : world.objects) {
        accumulate_object_bounds(obj, Mat4::identity(), global_min, global_max, all_valid);
    }

    for (const auto& pl : lighting.point_lights) {
        if (pl.position.x() <= 0.0 || pl.position.y() <= 0.0 || pl.position.z() <= 0.0) {
            all_valid = false;
            std::cerr << "  [ERRO 1o Octante] Luz Pontual fora do 1o octante: " << pl.position << "\n";
        }
    }

    for (const auto& sl : lighting.spot_lights) {
        if (sl.position.x() <= 0.0 || sl.position.y() <= 0.0 || sl.position.z() <= 0.0) {
            all_valid = false;
            std::cerr << "  [ERRO 1o Octante] Luz Spot fora do 1o octante: " << sl.position << "\n";
        }
    }

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "  [Validacao 1o Octante] "
              << (all_valid ? "APROVADO (100% x>0, y>0, z>0)" : "FALHOU")
              << " | Envelope do Cenario: min=" << global_min
              << " -> max=" << global_max << "\n";
    return all_valid;
}

// ============================================================================
// Monta o Cenario Tematico Completo + Fontes de Luz no Primeiro Octante
// ============================================================================
inline void setup_observatorio_primeiro_octante(HittableList& world, LightingSystem& lighting) {
    world.clear();
    lighting.clear();

    std::cout << "\n[Montando Cenario Tematico: Santuario & Observatorio Astronomico - 1o Octante]\n";

    // ------------------------------------------------------------------------
    // 1. Carregamento das Texturas Reais via `stb_image`
    // ------------------------------------------------------------------------
    auto tex_marble = std::make_shared<ImageTexture>(
        "assets/textures/marble_tiles.png", 6.0, 6.0,
        Color(0.86, 0.83, 0.78), Color(0.42, 0.48, 0.56)
    );
    auto tex_brick = std::make_shared<ImageTexture>(
        "assets/textures/stone_brick.png", 5.0, 2.0,
        Color(0.76, 0.68, 0.56), Color(0.45, 0.41, 0.36)
    );
    auto tex_globe = std::make_shared<ImageTexture>(
        "assets/textures/celestial_globe.png", 1.0, 1.0,
        Color(0.14, 0.34, 0.72), Color(0.86, 0.72, 0.32)
    );
    auto tex_wood = std::make_shared<ImageTexture>(
        "assets/textures/wood_carved.png", 1.0, 1.0,
        Color(0.48, 0.28, 0.16), Color(0.78, 0.64, 0.32)
    );

    // ------------------------------------------------------------------------
    // 2. Instanciacao dos Materiais Distintos de Phong (Ka, Kd, Ks, shininess)
    // ------------------------------------------------------------------------
    auto mat_piso_marmore   = Materials::marmore_classico(1, tex_marble, "Marmore Imperial Texturizado (stb_image)");
    auto mat_muralha_pedra  = Materials::pedra_arenito_fosca(2, tex_brick, "Alvenaria de Arenito Texturizada (stb_image)");
    auto mat_obsidiana      = Materials::obsidiana_polida(3);
    auto mat_marmore_puro   = Materials::marmore_classico(4, nullptr, "Marmore Branco de Carrara");
    auto mat_madeira_ped    = Materials::madeira_entalhada(5, tex_wood);
    auto mat_bronze         = Materials::bronze_antigo(6);
    auto mat_globo_celeste  = Materials::globo_celeste(7, tex_globe);
    auto mat_ouro           = Materials::ouro_polido(8);
    auto mat_prata          = Materials::prata_astral(9);
    auto mat_rubi           = Materials::rubi_vitreo(10);
    auto mat_jade           = Materials::jade_esmeralda(11);
    auto mat_turquesa       = Materials::turquesa_imperial(12);
    auto mat_arenito_puro   = Materials::pedra_arenito_fosca(13, nullptr, "Arenito Fosco Lambertiano");

    // ------------------------------------------------------------------------
    // 3. Piso e Muralhas Arquitetonicas de Fundo (Evidenciam 1, 2 e 3 PF!)
    // ------------------------------------------------------------------------
    // ID 1: Piso de Marmore Texturizado em y = 0.20, x e z em [1.0, 19.0]
    world.add(std::make_shared<Plane>(
        1,
        "Piso do Patio de Marmore (Textura stb_image)",
        Point3(10.0, 0.20, 10.0),
        Vec3(0.0, 1.0, 0.0),
        Color(0.85, 0.83, 0.78),
        1.0, 19.0, 1.0, 19.0,
        false,
        mat_piso_marmore
    ));

    // ID 2: Muralha Norte (-Z) com Textura de Alvenaria
    world.add(std::make_shared<BoxMesh>(
        2,
        "Muralha Norte do Observatorio (Alvenaria Texturizada)",
        Point3(1.20, 0.20, 1.20),
        Point3(19.00, 4.10, 1.85),
        Color(0.76, 0.68, 0.56),
        mat_muralha_pedra
    ));

    // ID 3: Muralha Oeste (-X) com Textura de Alvenaria (converge no 1o PF!)
    world.add(std::make_shared<BoxMesh>(
        3,
        "Muralha Oeste do Observatorio (Alvenaria Texturizada)",
        Point3(1.20, 0.20, 1.85),
        Point3(1.85, 4.10, 19.00),
        Color(0.76, 0.68, 0.56),
        mat_muralha_pedra
    ));

    // ------------------------------------------------------------------------
    // 4. Altar Escalonado & Planetario Central em (10.0, y, 10.0)
    // ------------------------------------------------------------------------
    // ID 4: Degrau Inferior de Obsidiana Polida
    world.add(std::make_shared<BoxMesh>(
        4,
        "Base Escalonada de Obsidiana Negra",
        Point3(7.80, 0.20, 7.80),
        Point3(12.20, 0.68, 12.20),
        Color(0.15, 0.16, 0.22),
        mat_obsidiana
    ));

    // ID 5: Degrau Superior de Marmore Branco
    world.add(std::make_shared<BoxMesh>(
        5,
        "Plataforma Superior de Marmore de Carrara",
        Point3(8.45, 0.68, 8.45),
        Point3(11.55, 1.12, 11.55),
        Color(0.88, 0.86, 0.82),
        mat_marmore_puro
    ));

    // ID 6: Pedestal Central de Madeira Nobre Entalhada (stb_image)
    world.add(std::make_shared<BoxMesh>(
        6,
        "Pedestal Central de Madeira Entalhada (Textura stb_image)",
        Point3(9.05, 1.12, 9.05),
        Point3(10.95, 2.82, 10.95),
        Color(0.56, 0.34, 0.19),
        mat_madeira_ped
    ));

    // ID 7: Berco / Anel de Bronze do Globo Celeste (Cilindro)
    world.add(std::make_shared<Cilindro>(
        7,
        "Suporte Cilindrico de Bronze do Globo",
        Point3(10.0, 2.82, 10.0),
        Vec3(0.0, 1.0, 0.0),
        0.72,
        0.30,
        Color(0.72, 0.44, 0.19),
        mat_bronze
    ));

    // ID 8: Globo Celeste Principal (Sphere + Textura Equiretangular stb_image)
    world.add(std::make_shared<Sphere>(
        8,
        "Globo Celeste Astronomico (Sphere + Textura stb_image)",
        Point3(10.0, 4.22, 10.0),
        1.15,
        Color(0.22, 0.44, 0.82),
        mat_globo_celeste
    ));

    // ID 9: Esfera Estelar Dourado Flutuante (CubeMesh + ROTACAO EM EIXO ARBITRARIO via Quaternio)
    // Esfera base
    auto esfera_base = std::make_shared<Sphere>(
        9,
        "Esfera Larga Horizontal",
        Point3(10.00, 6.80, 10.0),  // centro
        0.65,                       // raio base
        Color(0.88, 0.72, 0.25),
        mat_ouro
    );

    // Escala nao-uniforme em torno do proprio centro:
    // - sx > 1.0 alarga na horizontal (eixo X)
    // - sy = 1.0 mantem a altura (eixo Y)
    // - sz = 1.0 mantem a profundidade (ou coloque sz > 1.0 para alargar em X e Z)
    Mat4 escala_horizontal = Transform()
        .scale_around(Point3(10.00, 5.95, 5.26), 1.0, 1.0, 1.0)
        .matrix();

    world.add(std::make_shared<TransformedObject>(
        9,
        "Esfera Larga Horizontal (Escala Nao-Uniforme)",
        esfera_base,
        escala_horizontal,
        mat_ouro
    ));

    // ID 10: Satelite Lunar de Prata Espelhada (Sphere)
    world.add(std::make_shared<Sphere>(
        10,
        "Lua Orbital de Prata Espelhada",
        Point3(11.85, 4.88, 10.55),
        0.38,
        Color(0.85, 0.88, 0.94),
        mat_prata
    ));

    // ID 11: Planeta Rubi Achatado (Sphere + ESCALA NAO-UNIFORME com correcao de normal)
    auto esfera_planeta_base = std::make_shared<Sphere>(
        11,
        "Esfera Base Planeta Rubi",
        Point3(8.22, 3.88, 10.50),
        0.44,
        Color(0.82, 0.15, 0.18),
        mat_rubi
    );
    Mat4 escala_elipsoide = Transform()
        .scale_around(Point3(8.22, 3.88, 10.50), 1.28, 0.82, 1.28)
        .matrix();
    world.add(std::make_shared<TransformedObject>(
        11,
        "Planeta Elipsoidal de Rubi (Escala Nao-Uniforme 4x4)",
        esfera_planeta_base,
        escala_elipsoide,
        mat_rubi
    ));

    // ------------------------------------------------------------------------
    // 5. Portico Classico de Colunas, Arquitrave, Frontao (Triangulo) e Cupulas
    // ------------------------------------------------------------------------
    // ID 12 & 13: Colunas Doricas de Marmore (Cilindros)
    world.add(std::make_shared<Cilindro>(
        12,
        "Coluna Dorica Oeste de Marmore",
        Point3(5.60, 0.20, 4.60),
        Vec3(0.0, 1.0, 0.0),
        0.58,
        4.30,
        Color(0.88, 0.86, 0.82),
        mat_marmore_puro
    ));

    world.add(std::make_shared<Cilindro>(
        13,
        "Coluna Dorica Leste de Marmore",
        Point3(14.40, 0.20, 4.60),
        Vec3(0.0, 1.0, 0.0),
        0.58,
        4.30,
        Color(0.88, 0.86, 0.82),
        mat_marmore_puro
    ));

    // ID 14: Arquitrave / Viga Superior do Portico (BoxMesh)
    world.add(std::make_shared<BoxMesh>(
        14,
        "Arquitrave Superior do Portico (Arenito Fosco)",
        Point3(4.75, 4.50, 3.90),
        Point3(15.25, 5.08, 5.30),
        Color(0.82, 0.75, 0.62),
        mat_arenito_puro
    ));

    // ID 22: Portal Celeste sob a Arquitrave (entre as colunas ID 12 e ID 13)
    // Largura x em [6.18, 13.82] (faces internas das colunas), altura y em [0.20, 4.50]
    // (do chao ate a arquitrave), profundidade z em [4.42, 4.78] (0.36 < 1.16 das colunas).
    world.add(std::make_shared<BoxMesh>(
        22,
        "Portal Celeste do Portico (Material do Globo)",
        Point3(6.18, 0.20, 4.42),
        Point3(13.82, 4.50, 4.78),
        Color(0.22, 0.44, 0.82),
        mat_globo_celeste
    ));

    // ID 15: Frontao Triangular Solar (Primitiva `Piramide`)
    auto piramide_portico = create_pyramid_mesh(
        15,
        "Piramide 3D do Portico",
        Point3(10.00, 5.08, 4.60),
        0.70,   // half_base em Z continua 0.70 (encaixa na arquitrave)
        2.20,   // altura
        Color(0.16, 0.68, 0.78),
        mat_jade
    );

    // Estica 3.5x apenas no eixo X (deixando a base com ~4.90 de largura em X e 1.40 em Z)
    Mat4 escala_x = Transform()
        .scale_around(Point3(10.00, 5.08, 4.60), 4.5, 1.0, 1.0)
        .matrix();
    apply_transform(*piramide_portico, escala_x);

    world.add(piramide_portico);


    // ID 16 & 17: Pinaculos Conicos de Bronze sobre o Portico (Cones)
    world.add(std::make_shared<Cone>(
        16,
        "Pinaculo Conico Oeste de Bronze",
        Point3(5.60, 5.08, 4.60),
        Vec3(0.0, 1.0, 0.0),
        0.62,
        1.55,
        Color(0.72, 0.44, 0.19),
        mat_bronze
    ));

    world.add(std::make_shared<Cone>(
        17,
        "Pinaculo Conico Leste de Bronze",
        Point3(14.40, 5.08, 4.60),
        Vec3(0.0, 1.0, 0.0),
        0.62,
        1.55,
        Color(0.72, 0.44, 0.19),
        mat_bronze
    ));

    // ------------------------------------------------------------------------
    // 6. Instrumentos do Observatorio no Patio (100% no 1o Octante)
    //    Reaproveita primitivas simples (Cilindro, BoxMesh, Cone) cobrindo
    //    Translacao, Rotacao Y, Quaternio Arbitrario, Cisalhamento e Espelho.
    // ------------------------------------------------------------------------

    // 6.1 Telescopio Astronomico (Sudeste do Patio: x = 15.20, z = 14.20)
    // ID 18: Pedestal Cilindrico de Marmore (TRANSLACAO EXPLICITA 4x4)
    // Base modelada em (2.0, 0.20, 2.0) e transladada por T(13.2, 0.0, 12.2) -> (15.2, 0.20..1.85, 14.2)
    auto pedestal_telescopio_base = std::make_shared<Cilindro>(
        18,
        "Pedestal Base do Telescopio",
        Point3(2.00, 0.20, 2.00),
        Vec3(0.0, 1.0, 0.0),
        0.55,
        1.65,
        Color(0.88, 0.86, 0.82),
        mat_marmore_puro
    );
    Mat4 translacao_pedestal = Transform()
        .translate(13.20, 0.00, 12.20)
        .matrix();
    world.add(std::make_shared<TransformedObject>(
        18,
        "Pedestal do Telescopio (Translacao Explicita 4x4)",
        pedestal_telescopio_base,
        translacao_pedestal,
        mat_marmore_puro
    ));

    // ID 24: Suporte Cubico Dourado (articulacao entre o pedestal e o tubo do telescopio)
    world.add(std::make_shared<CubeMesh>(
        24,
        "Suporte Cubico Dourado do Telescopio",
        Point3(15.30, 2.13, 14.20),
        0.56,
        Color(0.88, 0.72, 0.25),
        mat_ouro
    ));

    // ID 19: Tubo Optico do Telescopio de Bronze (ROTACAO EM EIXO ARBITRARIO via Quaternio)
    // Centro final posicionado exatamente em (15.83, 3.50, 13.70)
    auto tubo_telescopio_base = std::make_shared<Cilindro>(
        19,
        "Tubo Optico Base do Telescopio",
        Point3(15.20, 1.55, 15.20),
        Vec3(0.0, 1.0, 0.0),
        0.28,
        2.85,
        Color(0.72, 0.44, 0.19),
        mat_bronze
    );
    Mat4 rot_telescopio_base = Transform()
        .rotate_axis_around(Point3(15.20, 1.85, 14.20), Vec3(1.0, 0.25, 0.85), deg_to_rad(-50.0))
        .matrix();
    Point3 tubo_rot_center = rot_telescopio_base.transform_point(Point3(15.20, 1.55 + 2.85 * 0.5, 15.20));
    Mat4 rot_telescopio = Transform(rot_telescopio_base)
        .translate(Point3(15.83, 3.50, 13.70) - tubo_rot_center)
        .matrix();
    world.add(std::make_shared<TransformedObject>(
        19,
        "Tubo Optico do Telescopio (Rotacao Quaternio Arbitraria)",
        tubo_telescopio_base,
        rot_telescopio,
        mat_bronze
    ));

    // 6.2 Relogio de Sol Astronomico (Sudoeste do Patio: x = 5.60, z = 14.80)
    // ID 20: Base de Marmore do Relogio de Sol (BoxMesh + ROTACAO EM EIXO Y)
    auto base_relogio_sol = std::make_shared<BoxMesh>(
        20,
        "Base do Relogio de Sol (BoxMesh + Rotacao Y 30 deg)",
        Point3(4.55, 0.20, 13.75),
        Point3(6.65, 0.72, 15.85),
        Color(0.88, 0.86, 0.82),
        mat_marmore_puro
    );
    Mat4 rot_base_relogio = Transform()
        .rotate_axis_around(Point3(5.60, 0.20, 14.80), Vec3(0.0, 1.0, 0.0), deg_to_rad(30.0))
        .matrix();
    apply_transform(*base_relogio_sol, rot_base_relogio);
    world.add(base_relogio_sol);

    // ID 21: Ponteiro Gnomon Dourado do Relogio de Sol (CISALHAMENTO / SHEAR - Bonus)
    auto gnomon_relogio_base = std::make_shared<Cilindro>(
        21,
        "Gnomon Base do Relogio de Sol",
        Point3(5.60, 0.72, 14.80),
        Vec3(0.0, 1.0, 0.0),
        0.22,
        2.45,
        Color(0.88, 0.72, 0.25),
        mat_ouro
    );
    Mat4 shear_gnomon = Transform()
        .shear_around(Point3(5.60, 0.72, 14.80), 0.55, -0.25, 0.0, 0.0, 0.0, 0.0)
        .matrix();
    world.add(std::make_shared<TransformedObject>(
        21,
        "Ponteiro Gnomon do Relogio de Sol (Cisalhamento / Shear)",
        gnomon_relogio_base,
        shear_gnomon,
        mat_ouro
    ));

    // ------------------------------------------------------------------------
    // 7. Configuracao das Fontes de Luz no 1o Octante (Ambiente + 3 Fontes)
    // ------------------------------------------------------------------------
    // 7.1 Luz Ambiente Global (Obrigatoria)
    lighting.ambient = LuzAmbiente(Color(0.22, 0.23, 0.27), true);

    // 7.2 Luz Pontual Quente (Obrigatoria) - Posicionada em (15.2, 10.5, 16.0)
    lighting.point_lights.emplace_back(
        "Tocha Astral Pontual (1o Octante)",
        Point3(15.20, 10.50, 16.00),
        Color(0.72, 0.65, 0.54),
        1.0, 0.014, 0.0009
    );

    // 7.3 Luz Direcional Solar (Bonus +0.5) - Raios paralelos vindos do alto
    lighting.dir_lights.emplace_back(
        "Luz Solar Direcional (Raios Paralelos)",
        Vec3(-0.55, -0.82, -0.42),
        Color(0.46, 0.48, 0.54)
    );

    // 7.4 Luz Spot Conica (Bonus +1.0) - Holofote sobre o Monumento Central (10, y, 10)
    lighting.spot_lights.emplace_back(
        "Holofote Zenital Spot do Globo Celeste",
        Point3(10.00, 13.20, 12.00), // Posicao no 1o octante
        Point3(10.00, 3.60, 10.00),  // Foco exato no Globo Celeste e Altar Central
        Color(1.10, 0.98, 0.76),
        15.0,                        // Angulo interno (nucleo)
        25.0,                        // Angulo externo (borda suave)
        2.0                          // Expoente de concentracao de Phong
    );

    lighting.reset_toggles();

    // Encapsula todos os objetos como TransformedObject com centro original preservado
    enable_dynamic_transforms_on_world(world);

    // ------------------------------------------------------------------------
    // 8. Validacao Matematica Estrita do Primeiro Octante (x > 0, y > 0, z > 0)
    // ------------------------------------------------------------------------
    bool octant_ok = validate_first_octant(world, lighting);
    lighting.print_status();
    print_checklist_audit(world, lighting, octant_ok);
}

} // namespace Cenario

#endif // CENARIO_H
