#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::vec3 tangent;
};

struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;

    void upload(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
    void draw() const;
    void destroy();
};

GLuint loadShaderProgram(const char* vertPath, const char* fragPath);

// Proceduralne tekstury i mapy normalnych
GLuint createWoodAlbedoTex(int size = 256);
GLuint createWoodNormalTex(int size = 256);
GLuint createMarbleAlbedoTex(int size = 256, bool dark = false);
GLuint createMarbleNormalTex(int size = 256);

// Proceduralne modele 3D
Mesh createTileMesh(float size, float thickness);
Mesh createFrameMesh(float boardSpan, float borderWidth, float thickness);
Mesh createPawnMesh();
Mesh createRookMesh();
Mesh createKnightMesh();
Mesh createBishopMesh();
Mesh createQueenMesh();
Mesh createKingMesh();
