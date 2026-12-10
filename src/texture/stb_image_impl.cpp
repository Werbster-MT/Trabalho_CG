// ============================================================================
// Modulo: src/texture/stb_image_impl.cpp (Pessoa 3)
// Descricao:
//   Unidade de traducao dedicada para instanciar a implementacao da biblioteca
//   single-header `stb_image.h` uma unica vez no executavel, evitando erros de
//   simbolos duplicados no linker e suprimindo avisos internos da biblioteca
//   sob as flags estritas `-Wall -Wextra`.
// ============================================================================

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
