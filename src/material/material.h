#ifndef MATERIAL_H
#define MATERIAL_H

#include "../vectors/vec.h"
#include "../texture/texture.h"
#include <memory>
#include <string>
#include <utility>

// ============================================================================
// Modulo: src/material/material.h (Pessoa 3)
// Descricao:
//   Define a estrutura de Material para o Modelo de Reflexao Local de Phong
//   e uma biblioteca de materiais distintos fisicamente coerentes:
//   - Ka (Color)       : Coeficiente de reflexao ambiente  [0, 1]^3
//   - Kd (Color)       : Coeficiente de reflexao difusa    [0, 1]^3
//   - Ks (Color)       : Coeficiente de reflexao especular [0, 1]^3
//   - shininess (m/n)  : Expoente de concentracao especular de Phong
//                        (valores baixos 4..12 = fosco; altos 80..140 = polido)
//   - texture          : Textura opcional (ex: ImageTexture via stb_image) que
//                        modula o albedo ambiente e difuso nas coordenadas (u,v)
// ============================================================================

struct Material {
    Color  ka          = Color(0.20, 0.20, 0.20); // Coeficiente ambiente (Ka)
    Color  kd          = Color(0.80, 0.80, 0.80); // Coeficiente difuso   (Kd)
    Color  ks          = Color(0.40, 0.40, 0.40); // Coeficiente especular(Ks)
    double shininess   = 32.0;                    // Expoente especular   (m)
    std::string name   = "Padrao";
    int    material_id = -1;
    std::shared_ptr<Texture> texture = nullptr;

    Material() = default;

    Material(const Color& ambient,
             const Color& diffuse,
             const Color& specular,
             double shin,
             const std::string& mat_name = "Material",
             int mat_id = -1,
             std::shared_ptr<Texture> tex = nullptr)
        : ka(ambient),
          kd(diffuse),
          ks(specular),
          shininess(shin),
          name(mat_name),
          material_id(mat_id),
          texture(std::move(tex)) {}

    bool has_texture() const {
        return texture != nullptr;
    }

    // Retorna Ka efetivo (modulado pela textura em (u, v) quando ativa)
    Color effective_ka(double u, double v, const Point3& p, bool enable_textures = true) const {
        if (enable_textures && texture != nullptr) {
            return ka * texture->value(u, v, p);
        }
        return ka;
    }

    // Retorna Kd efetivo (modulado pela textura em (u, v) quando ativa)
    Color effective_kd(double u, double v, const Point3& p, bool enable_textures = true) const {
        if (enable_textures && texture != nullptr) {
            return kd * texture->value(u, v, p);
        }
        return kd;
    }
};

using material = Material;

// ============================================================================
// Biblioteca de Materiais Distintos para o Cenario Tematico (Pessoa 3)
// Contem muito mais que o minimo obrigatorio de 4 materiais (metais polidos,
// gemas vitreas, marmores acetinados, madeira entalhada e rocha fosca).
// ============================================================================
namespace Materials {

    // 1. Ouro Polido: reflexo especular colorido dourado e expoente alto (m = 128)
    inline std::shared_ptr<Material> ouro_polido(int id = 1) {
        return std::make_shared<Material>(
            Color(0.26, 0.20, 0.07),
            Color(0.78, 0.62, 0.22),
            Color(0.96, 0.86, 0.52),
            128.0,
            "Ouro Astral Polido",
            id
        );
    }

    // 2. Obsidiana Espelhada: albedo difuso escuro com brilho especular intenso (m = 110)
    inline std::shared_ptr<Material> obsidiana_polida(int id = 2) {
        return std::make_shared<Material>(
            Color(0.07, 0.07, 0.10),
            Color(0.15, 0.16, 0.22),
            Color(0.86, 0.88, 0.96),
            110.0,
            "Obsidiana Negra Polida",
            id
        );
    }

    // 3. Jade / Esmeralda Acetinada: brilho mineral intermediario-alto (m = 64)
    inline std::shared_ptr<Material> jade_esmeralda(int id = 3) {
        return std::make_shared<Material>(
            Color(0.09, 0.23, 0.15),
            Color(0.18, 0.64, 0.42),
            Color(0.58, 0.78, 0.66),
            64.0,
            "Jade Esmeralda Polida",
            id
        );
    }

    // 4. Rubi Vitreo: ceramica/cristal vermelho esmaltado de alto brilho (m = 96)
    inline std::shared_ptr<Material> rubi_vitreo(int id = 4) {
        return std::make_shared<Material>(
            Color(0.22, 0.04, 0.06),
            Color(0.80, 0.15, 0.18),
            Color(0.90, 0.76, 0.78),
            96.0,
            "Rubi Vitreo Esmaltado",
            id
        );
    }

    // 5. Marmore Classico (com ou sem textura stb_image): brilho acetinado (m = 42)
    inline std::shared_ptr<Material> marmore_classico(
        int id = 5,
        std::shared_ptr<Texture> tex = nullptr,
        const std::string& custom_name = "Marmore Classico Acetinado"
    ) {
        // Quando texturizado, Ka e Kd usam base neutra clara para preservar as cores da textura
        if (tex != nullptr) {
            return std::make_shared<Material>(
                Color(0.32, 0.32, 0.32),
                Color(0.90, 0.90, 0.90),
                Color(0.38, 0.38, 0.40),
                42.0,
                custom_name,
                id,
                std::move(tex)
            );
        }
        return std::make_shared<Material>(
            Color(0.26, 0.25, 0.24),
            Color(0.88, 0.86, 0.82),
            Color(0.40, 0.40, 0.42),
            42.0,
            custom_name,
            id
        );
    }

    // 6. Bronze / Cobre Antigo: liga metalica escovada quente (m = 52)
    inline std::shared_ptr<Material> bronze_antigo(int id = 6) {
        return std::make_shared<Material>(
            Color(0.22, 0.13, 0.06),
            Color(0.72, 0.44, 0.19),
            Color(0.70, 0.54, 0.34),
            52.0,
            "Bronze Antigo Escovado",
            id
        );
    }

    // 7. Pedra Arenito Fosca (Lambertiana): baixissimo Ks e expoente pequeno (m = 8)
    inline std::shared_ptr<Material> pedra_arenito_fosca(
        int id = 7,
        std::shared_ptr<Texture> tex = nullptr,
        const std::string& custom_name = "Pedra Arenito Fosca"
    ) {
        if (tex != nullptr) {
            return std::make_shared<Material>(
                Color(0.32, 0.31, 0.30),
                Color(0.90, 0.89, 0.86),
                Color(0.07, 0.07, 0.07),
                8.0,
                custom_name,
                id,
                std::move(tex)
            );
        }
        return std::make_shared<Material>(
            Color(0.26, 0.23, 0.19),
            Color(0.82, 0.75, 0.62),
            Color(0.07, 0.07, 0.07),
            8.0,
            custom_name,
            id
        );
    }

    // 8. Prata / Perola Astral: metal claro altamente reflexivo (m = 140)
    inline std::shared_ptr<Material> prata_astral(int id = 8) {
        return std::make_shared<Material>(
            Color(0.24, 0.25, 0.28),
            Color(0.76, 0.79, 0.86),
            Color(0.95, 0.96, 1.00),
            140.0,
            "Prata Lunar Espelhada",
            id
        );
    }

    // 9. Turquesa / Safira Imperial: cristal ciano-azulado polido (m = 84)
    inline std::shared_ptr<Material> turquesa_imperial(int id = 9) {
        return std::make_shared<Material>(
            Color(0.06, 0.22, 0.26),
            Color(0.16, 0.68, 0.78),
            Color(0.72, 0.90, 0.95),
            84.0,
            "Turquesa Imperial Polida",
            id
        );
    }

    // 10. Madeira Nobre Entalhada (com suporte a textura stb_image)
    inline std::shared_ptr<Material> madeira_entalhada(
        int id = 10,
        std::shared_ptr<Texture> tex = nullptr
    ) {
        if (tex != nullptr) {
            return std::make_shared<Material>(
                Color(0.30, 0.28, 0.26),
                Color(0.92, 0.90, 0.88),
                Color(0.32, 0.28, 0.22),
                28.0,
                "Madeira Nobre Entalhada (Texturizada)",
                id,
                std::move(tex)
            );
        }
        return std::make_shared<Material>(
            Color(0.20, 0.12, 0.07),
            Color(0.56, 0.34, 0.19),
            Color(0.28, 0.24, 0.18),
            28.0,
            "Madeira Nobre Entalhada",
            id
        );
    }

    // 11. Globo Lapis-Lazuli Celeste (com textura equiretangular stb_image)
    inline std::shared_ptr<Material> globo_celeste(
        int id = 11,
        std::shared_ptr<Texture> tex = nullptr
    ) {
        return std::make_shared<Material>(
            Color(0.34, 0.34, 0.36),
            Color(0.94, 0.94, 0.96),
            Color(0.72, 0.76, 0.86),
            88.0,
            "Lapis-Lazuli do Globo Celeste (Texturizado)",
            id,
            std::move(tex)
        );
    }

} // namespace Materials

#endif // MATERIAL_H
