# Trabalho Final — Computação Gráfica I (CK0245)

### Equipe

| Matrícula | Nome |
| :---: | :--- |
| **540876** | TOBIAS NOBREGA DE FREITAS |
| **570413** | VICTOR DE OLIVEIRA BEZERRA |
| **537205** | WERBSTER MARQUES TEIXEIRA |

---

## Principais Funcionalidades

- **Motor de Ray Casting na CPU (OpenMP):**
  - Resolução padrão de `600x600` pixels (com suporte a redimensionamento mantendo o mínimo de `500x500` pixels).
  - Varredura de linhas paralelizada com `#pragma omp parallel for` e compilação otimizada com `-O3 -fopenmp`.
- **Cenário no Primeiro Octante ($x > 0, y > 0, z > 0$):**
  - Todos os objetos e vértices do cenário estão posicionados estritamente em coordenadas positivas.
- **Câmera Virtual Configurável (`Eye`, `At`, `Up`, `d`, `xmin`, `xmax`, `ymin`, `ymax`):**
  - Cálculo automático da base ortonormal dextrogira $(\vec{u}, \vec{v}, \vec{w})$.
  - **Três modos de projeção:**
    - **Perspectiva**
    - **Ortográfica**
    - **Oblíqua** (com alternância entre **Cabinet** $L = 0.5$ e **Cavaleira** $L = 1.0$)
  - **Presets para 1, 2 e 3 Pontos de Fuga** focados no centro do cenário no 1º octante.
  - **Zoom In e Zoom Out** (tanto pelo redimensionamento da janela de visualização quanto pela variação da distância focal $d$).
- **Interatividade e Função de Pick:**
  - Clique com o botão esquerdo do mouse sobre qualquer pixel da tela dispara um raio único, identifica o objeto mais próximo ($t > 0$), exibe seus dados no terminal (Nome, ID, Tipo, Distância $t$, Ponto 3D $P(t)$ e Vetor Normal) e destaca visualmente o objeto selecionado.
  - **Menu Pop-up interativo do FreeGLUT** acessível pelo botão direito do mouse.

---

## Estrutura do Projeto

```
Trabalho_CG/
├── Makefile                 # Script de compilação (MinGW-w64 / g++ + FreeGLUT + OpenMP)
├── README.md                # Documentação geral do projeto
├── main.cpp                 # Inicialização do cenário no 1º octante, câmera e loop GLUT
└── src/
    ├── app/                 # Janela GLUT, frame buffer RGB, loop OpenMP, Pick, teclado e menus
    ├── camera/              # Câmera virtual, base ortonormal (u, v, w), projeções e presets
    ├── ray/                 # Classe Ray: P(t) = O + t * d
    ├── vectors/             # Classe Vec3 / Point3 / Color e operações vetoriais
    ├── objects/             # Interface Hittable, HitRecord, HittableList e primitivas geométricas
    ├── malha/               # Malhas de triângulos e objetos compostos
    ├── transform/           # Matrizes 4x4 de transformação geométrica
    ├── colors/              # Modelo de iluminação de Phong e fontes de luz
    ├── material/            # Propriedades de materiais (Ka, Kd, Ks, shininess)
    ├── texture/             # Carregamento e mapeamento de texturas
    └── cenario/             # Composição e montagem do cenário temático
```

---

## Pré-requisitos e Compilação

### Ambiente Recomendado (Windows / MSYS2 MinGW-w64)
- Compilador `g++` com suporte a C++17 e OpenMP (`mingw-w64-x86_64-gcc`)
- Biblioteca FreeGLUT (`mingw-w64-x86_64-freeglut`)
- Utilitário `mingw32-make` ou `make`

### Compilar e Executar via Makefile

No terminal, dentro da pasta raiz do projeto:

```bash
mingw32-make
./app.exe
```

Ou para compilar e executar em um único comando:

```bash
mingw32-make run
```

Para limpar o executável gerado:

```bash
mingw32-make clean
```

---

## Controles de Teclado e Mouse

| Comando | Descrição |
| :---: | :--- |
| **Botão Esquerdo do Mouse** | **Função de Pick:** identifica o objeto clicado no terminal e o destaca na tela |
| **Botão Direito do Mouse** | Abre o **Menu Pop-up** (Projeções, Pontos de Fuga, Zoom e Reset) |
| `P` | Alterna para Projeção **Perspectiva** |
| `O` | Alterna para Projeção **Ortográfica** |
| `B` | Alterna para Projeção **Oblíqua** |
| `C` | Alterna a Projeção Oblíqua entre **Cabinet ($L=0.5$)** e **Cavaleira ($L=1.0$)** |
| `1` | Preset de **1 Ponto de Fuga** (câmera frontal paralela ao plano $XY$) |
| `2` | Preset de **2 Pontos de Fuga** (câmera na mesma altura $Y$, diagonal em $XZ$) |
| `3` | Preset de **3 Pontos de Fuga** (câmera na diagonal em $XZ$ e inclinada em $Y$) |
| `+` / `-` | **Zoom In / Zoom Out** (altera os limites da janela $x_{\min}, x_{\max}, y_{\min}, y_{\max}$) |
| `]` / `[` | Aumenta / Diminui a **distância focal ($d$)** |
| `W` `A` `S` `D` | Move a câmera horizontalmente pelo 1º octante |
| `Q` / `E` | Move a câmera verticalmente (eixo $Y$) |
| **Setas ($\leftarrow, \rightarrow, \uparrow, \downarrow$)** | Orbita a câmera ao redor do ponto de visada `At` e ajusta a elevação |
| `R` | Reseta a câmera para a posição inicial e limpa a seleção do Pick |
| `H` | Exibe o resumo de atalhos no terminal |
| `ESC` ou `X` | Encerra a aplicação |
