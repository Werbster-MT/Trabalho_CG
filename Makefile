# ============================================================================
# Makefile - Motor de Ray Casting em C++ (Computacao Grafica I)
# Compilacao multiplataforma (Linux e Windows / MinGW-w64) com FreeGLUT e OpenMP
# ============================================================================

CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O3 -fopenmp

# Arquivos-fonte e cabecalhos do projeto:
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

HEADERS = $(wildcard src/*/*.h)

ifeq ($(OS),Windows_NT)
    LIBS      = -lfreeglut -lopengl32 -lglu32 -fopenmp
    TARGET    = app.exe
    CLEAN_CMD = del /F /Q $(TARGET) 2>nul || rm -f $(TARGET)
else
    UNAME_S := $(shell uname -s)
    ifeq ($(UNAME_S),Linux)
        LIBS = -lglut -lGL -lGLU -fopenmp
    else
        LIBS = -lglut -lGL -lGLU -fopenmp
    endif
    TARGET    = app
    CLEAN_CMD = rm -f $(TARGET)
endif

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET) $(LIBS)

run: $(TARGET)
	./$(TARGET)

.PHONY: all run clean

clean:
	$(CLEAN_CMD)
