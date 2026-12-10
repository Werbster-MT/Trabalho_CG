#ifndef TEXTURE_H
#define TEXTURE_H

#include "../vectors/vec.h"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

// ============================================================================
// Modulo: src/texture/texture.h (Pessoa 3)
// Descricao:
//   Sistema de Mapeamento de Texturas 2D (u, v) para o Motor de Ray Casting:
//   - Texture           : Interface abstrata base `value(u, v, p)`
//   - SolidColorTexture : Textura constante de cor unica
//   - CheckerTexture    : Textura procedural xadrez em espaco UV
//   - ImageTexture      : Carregamento real de imagens (PNG, JPG, BMP, TGA)
//                         via `stb_image`, com repeticao (tiling UV), inversao
//                         do eixo V de imagem e filtragem bilinear suave.
//
//   EXPLICACAO PARA ARGUICAO (Mapeamento UV + stb_image):
//   1. Cada primitiva/malha da Pessoa 2 preenche `rec.u` e `rec.v` em [0, 1]
//      (ex: coordenadas esfericas (theta, phi) na Esfera, cilindricas no
//      Cilindro/Cone, planares no Plano e baricentricas nos Triangulos).
//   2. Aplicamos fator de repeticao (tiling) `u' = frac(u * repeat_u)` e
//      `v' = frac(v * repeat_v)` para permitir ladrilhamento sem distorcao.
//   3. Como nas imagens carregadas pelo `stbi_load` a linha 0 fica no TOPO e
//      no espaco UV `v = 0` fica na BASE, invertemos `v_img = 1.0 - v'`.
//   4. Convertemos `(u', v_img)` para coordenadas continuas de texel
//      `(fx, fy)` em `[0, width-1] x [0, height-1]` e interpolamos os 4 texels
//      vizinhos (filtragem bilinear), normalizando os canais RGB de [0..255]
//      para [0.0..1.0].
// ============================================================================

class Texture {
public:
    virtual ~Texture() = default;

    // Retorna a cor da textura nas coordenadas (u, v) e ponto 3D p
    virtual Color value(double u, double v, const Point3& p) const = 0;
};

// ----------------------------------------------------------------------------
// Textura de Cor Solida Constante
// ----------------------------------------------------------------------------
class SolidColorTexture : public Texture {
public:
    Color albedo;

    SolidColorTexture() : albedo(0.8, 0.8, 0.8) {}
    explicit SolidColorTexture(const Color& c) : albedo(c) {}
    SolidColorTexture(double r, double g, double b) : albedo(r, g, b) {}

    Color value(double, double, const Point3&) const override {
        return albedo;
    }
};

// ----------------------------------------------------------------------------
// Textura Procedural Xadrez em Coordenadas UV
// ----------------------------------------------------------------------------
class CheckerTexture : public Texture {
public:
    std::shared_ptr<Texture> even;
    std::shared_ptr<Texture> odd;
    double scale_u;
    double scale_v;

    CheckerTexture(const Color& c1, const Color& c2, double su = 8.0, double sv = 8.0)
        : even(std::make_shared<SolidColorTexture>(c1)),
          odd(std::make_shared<SolidColorTexture>(c2)),
          scale_u(su),
          scale_v(sv) {}

    Color value(double u, double v, const Point3& p) const override {
        int iu = static_cast<int>(std::floor(u * scale_u));
        int iv = static_cast<int>(std::floor(v * scale_v));
        bool is_even = ((iu + iv) % 2 == 0);
        return is_even ? even->value(u, v, p) : odd->value(u, v, p);
    }
};

// ----------------------------------------------------------------------------
// ImageTexture: Textura carregada de arquivo de imagem via `stb_image`
// ----------------------------------------------------------------------------
class ImageTexture : public Texture {
private:
    unsigned char* data        = nullptr;
    int            width       = 0;
    int            height      = 0;
    int            bytes_per_pixel = 3;
    double         repeat_u    = 1.0;
    double         repeat_v    = 1.0;
    bool           bilinear    = true;
    Color          fallback_c1 = Color(0.78, 0.74, 0.68);
    Color          fallback_c2 = Color(0.48, 0.45, 0.42);
    std::string    loaded_path;

    static double wrap_coord(double coord) {
        double wrapped = coord - std::floor(coord);
        if (wrapped < 0.0) wrapped += 1.0;
        return clamp_val(wrapped, 0.0, 0.999999);
    }

    Color texel_at(int x, int y) const {
        int cx = (x % width + width) % width;
        int cy = (y % height + height) % height;
        const unsigned char* pixel = data + (cy * width + cx) * bytes_per_pixel;
        constexpr double color_scale = 1.0 / 255.0;
        return Color(
            pixel[0] * color_scale,
            pixel[1] * color_scale,
            pixel[2] * color_scale
        );
    }

public:
    // Desabilita copia rasa para proteger o ponteiro `data` gerenciado por RAII
    ImageTexture(const ImageTexture&) = delete;
    ImageTexture& operator=(const ImageTexture&) = delete;

    ImageTexture(const std::string& filename,
                 double tile_u = 1.0,
                 double tile_v = 1.0,
                 const Color& fb1 = Color(0.78, 0.74, 0.68),
                 const Color& fb2 = Color(0.48, 0.45, 0.42),
                 bool use_bilinear = true)
        : repeat_u(tile_u > 1e-6 ? tile_u : 1.0),
          repeat_v(tile_v > 1e-6 ? tile_v : 1.0),
          bilinear(use_bilinear),
          fallback_c1(fb1),
          fallback_c2(fb2) {
        load_from_candidates(filename);
    }

    ~ImageTexture() override {
        if (data != nullptr) {
            stbi_image_free(data);
            data = nullptr;
        }
    }

    bool is_loaded() const {
        return data != nullptr && width > 0 && height > 0;
    }

    int get_width() const { return width; }
    int get_height() const { return height; }
    const std::string& path() const { return loaded_path; }

    Color value(double u, double v, const Point3&) const override {
        double uu = wrap_coord(u * repeat_u);
        double vv = wrap_coord(v * repeat_v);

        // Fallback seguro caso o arquivo externo nao seja encontrado
        if (!is_loaded()) {
            int iu = static_cast<int>(std::floor(uu * 8.0));
            int iv = static_cast<int>(std::floor(vv * 8.0));
            return ((iu + iv) % 2 == 0) ? fallback_c1 : fallback_c2;
        }

        // Inverte V para alinhar coordenadas UV [base->topo] com stbi [topo->base]
        double v_img = 1.0 - vv;

        if (!bilinear || width < 2 || height < 2) {
            int i = static_cast<int>(uu * width);
            int j = static_cast<int>(v_img * height);
            i = std::min(std::max(i, 0), width - 1);
            j = std::min(std::max(j, 0), height - 1);
            return texel_at(i, j);
        }

        // Filtragem bilinear para transicoes suaves em close-up e zoom
        double fx = uu * width - 0.5;
        double fy = v_img * height - 0.5;

        int x0 = static_cast<int>(std::floor(fx));
        int y0 = static_cast<int>(std::floor(fy));
        double tx = fx - x0;
        double ty = fy - y0;

        Color c00 = texel_at(x0,     y0);
        Color c10 = texel_at(x0 + 1, y0);
        Color c01 = texel_at(x0,     y0 + 1);
        Color c11 = texel_at(x0 + 1, y0 + 1);

        Color top    = (1.0 - tx) * c00 + tx * c10;
        Color bottom = (1.0 - tx) * c01 + tx * c11;
        return (1.0 - ty) * top + ty * bottom;
    }

private:
    void load_from_candidates(const std::string& filename) {
        // Extrai apenas o nome do arquivo caso venha com diretorio
        std::string basename = filename;
        std::size_t slash_pos = filename.find_last_of("/\\");
        if (slash_pos != std::string::npos) {
            basename = filename.substr(slash_pos + 1);
        }

        std::vector<std::string> candidates = {
            filename,
            "assets/textures/" + basename,
            "../" + filename,
            "../assets/textures/" + basename,
            "src/texture/" + basename
        };

        int channels_in_file = 0;
        for (const auto& candidate : candidates) {
            data = stbi_load(candidate.c_str(), &width, &height, &channels_in_file, bytes_per_pixel);
            if (data != nullptr) {
                loaded_path = candidate;
                std::cout << "  [Textura stb_image] Carregada: \"" << loaded_path
                          << "\" (" << width << "x" << height << " px, "
                          << channels_in_file << " canais)\n";
                return;
            }
        }

        std::cerr << "  [Aviso Textura] Nao foi possivel carregar \"" << filename
                  << "\" via stb_image (" << (stbi_failure_reason() ? stbi_failure_reason() : "arquivo ausente")
                  << "). Usando padrao procedural de contingencia.\n";
    }
};

#endif // TEXTURE_H
