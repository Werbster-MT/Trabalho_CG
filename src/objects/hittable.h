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
// + Mocks iniciais de Sphere, Plane e Box no 1o Octante (para testes imediatos)
//
// Pontos de integracao:
// - Pessoa 2: Herdara de `Hittable` para implementar `Sphere`, `Plane`,
//   `Cilindro`, `Cone`, `Triangulo`, `MeshObject` e `Transform`.
// - Pessoa 3: Utilizara `HitRecord` (ponto, normal, u, v, material) para
//   calcular o Modelo de Phong (Ambiente + Difusa + Especular) e Shadow Rays.
// ============================================================================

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

    Material() = default;
    Material(const Color& ambient, const Color& diffuse, const Color& specular, double shin, const std::string& mat_name = "Material")
        : ka(ambient), kd(diffuse), ks(specular), shininess(shin), name(mat_name) {}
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
// MOCK 1: Sphere (Esfera no 1o Octante para teste imediato da Camera e do Pick)
// Equacao implicita: (P - C) . (P - C) = R^2
// Substituindo P(t) = O + t*d:
//   (d.d)*t^2 + 2*(d.(O-C))*t + ((O-C).(O-C) - R^2) = 0
// ============================================================================
class Sphere : public Hittable {
public:
    Point3 center;
    double radius;

    Sphere(int id, const std::string& name, const Point3& c, double r, const Color& col, std::shared_ptr<Material> m = nullptr)
        : center(c), radius(r) {
        obj_id    = id;
        obj_name  = name;
        obj_color = col;
        mat       = m;
    }

    ObjectType type() const override { return ObjectType::Sphere; }

    bool hit(const Ray& r, double ray_tmin, double ray_tmax, HitRecord& rec) const override {
        Vec3 oc = r.origin() - center;
        double a = r.direction().length_squared();
        double half_b = dot(oc, r.direction());
        double c = oc.length_squared() - radius * radius;

        double discriminant = half_b * half_b - a * c;
        if (discriminant < 0.0) return false;

        double sqrtd = std::sqrt(discriminant);

        // Testa primeiro a menor raiz positiva (intersecao mais proxima da camera)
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

        rec.object_id   = obj_id;
        rec.object_name = obj_name;
        rec.object_type = ObjectType::Sphere;
        rec.base_color  = obj_color;
        rec.mat         = mat;
        rec.obj         = this;
        return true;
    }
};

// ============================================================================
// MOCK 2: Plane (Plano limitado ao 1o Octante com malha quadriculada opcional)
// Equacao do plano: (P - P0) . n = 0
// Substituindo P(t) = O + t*d:
//   t = ((P0 - O) . n) / (d . n)
// Limitado a [min_x, max_x] x [min_z, max_z] com coordenadas estritamente > 0
// para respeitar rigorosamente a Regra do Primeiro Octante!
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
        if (std::fabs(denom) < 1e-6) return false; // Raio paralelo ao plano

        double t = dot(point - r.origin(), normal_vec) / denom;
        if (t <= ray_tmin || t >= ray_tmax) return false;

        Point3 p = r.at(t);

        // Recorte estrito no 1o octante (x > 0, y > 0, z > 0)
        if (p.x() < min_x || p.x() > max_x || p.z() < min_z || p.z() > max_z || p.y() <= 0.0) {
            return false;
        }

        rec.t = t;
        rec.p = p;
        rec.set_face_normal(r, normal_vec);

        // Padrao xadrez (checkerboard) no chao do 1o octante:
        // Ajuda a visualizar imediatamente as linhas paralelas a X e Z
        // convergindo para 1, 2 ou 3 pontos de fuga!
        Color surface_col = obj_color;
        if (checkerboard) {
            int ix = static_cast<int>(std::floor(p.x()));
            int iz = static_cast<int>(std::floor(p.z()));
            bool is_even = ((ix + iz) % 2 == 0);
            surface_col = is_even ? obj_color : (obj_color * 0.55);
        }

        rec.object_id   = obj_id;
        rec.object_name = obj_name;
        rec.object_type = ObjectType::Plane;
        rec.base_color  = surface_col;
        rec.mat         = mat;
        rec.obj         = this;
        return true;
    }
};

// ============================================================================
// MOCK 3: AxisAlignedBox (Bloco ortogonal no 1o Octante)
// Ideal para demonstrar 1, 2 e 3 Pontos de Fuga ao professor, pois possui
// 3 conjuntos de arestas mutuamente ortogonais (paralelas aos eixos X, Y e Z).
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

        rec.base_color  = (near_bounds >= 2) ? (obj_color * 0.35) : obj_color;
        rec.object_id   = obj_id;
        rec.object_name = obj_name;
        rec.object_type = ObjectType::Box;
        rec.mat         = mat;
        rec.obj         = this;
        return true;
    }
};

#endif // HITTABLE_H
