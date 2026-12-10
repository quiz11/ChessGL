#include "Graphics.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
    constexpr float PI = 3.14159265358979323846f;

    std::string readTextFile(const char* path) {
        std::ifstream f(path);
        if (!f.is_open()) {
            std::cerr << "[Shader] Nie mozna otworzyc: " << path << "\n";
            return "";
        }
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    GLuint compileShader(GLenum type, const std::string& src, const char* label) {
        GLuint s = glCreateShader(type);
        const char* cstr = src.c_str();
        glShaderSource(s, 1, &cstr, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[Shader] Blad w " << label << ":\n" << log << "\n";
            glDeleteShader(s);
            return 0;
        }
        return s;
    }

    uint8_t toByte(float v) {
        return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f);
    }

    GLuint uploadRGBA(int size, const std::vector<uint8_t>& rgba) {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
        return id;
    }

    float woodPattern(float u, float v) {
        float wave = std::sin((u * 14.0f + std::sin(v * 6.283f) * 0.4f) * PI);
        float fine = std::sin(u * 48.0f + v * 12.0f) * 0.15f;
        return 0.5f + 0.35f * wave + fine;
    }

    float marblePattern(float u, float v) {
        float veins = std::abs(std::sin((u * 4.0f + v * 3.0f + 0.35f * std::sin(u * 11.0f + v * 7.0f)) * PI));
        float edge = std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v));
        float bevel = std::clamp(edge / 0.05f, 0.0f, 1.0f);
        return 0.35f * veins + 0.65f * bevel;
    }

    GLuint normalMapFromHeight(int size, float (*heightFn)(float, float), float strength) {
        std::vector<float> h(size * size);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                h[y * size + x] = heightFn(static_cast<float>(x) / size, static_cast<float>(y) / size);

        std::vector<uint8_t> rgba(size * size * 4);
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                int xm = std::max(0, x - 1), xp = std::min(size - 1, x + 1);
                int ym = std::max(0, y - 1), yp = std::min(size - 1, y + 1);
                float dx = (h[y * size + xp] - h[y * size + xm]) * strength;
                float dy = (h[yp * size + x] - h[ym * size + x]) * strength;
                glm::vec3 n = glm::normalize(glm::vec3(-dx, -dy, 1.0f));
                int idx = (y * size + x) * 4;
                rgba[idx + 0] = toByte(n.x * 0.5f + 0.5f);
                rgba[idx + 1] = toByte(n.y * 0.5f + 0.5f);
                rgba[idx + 2] = toByte(n.z * 0.5f + 0.5f);
                rgba[idx + 3] = 255;
            }
        }
        return uploadRGBA(size, rgba);
    }

    void computeTangents(std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices) {
        for (auto& v : vertices) v.tangent = glm::vec3(0.0f);
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            Vertex& v0 = vertices[indices[i]];
            Vertex& v1 = vertices[indices[i + 1]];
            Vertex& v2 = vertices[indices[i + 2]];
            glm::vec3 e1 = v1.pos - v0.pos;
            glm::vec3 e2 = v2.pos - v0.pos;
            float du1 = v1.uv.x - v0.uv.x, dv1 = v1.uv.y - v0.uv.y;
            float du2 = v2.uv.x - v0.uv.x, dv2 = v2.uv.y - v0.uv.y;
            float det = du1 * dv2 - du2 * dv1;
            glm::vec3 t = (std::abs(det) > 1e-6f) ? (dv2 * e1 - dv1 * e2) / det : glm::vec3(1, 0, 0);
            v0.tangent += t; v1.tangent += t; v2.tangent += t;
        }
        for (auto& v : vertices) {
            if (glm::length(v.tangent) > 1e-6f) v.tangent = glm::normalize(v.tangent);
            else v.tangent = glm::normalize(glm::cross(std::abs(v.normal.y) < 0.99f ? glm::vec3(0,1,0) : glm::vec3(1,0,0), v.normal));
        }
    }

    struct ProfilePt { float r, y; };

    void addLathe(const std::vector<ProfilePt>& pts, int slices, std::vector<Vertex>& v, std::vector<unsigned int>& idx) {
        std::vector<glm::vec2> pNrm(pts.size(), glm::vec2(1, 0));
        for (size_t i = 0; i < pts.size(); ++i) {
            glm::vec2 t = (i == 0)
                ? glm::vec2(pts[1].r - pts[0].r, pts[1].y - pts[0].y)
                : (i + 1 == pts.size()
                    ? glm::vec2(pts[i].r - pts[i - 1].r, pts[i].y - pts[i - 1].y)
                    : glm::vec2(pts[i + 1].r - pts[i - 1].r, pts[i + 1].y - pts[i - 1].y));
            if (glm::length(t) < 1e-6f) t = glm::vec2(0, 1);
            t = glm::normalize(t);
            pNrm[i] = glm::vec2(t.y, -t.x);
        }

        unsigned int base = static_cast<unsigned int>(v.size());
        float maxY = pts.back().y > 0.0f ? pts.back().y : 1.0f;
        for (size_t i = 0; i < pts.size(); ++i) {
            for (int s = 0; s <= slices; ++s) {
                float u = static_cast<float>(s) / slices;
                float a = u * 2.0f * PI;
                float ca = std::cos(a), sa = std::sin(a);
                glm::vec3 pos(pts[i].r * ca, pts[i].y, pts[i].r * sa);
                glm::vec3 nrm = (pts[i].r < 1e-5f)
                    ? glm::vec3(0.0f, pNrm[i].y >= 0 ? 1.0f : -1.0f, 0.0f)
                    : glm::normalize(glm::vec3(pNrm[i].x * ca, pNrm[i].y, pNrm[i].x * sa));
                v.push_back({pos, nrm, {u, pts[i].y / maxY}, {-sa, 0.0f, ca}});
            }
        }
        int stride = slices + 1;
        for (size_t i = 0; i + 1 < pts.size(); ++i) {
            for (int s = 0; s < slices; ++s) {
                unsigned int a = base + static_cast<unsigned int>(i * stride + s);
                unsigned int b = a + 1, c = a + stride, d = c + 1;
                idx.push_back(a); idx.push_back(d); idx.push_back(b);
                idx.push_back(a); idx.push_back(c); idx.push_back(d);
            }
        }
    }

    void addBox(glm::vec3 halfExt, glm::vec3 offset, std::vector<Vertex>& v, std::vector<unsigned int>& idx, float rotY = 0.0f) {
        const glm::vec3 dirs[6][3] = {
            {{ 0, 0, 1}, { 1, 0, 0}, {0, 1, 0}},
            {{ 0, 0,-1}, {-1, 0, 0}, {0, 1, 0}},
            {{ 1, 0, 0}, { 0, 0,-1}, {0, 1, 0}},
            {{-1, 0, 0}, { 0, 0, 1}, {0, 1, 0}},
            {{ 0, 1, 0}, { 1, 0, 0}, {0, 0,-1}},
            {{ 0,-1, 0}, { 1, 0, 0}, {0, 0, 1}}
        };
        float ca = std::cos(rotY), sa = std::sin(rotY);
        auto rot = [&](glm::vec3 p) { return glm::vec3(p.x * ca - p.z * sa, p.y, p.x * sa + p.z * ca); };

        for (auto& d : dirs) {
            unsigned int base = static_cast<unsigned int>(v.size());
            glm::vec3 n = d[0], u = d[1] * halfExt, w = d[2] * halfExt;
            glm::vec3 c = n * halfExt;
            v.push_back({rot(c - u - w) + offset, rot(n), {0, 0}, rot(d[1])});
            v.push_back({rot(c + u - w) + offset, rot(n), {1, 0}, rot(d[1])});
            v.push_back({rot(c + u + w) + offset, rot(n), {1, 1}, rot(d[1])});
            v.push_back({rot(c - u + w) + offset, rot(n), {0, 1}, rot(d[1])});
            idx.push_back(base + 0); idx.push_back(base + 1); idx.push_back(base + 2);
            idx.push_back(base + 0); idx.push_back(base + 2); idx.push_back(base + 3);
        }
    }

    void addSphere(glm::vec3 center, float r, int stacks, int slices, std::vector<Vertex>& v, std::vector<unsigned int>& idx) {
        unsigned int base = static_cast<unsigned int>(v.size());
        for (int i = 0; i <= stacks; ++i) {
            float vv = static_cast<float>(i) / stacks;
            float phi = vv * PI;
            for (int j = 0; j <= slices; ++j) {
                float uu = static_cast<float>(j) / slices;
                float th = uu * 2.0f * PI;
                glm::vec3 n(std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th));
                v.push_back({center + n * r, n, {uu, vv}, {-std::sin(th), 0, std::cos(th)}});
            }
        }
        int stride = slices + 1;
        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < slices; ++j) {
                unsigned int a = base + i * stride + j;
                unsigned int b = a + stride;
                idx.push_back(a); idx.push_back(a + 1); idx.push_back(b);
                idx.push_back(a + 1); idx.push_back(b + 1); idx.push_back(b);
            }
        }
    }

    Mesh finishMesh(std::vector<Vertex>& v, std::vector<unsigned int>& idx) {
        computeTangents(v, idx);
        Mesh m;
        m.upload(v, idx);
        return m;
    }
}

void Mesh::upload(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices) {
    destroy();
    indexCount = static_cast<GLsizei>(indices.size());
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
    glBindVertexArray(0);
}

void Mesh::draw() const {
    if (!vao || !indexCount) return;
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vao = vbo = ebo = 0;
    indexCount = 0;
}

GLuint loadShaderProgram(const char* vertPath, const char* fragPath) {
    std::string vSrc = readTextFile(vertPath);
    std::string fSrc = readTextFile(fragPath);
    if (vSrc.empty() || fSrc.empty()) return 0;

    GLuint vs = compileShader(GL_VERTEX_SHADER, vSrc, vertPath);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fSrc, fragPath);
    if (!vs || !fs) return 0;

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "aPos");
    glBindAttribLocation(prog, 1, "aNormal");
    glBindAttribLocation(prog, 2, "aTexCoord");
    glBindAttribLocation(prog, 3, "aTangent");
    glBindFragDataLocation(prog, 0, "FragColor");
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::cerr << "[Shader] Blad linkowania:\n" << log << "\n";
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

GLuint createWoodAlbedoTex(int size) {
    std::vector<uint8_t> rgba(size * size * 4);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float t = std::clamp(woodPattern(float(x) / size, float(y) / size), 0.0f, 1.0f);
            int idx = (y * size + x) * 4;
            rgba[idx + 0] = toByte(0.28f + 0.24f * t);
            rgba[idx + 1] = toByte(0.15f + 0.14f * t);
            rgba[idx + 2] = toByte(0.08f + 0.07f * t);
            rgba[idx + 3] = 255;
        }
    }
    return uploadRGBA(size, rgba);
}

GLuint createWoodNormalTex(int size) {
    return normalMapFromHeight(size, woodPattern, 2.5f);
}

GLuint createMarbleAlbedoTex(int size, bool dark) {
    std::vector<uint8_t> rgba(size * size * 4);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float u = float(x) / size, v = float(y) / size;
            float vein = std::pow(std::abs(std::sin((u * 4.0f + v * 3.0f + 0.35f * std::sin(u * 11.0f + v * 7.0f)) * PI)), 0.35f);
            int idx = (y * size + x) * 4;
            rgba[idx + 0] = toByte(dark ? (0.12f + 0.14f * vein) : (0.78f + 0.18f * vein));
            rgba[idx + 1] = toByte(dark ? (0.13f + 0.15f * vein) : (0.75f + 0.18f * vein));
            rgba[idx + 2] = toByte(dark ? (0.15f + 0.17f * vein) : (0.70f + 0.18f * vein));
            rgba[idx + 3] = 255;
        }
    }
    return uploadRGBA(size, rgba);
}

GLuint createMarbleNormalTex(int size) {
    return normalMapFromHeight(size, marblePattern, 3.0f);
}

Mesh createTileMesh(float size, float thickness) {
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    addBox({size * 0.5f, thickness * 0.5f, size * 0.5f}, {0.0f, -thickness * 0.5f, 0.0f}, v, idx);
    return finishMesh(v, idx);
}

Mesh createFrameMesh(float boardSpan, float borderWidth, float thickness) {
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    float halfSpan = boardSpan * 0.5f;
    float outerHalf = halfSpan + borderWidth;
    float yc = -thickness * 0.5f + 0.02f;
    float h = thickness * 0.5f;
    addBox({outerHalf, h, borderWidth * 0.5f}, {0.0f, yc, -(halfSpan + borderWidth * 0.5f)}, v, idx);
    addBox({outerHalf, h, borderWidth * 0.5f}, {0.0f, yc,  (halfSpan + borderWidth * 0.5f)}, v, idx);
    addBox({borderWidth * 0.5f, h, halfSpan}, {-(halfSpan + borderWidth * 0.5f), yc, 0.0f}, v, idx);
    addBox({borderWidth * 0.5f, h, halfSpan}, { (halfSpan + borderWidth * 0.5f), yc, 0.0f}, v, idx);
    return finishMesh(v, idx);
}

Mesh createPawnMesh() {
    std::vector<Vertex> v; std::vector<unsigned int> idx;
    addLathe({
        {0.00f,0.00f},{0.34f,0.00f},{0.34f,0.07f},{0.28f,0.12f},{0.24f,0.18f},
        {0.16f,0.32f},{0.13f,0.48f},{0.19f,0.55f},{0.12f,0.60f},{0.17f,0.70f},
        {0.17f,0.78f},{0.11f,0.85f},{0.00f,0.88f}
    }, 28, v, idx);
    return finishMesh(v, idx);
}

Mesh createRookMesh() {
    std::vector<Vertex> v; std::vector<unsigned int> idx;
    addLathe({
        {0.00f,0.00f},{0.36f,0.00f},{0.36f,0.08f},{0.30f,0.14f},{0.24f,0.22f},
        {0.21f,0.58f},{0.26f,0.68f},{0.29f,0.76f},{0.29f,0.88f},{0.20f,0.88f},
        {0.20f,0.80f},{0.00f,0.80f}
    }, 28, v, idx);
    for (int k = 0; k < 6; ++k) {
        float a = (k / 6.0f) * 2.0f * PI;
        addBox({0.045f, 0.06f, 0.075f}, {0.245f * std::cos(a), 0.92f, 0.245f * std::sin(a)}, v, idx, -a);
    }
    return finishMesh(v, idx);
}

Mesh createKnightMesh() {
    std::vector<Vertex> v; std::vector<unsigned int> idx;
    addLathe({
        {0.00f,0.00f},{0.36f,0.00f},{0.36f,0.08f},{0.30f,0.15f},{0.24f,0.24f},{0.00f,0.26f}
    }, 28, v, idx);

    const glm::vec2 center(0.02f, 0.62f);
    const std::vector<glm::vec2> poly = {
        {-0.18f,0.22f},{ 0.18f,0.22f},{ 0.20f,0.42f},{ 0.14f,0.62f},{ 0.26f,0.69f},
        { 0.32f,0.78f},{ 0.29f,0.88f},{ 0.14f,0.96f},{ 0.06f,1.01f},{-0.01f,1.14f},
        {-0.08f,1.03f},{-0.18f,0.92f},{-0.24f,0.72f},{-0.23f,0.50f},{-0.20f,0.34f}
    };
    const size_t n = poly.size();
    auto scalePt = [&](glm::vec2 p, float s) { return center + (p - center) * s; };
    const struct { float z, s; } slices[4] = {{-0.13f,0.84f},{-0.09f,1.0f},{0.09f,1.0f},{0.13f,0.84f}};

    // Przednia i tylna scianka
    unsigned int fc = static_cast<unsigned int>(v.size());
    v.push_back({{center.x, center.y, slices[3].z}, {0,0,1}, {0.5f,0.5f}, {1,0,0}});
    for (size_t k = 0; k < n; ++k) {
        glm::vec2 p = scalePt(poly[k], slices[3].s);
        v.push_back({{p.x, p.y, slices[3].z}, {0,0,1}, {p.x+0.5f, p.y}, {1,0,0}});
    }
    for (size_t k = 0; k < n; ++k) {
        idx.push_back(fc); idx.push_back(fc + 1 + k); idx.push_back(fc + 1 + (k + 1) % n);
    }

    unsigned int bc = static_cast<unsigned int>(v.size());
    v.push_back({{center.x, center.y, slices[0].z}, {0,0,-1}, {0.5f,0.5f}, {-1,0,0}});
    for (size_t k = 0; k < n; ++k) {
        glm::vec2 p = scalePt(poly[k], slices[0].s);
        v.push_back({{p.x, p.y, slices[0].z}, {0,0,-1}, {p.x+0.5f, p.y}, {-1,0,0}});
    }
    for (size_t k = 0; k < n; ++k) {
        idx.push_back(bc); idx.push_back(bc + 1 + (k + 1) % n); idx.push_back(bc + 1 + k);
    }

    // Scianki boczne (fazowane)
    for (int s = 0; s < 3; ++s) {
        for (size_t k = 0; k < n; ++k) {
            glm::vec2 a0 = scalePt(poly[k], slices[s].s), a1 = scalePt(poly[(k+1)%n], slices[s].s);
            glm::vec2 b0 = scalePt(poly[k], slices[s+1].s), b1 = scalePt(poly[(k+1)%n], slices[s+1].s);
            glm::vec3 p0(a0, slices[s].z), p1(a1, slices[s].z), p2(b1, slices[s+1].z), p3(b0, slices[s+1].z);
            glm::vec3 nrm = glm::normalize(glm::cross(p1 - p0, p3 - p0));
            glm::vec3 tan = glm::normalize(p1 - p0);
            unsigned int b = static_cast<unsigned int>(v.size());
            v.push_back({p0, nrm, {0,0}, tan}); v.push_back({p1, nrm, {1,0}, tan});
            v.push_back({p2, nrm, {1,1}, tan}); v.push_back({p3, nrm, {0,1}, tan});
            idx.push_back(b); idx.push_back(b+1); idx.push_back(b+2);
            idx.push_back(b); idx.push_back(b+2); idx.push_back(b+3);
        }
    }
    return finishMesh(v, idx);
}

Mesh createBishopMesh() {
    std::vector<Vertex> v; std::vector<unsigned int> idx;
    addLathe({
        {0.00f,0.00f},{0.35f,0.00f},{0.35f,0.08f},{0.29f,0.14f},{0.23f,0.22f},
        {0.15f,0.44f},{0.12f,0.64f},{0.20f,0.71f},{0.13f,0.76f},{0.19f,0.90f},
        {0.16f,1.04f},{0.06f,1.14f},{0.00f,1.16f}
    }, 28, v, idx);
    addSphere({0.0f, 1.19f, 0.0f}, 0.055f, 10, 14, v, idx);
    return finishMesh(v, idx);
}

Mesh createQueenMesh() {
    std::vector<Vertex> v; std::vector<unsigned int> idx;
    addLathe({
        {0.00f,0.00f},{0.38f,0.00f},{0.38f,0.08f},{0.31f,0.16f},{0.24f,0.24f},
        {0.16f,0.52f},{0.13f,0.76f},{0.22f,0.84f},{0.15f,0.90f},{0.24f,1.12f},
        {0.18f,1.18f},{0.10f,1.24f},{0.00f,1.26f}
    }, 32, v, idx);
    for (int k = 0; k < 8; ++k) {
        float a = (k / 8.0f) * 2.0f * PI;
        addSphere({0.20f * std::cos(a), 1.16f, 0.20f * std::sin(a)}, 0.04f, 8, 10, v, idx);
    }
    addSphere({0.0f, 1.30f, 0.0f}, 0.065f, 10, 14, v, idx);
    return finishMesh(v, idx);
}

Mesh createKingMesh() {
    std::vector<Vertex> v; std::vector<unsigned int> idx;
    addLathe({
        {0.00f,0.00f},{0.40f,0.00f},{0.40f,0.09f},{0.33f,0.17f},{0.25f,0.26f},
        {0.17f,0.56f},{0.14f,0.84f},{0.24f,0.92f},{0.16f,0.98f},{0.25f,1.22f},
        {0.18f,1.28f},{0.00f,1.30f}
    }, 32, v, idx);
    addBox({0.035f, 0.11f, 0.035f}, {0.0f, 1.40f, 0.0f}, v, idx);
    addBox({0.095f, 0.032f, 0.035f}, {0.0f, 1.43f, 0.0f}, v, idx);
    return finishMesh(v, idx);
}
