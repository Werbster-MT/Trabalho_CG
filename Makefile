# ============================================================================
# Makefile - Motor de Ray Casting em C++ (Computacao Grafica I)
# Configurado para Windows / MinGW-w64 com FreeGLUT e OpenMP (-O3 -fopenmp)
# ============================================================================

CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O3 -fopenmp

# Arquivos-fonte do projeto:
# Inclui main.cpp, o modulo da Pessoa 1 (src/app, src/camera, src/ray, src/vectors)
# e ja deixa preparado o wildcard para os modulos da Pessoa 2 e da Pessoa 3.
SRC = main.cpp \
      src/app/glut.cpp \
      $(wildcard src/ray/*.cpp) \
      $(wildcard src/vectors/*.cpp) \
      $(wildcard src/camera/*.cpp) \
      $(wildcard src/objects/*.cpp) \
      $(wildcard src/malha/*.cpp) \
      $(wildcard src/transform/*.cpp) \
      $(wildcard src/colors/*.cpp) \
      $(wildcard src/material/*.cpp) \
      $(wildcard src/texture/*.cpp) \
      $(wildcard src/cenario/*.cpp)

LIBS   = -lfreeglut -lopengl32 -lglu32 -fopenmp
TARGET = app.exe

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET) $(LIBS)

run: $(TARGET)
	./$(TARGET)

.PHONY: all run clean

clean:
	del /F /Q $(TARGET) 2>nul || rm -f $(TARGET)
