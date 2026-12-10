#ifndef HITTABLE_H
#define HITTABLE_H

#include "../ray/ray.h"
#include <memory>
#include <vector>
#include <string>
#include <cmath>

// ============================================================================
// Modulo: src/objects/hittable.h
// Interface Base para Intersecao Raio-Objeto e Identificacao no Pick (Pessoa 1)
// + Base compartilhada para Primitivas (Pessoa 2) e Materiais/UV (Pessoa 3)
//
// Pontos de integracao:
// - Pessoa 2: Herda de `Hittable` para implementar `Sphere`, `Plane`,
//   `Cilindro`, `Cone`, `Triangulo`, `MeshObject`, `BoxMesh` e `CubeMesh`.
// - Pessoa 3: Utiliza `HitRecord` (ponto, normal, u, v, material) para
//   calcular o Modelo de Phong (Ambiente + Difusa + Especular) e Shadow Rays.
// ============================================================================

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

class Hittable;

// Enumeracao dos tipos de primitivas para identificacao no Pick
enum class ObjectType {
    Sphere,
    Plane,
    Cilindro,
    Cone,
    Mesh,
    Triangle,
    Box,
    Unknown
};

// Funcao auxiliar para converter ObjectType em texto legivel no Pick
inline std::string object_type_to_string(ObjectType type) {
    switch (type) {
        case ObjectType::Sphere:   return "Esfera (Sphere)";
        case ObjectType::Plane:    return "Plano (Plane)";
        case ObjectType::Cilindro: return "Cilindro (Cylinder)";
        case ObjectType::Cone:     return "Cone";
        case ObjectType::Mesh:     return "Malha de Triangulos (Mesh)";
        case ObjectType::Triangle: return "Triangulo";
        case ObjectType::Box:      return "Bloco Ortogonal (Box)";
        default:                   return "Desconhecido";
    }
}

// Stub de Material para integracao limpa com a Pessoa 3
struct Material {
    Color  ka        = Color(0.2, 0.2, 0.2); // Coeficiente ambiente
    Color  kd        = Color(0.8, 0.8, 0.8); // Coeficiente difuso
    Color  ks        = Color(0.4, 0.4, 0.4); // Coeficiente especular
    double shininess = 32.0;                 // Expoente especular de Phong (n)
    std::string name = "Padrao";
    int    material_id = -1;                 // Identificador opcional do material

    Material() = default;
    Material(const Color& ambient, const Color& diffuse, const Color& specular, double shin,
             const std::string& mat_name = "Material", int mat_id = -1)
        : ka(ambient), kd(diffuse), ks(specular), shininess(shin), name(mat_name), material_id(mat_id) {}
};

using material = Material;

// ============================================================================
// Estrutura HitRecord: armazena todos os dados da intersecao mais proxima
// ============================================================================
class HitRecord {
public:
    Point3 p;                                      // Ponto 3D do impacto P(t) = O + t*d
    Vec3   normal;                                 // Normal unitaria na superficie
    double t            = 0.0;                     // Parametro de distancia t ao longo do raio
    double u            = 0.0;                     // Coordenada de textura u (Pessoa 3)
    double v            = 0.0;                     // Coordenada de textura v (Pessoa 3)
    bool   front_face   = true;                    // Indica se o raio atingiu a face externa

    // Metadados para a Funcao de Pick (Pessoa 1)
    int               object_id   = -1;            // ID unico do objeto na cena
    std::string       object_name = "Desconhecido";// Nome do objeto para exibicao no Pick
    ObjectType        object_type = ObjectType::Unknown;
    Color             base_color  = Color(0.8, 0.8, 0.8);
    std::shared_ptr<Material> mat = nullptr;       // Ponteiro para o material (Pessoa 3)
    int               material_id = -1;            // ID do material associado (Pessoa 3)
    const Hittable*   obj         = nullptr;       // Ponteiro para o objeto atingido

    // Garante que a normal aponte sempre contra o raio incidente
    void set_face_normal(const Ray& r, const Vec3& outward_normal) {
        front_face = dot(r.direction(), outward_normal) < 0.0;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

using hit_record = HitRecord;

// ============================================================================
// Classe Abstrata Base: Hittable
// ============================================================================
class Hittable {
protected:
    int         obj_id   = -1;
    std::string obj_name = "Objeto";
    Color       obj_color = Color(0.8, 0.8, 0.8);
    std::shared_ptr<Material> mat = nullptr;

    // Preenche os metadados comuns do HitRecord para Pick e sombreamento
    void fill_hit_metadata(HitRecord& rec, ObjectType obj_type, const Color& surface_col) const {
        rec.object_id   = obj_id;
        rec.object_name = obj_name;
        rec.object_type = obj_type;
        rec.base_color  = surface_col;
        rec.mat         = mat;
        rec.material_id = (mat != nullptr) ? mat->material_id : -1;
        rec.obj         = this;
    }

public:
    virtual ~Hittable() = default;

    // Metodo puramente virtual que toda primitiva (Pessoa 2) deve implementar
    virtual bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const = 0;

    virtual ObjectType type() const { return ObjectType::Unknown; }
    virtual std::string name() const { return obj_name; }
    virtual int id() const { return obj_id; }
    virtual std::shared_ptr<Material> get_material() const { return mat; }
    virtual void set_material(std::shared_ptr<Material> m) { mat = m; }
};

using hittable = Hittable;

// ============================================================================
// Lista de Objetos da Cena (HittableList)
// Percorre todos os objetos e retem apenas a intersecao valida de MENOR t > 0
// ============================================================================
class HittableList : public Hittable {
public:
    std::vector<std::shared_ptr<Hittable>> objects;

    HittableList() = default;
    explicit HittableList(std::shared_ptr<Hittable> object) { add(object); }

    void clear() { objects.clear(); }

    void add(std::shared_ptr<Hittable> object) {
        objects.push_back(object);
    }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        HitRecord temp_rec;
        bool hit_anything = false;
        double closest_so_far = ray_tmax;

        for (const auto& object : objects) {
            if (object->hit(r, ray_tmin, closest_so_far, temp_rec)) {
                hit_anything = true;
                closest_so_far = temp_rec.t;
                rec = temp_rec;
            }
        }
        return hit_anything;
    }
};

using hittable_list = HittableList;

// ============================================================================
// Utilitarios geometricos compartilhados entre primitivas (Pessoa 2)
// ============================================================================

// Constroi base ortonormal (tangent, bitangent) perpendicular ao vetor unitario n
inline void make_orthonormal_basis(const Vec3& n, Vec3& tangent, Vec3& bitangent) {
    Vec3 helper = (std::fabs(n.x()) > 0.9) ? Vec3(0.0, 1.0, 0.0) : Vec3(1.0, 0.0, 0.0);
    tangent   = unit_vector(cross(helper, n));
    bitangent = cross(n, tangent);
}

// Testa intersecao raio-disco finito (usado pelas tampas de Cilindro e Cone)
inline bool intersect_disk(const Ray& r, double ray_tmin, double ray_tmax,
                           const Point3& center, const Vec3& outward_normal,
                           double radius, double& t_hit, double& u_out, double& v_out) {
    double denom = dot(r.direction(), outward_normal);
    if (std::fabs(denom) < 1e-8) return false;

    double t = dot(center - r.origin(), outward_normal) / denom;
    if (t <= ray_tmin || t >= ray_tmax) return false;

    Vec3 offset = r.at(t) - center;
    if (offset.length_squared() > radius * radius) return false;

    Vec3 e1, e2;
    make_orthonormal_basis(outward_normal, e1, e2);
    t_hit = t;
    double inv_diam = (radius > 1e-12) ? (0.5 / radius) : 0.0;
    u_out = 0.5 + dot(offset, e1) * inv_diam;
    v_out = 0.5 + dot(offset, e2) * inv_diam;
    return true;
}

// ============================================================================
// AxisAlignedBox (Bloco ortogonal no 1o Octante)
// ============================================================================
class AxisAlignedBox : public Hittable {
public:
    Point3 box_min;
    Point3 box_max;

    AxisAlignedBox(int id, const std::string& name, const Point3& pmin, const Point3& pmax,
                   const Color& col, std::shared_ptr<Material> m = nullptr)
        : box_min(pmin), box_max(pmax) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Box; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        double tmin = ray_tmin;
        double tmax = ray_tmax;
        int hit_axis = -1;
        double hit_sign = 1.0;

        for (int a = 0; a < 3; a++) {
            double invD = 1.0 / r.direction()[a];
            double t0 = (box_min[a] - r.origin()[a]) * invD;
            double t1 = (box_max[a] - r.origin()[a]) * invD;
            double sign0 = -1.0;
            double sign1 =  1.0;

            if (invD < 0.0) {
                std::swap(t0, t1);
                std::swap(sign0, sign1);
            }

            if (t0 > tmin) {
                tmin = t0;
                hit_axis = a;
                hit_sign = sign0;
            }
            if (t1 < tmax) {
                tmax = t1;
            }
            if (tmax <= tmin) return false;
        }

        if (hit_axis == -1) return false;

        rec.t = tmin;
        rec.p = r.at(rec.t);

        Vec3 outward_normal(0.0, 0.0, 0.0);
        outward_normal[hit_axis] = hit_sign;
        rec.set_face_normal(r, outward_normal);

        // Destaca sutilmente as arestas do bloco para facilitar a visualizacao
        // das retas paralelas convergindo nos presets de 1, 2 e 3 pontos de fuga
        const double edge_eps = 0.08;
        int near_bounds = 0;
        if (std::fabs(rec.p.x() - box_min.x()) < edge_eps || std::fabs(rec.p.x() - box_max.x()) < edge_eps) near_bounds++;
        if (std::fabs(rec.p.y() - box_min.y()) < edge_eps || std::fabs(rec.p.y() - box_max.y()) < edge_eps) near_bounds++;
        if (std::fabs(rec.p.z() - box_min.z()) < edge_eps || std::fabs(rec.p.z() - box_max.z()) < edge_eps) near_bounds++;

        Color surface_col = (near_bounds >= 2) ? (obj_color * 0.35) : obj_color;
        fill_hit_metadata(rec, ObjectType::Box, surface_col);
        return true;
    }
};

#endif // HITTABLE_H
