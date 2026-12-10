#include <GL/glew.h>
#include <GL/freeglut.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "ChessGame.h"
#include "Graphics.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

struct AppState {
    int width = 1280;
    int height = 720;

    // Kamera orbitalna
    float camYaw = 0.0f, camPitch = 42.0f, camDist = 11.5f;
    float targetYaw = 0.0f, targetPitch = 42.0f, targetDist = 11.5f;
    bool rightDragging = false;
    int lastMouseX = 0, lastMouseY = 0;

    // Opcje graficzne (przelaczane z klawiatury)
    bool normalMap = true;
    bool reflections = true;
    bool shadows = true;
    bool fog = false;
    bool animateLight = true;
    bool wireframe = false;
    bool orthographic = false;
    float lightAngle = 0.0f;

    // Stan gry i animacji
    ChessGame game;
    Square selected;
    std::vector<Square> validMoves;

    bool animActive = false;
    int animPieceId = -1;
    Piece animPiece;
    glm::vec3 animStart, animEnd;
    float animElapsed = 0.0f, animDuration = 0.3f;
    bool animJump = false;

    // Zasoby OpenGL
    GLuint phongProg = 0, flatProg = 0;
    Mesh tileMesh, frameMesh;
    Mesh pieceMeshes[7]; // indeksowane przez PieceType (1..6)
    GLuint woodTex = 0, woodNorm = 0;
    GLuint lightMarbleTex = 0, darkMarbleTex = 0, marbleNorm = 0;
} g;

// --- Pomocnicze funkcje do uniformow i wspolrzednych ---

static void setInt(GLuint prog, const char* name, int v) {
    glUniform1i(glGetUniformLocation(prog, name), v);
}
static void setFloat(GLuint prog, const char* name, float v) {
    glUniform1f(glGetUniformLocation(prog, name), v);
}
static void setVec3(GLuint prog, const char* name, const glm::vec3& v) {
    glUniform3fv(glGetUniformLocation(prog, name), 1, glm::value_ptr(v));
}
static void setVec4(GLuint prog, const char* name, const glm::vec4& v) {
    glUniform4fv(glGetUniformLocation(prog, name), 1, glm::value_ptr(v));
}
static void setMat3(GLuint prog, const char* name, const glm::mat3& m) {
    glUniformMatrix3fv(glGetUniformLocation(prog, name), 1, GL_FALSE, glm::value_ptr(m));
}
static void setMat4(GLuint prog, const char* name, const glm::mat4& m) {
    glUniformMatrix4fv(glGetUniformLocation(prog, name), 1, GL_FALSE, glm::value_ptr(m));
}

static glm::vec3 squarePos(Square sq) {
    return glm::vec3(sq.col - 3.5f, 0.0f, 3.5f - sq.row);
}

static glm::vec3 capturedPos(PieceColor color, int index) {
    float side = (color == PieceColor::White) ? -1.0f : 1.0f;
    return glm::vec3(side * (5.1f + (index / 8) * 0.85f), 0.0f, (3.5f - (index % 8)) * 0.95f);
}

static glm::vec3 cameraPos() {
    float yr = glm::radians(g.camYaw), pr = glm::radians(g.camPitch);
    return glm::vec3(
        g.camDist * std::cos(pr) * std::sin(yr),
        g.camDist * std::sin(pr),
        g.camDist * std::cos(pr) * std::cos(yr)
    );
}

static glm::mat4 viewMatrix() {
    glm::vec3 up = (g.camPitch > 87.5f) ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0);
    return glm::lookAt(cameraPos(), glm::vec3(0, 0, 0), up);
}

static glm::mat4 projMatrix() {
    float aspect = (g.height > 0) ? float(g.width) / float(g.height) : 1.0f;
    if (g.orthographic) {
        float h = g.camDist * 0.45f, w = h * aspect;
        return glm::ortho(-w, w, -h, h, 0.5f, 60.0f);
    }
    return glm::perspective(glm::radians(45.0f), aspect, 0.2f, 80.0f);
}

static glm::mat4 pieceMatrix(const Piece& p, const glm::vec3& pos) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
    if (p.type == PieceType::Knight) {
        float deg = (p.color == PieceColor::White) ? 90.0f : -90.0f;
        m = glm::rotate(m, glm::radians(deg), glm::vec3(0, 1, 0));
    }
    return m;
}

static glm::mat4 shadowMatrix(const glm::vec3& lightPos, float planeY) {
    glm::vec4 L(lightPos, 1.0f), P(0, 1, 0, -planeY);
    float d = glm::dot(P, L);
    glm::mat4 m(1.0f);
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            m[c][r] = (r == c ? d : 0.0f) - L[r] * P[c];
    return m;
}

// --- Rysowanie elementow sceny ---

static void drawPiece(const Piece& p, const glm::mat4& model, bool selected) {
    setMat4(g.phongProg, "uModel", model);
    setMat3(g.phongProg, "uNormalMatrix", glm::mat3(glm::transpose(glm::inverse(model))));
    if (p.color == PieceColor::White) {
        setVec3(g.phongProg, "uMatAmbient",  {0.88f, 0.84f, 0.76f});
        setVec3(g.phongProg, "uMatDiffuse",  {0.92f, 0.88f, 0.80f});
        setVec3(g.phongProg, "uMatSpecular", {0.65f, 0.65f, 0.65f});
        setFloat(g.phongProg, "uMatShininess", 48.0f);
    } else {
        setVec3(g.phongProg, "uMatAmbient",  {0.14f, 0.14f, 0.16f});
        setVec3(g.phongProg, "uMatDiffuse",  {0.18f, 0.19f, 0.22f});
        setVec3(g.phongProg, "uMatSpecular", {0.55f, 0.55f, 0.60f});
        setFloat(g.phongProg, "uMatShininess", 56.0f);
    }
    setFloat(g.phongProg, "uAlpha", 1.0f);
    setInt(g.phongProg, "uUseTexture", 0);
    setInt(g.phongProg, "uUseNormalMap", 0);
    setFloat(g.phongProg, "uTexScale", 1.0f);
    setVec3(g.phongProg, "uHighlightColor", selected ? glm::vec3(1.0f, 0.82f, 0.25f) : glm::vec3(0.0f));
    setFloat(g.phongProg, "uHighlightStrength", selected ? 0.35f : 0.0f);
    g.pieceMeshes[int(p.type)].draw();
}

static void drawAllPieces(bool reflected) {
    glm::mat4 refl = reflected ? glm::scale(glm::mat4(1.0f), {1, -1, 1}) : glm::mat4(1.0f);
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            const Piece& p = g.game.at(r, c);
            if (p.empty() || (g.animActive && p.id == g.animPieceId)) continue;
            bool sel = (!reflected && g.selected.row == r && g.selected.col == c);
            drawPiece(p, refl * pieceMatrix(p, squarePos({r, c})), sel);
        }
    }
    if (g.animActive) {
        float t = std::clamp(g.animElapsed / g.animDuration, 0.0f, 1.0f);
        glm::vec3 pos = glm::mix(g.animStart, g.animEnd, t * t * (3.0f - 2.0f * t));
        if (g.animJump) pos.y += std::sin(t * 3.14159265f) * 1.15f;
        drawPiece(g.animPiece, refl * pieceMatrix(g.animPiece, pos), false);
    }
    if (!reflected) {
        for (size_t i = 0; i < g.game.capturedWhite().size(); ++i)
            drawPiece(g.game.capturedWhite()[i], pieceMatrix(g.game.capturedWhite()[i], capturedPos(PieceColor::White, int(i))), false);
        for (size_t i = 0; i < g.game.capturedBlack().size(); ++i)
            drawPiece(g.game.capturedBlack()[i], pieceMatrix(g.game.capturedBlack()[i], capturedPos(PieceColor::Black, int(i))), false);
    }
}

static void drawBoard(Square checkedSq, float alpha, bool useNormalMap) {
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g.marbleNorm);
    setInt(g.phongProg, "uUseTexture", 1);
    setInt(g.phongProg, "uUseNormalMap", useNormalMap ? 1 : 0);
    setFloat(g.phongProg, "uTexScale", 1.0f);
    setFloat(g.phongProg, "uAlpha", alpha);
    setVec3(g.phongProg, "uMatSpecular", {0.55f, 0.55f, 0.55f});
    setFloat(g.phongProg, "uMatShininess", 64.0f);

    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            bool dark = ((r + c) % 2 == 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, dark ? g.darkMarbleTex : g.lightMarbleTex);
            setVec3(g.phongProg, "uMatAmbient",  glm::vec3(dark ? 0.85f : 0.95f));
            setVec3(g.phongProg, "uMatDiffuse",  glm::vec3(dark ? 0.95f : 1.0f));

            bool isChecked = (checkedSq.row == r && checkedSq.col == c);
            bool isSelected = (g.selected.row == r && g.selected.col == c);
            bool isTarget = false;
            for (const auto& vm : g.validMoves)
                if (vm.row == r && vm.col == c) isTarget = true;

            if (isChecked) {
                setVec3(g.phongProg, "uHighlightColor", {0.95f, 0.16f, 0.16f});
                setFloat(g.phongProg, "uHighlightStrength", 0.62f);
            } else if (isSelected) {
                setVec3(g.phongProg, "uHighlightColor", {0.95f, 0.78f, 0.20f});
                setFloat(g.phongProg, "uHighlightStrength", 0.45f);
            } else if (isTarget) {
                setVec3(g.phongProg, "uHighlightColor", {0.22f, 0.85f, 0.38f});
                setFloat(g.phongProg, "uHighlightStrength", 0.48f);
            } else {
                setVec3(g.phongProg, "uHighlightColor", {0, 0, 0});
                setFloat(g.phongProg, "uHighlightStrength", 0.0f);
            }

            setMat4(g.phongProg, "uModel", glm::translate(glm::mat4(1.0f), squarePos({r, c})));
            setMat3(g.phongProg, "uNormalMatrix", glm::mat3(1.0f));
            g.tileMesh.draw();
        }
    }
}

static void drawHUD() {
    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, g.width, 0, g.height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    auto rect = [](float x, float y, float w, float h, float r, float gg, float b, float a) {
        glColor4f(r, gg, b, a);
        glBegin(GL_QUADS);
        glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
        glEnd();
    };
    auto text = [](void* font, float x, float y, const std::string& s, float r, float gg, float b) {
        glColor3f(r, gg, b);
        glRasterPos2f(x, y);
        glutBitmapString(font, reinterpret_cast<const unsigned char*>(s.c_str()));
    };

    // Tura
    std::string turnTxt = (g.game.turn() == PieceColor::White) ? "Tura: BIALE" : "Tura: CZARNE";
    rect(14, g.height - 46.0f, 160, 32, 0.06f, 0.08f, 0.12f, 0.78f);
    text(GLUT_BITMAP_HELVETICA_18, 26, g.height - 35.0f, turnTxt,
         g.game.turn() == PieceColor::White ? 0.96f : 0.65f,
         g.game.turn() == PieceColor::White ? 0.94f : 0.78f,
         g.game.turn() == PieceColor::White ? 0.88f : 1.00f);

    // Szach / Szach-Mat / Pat
    GameStatus st = g.game.status();
    if (st == GameStatus::Check) {
        std::string msg = "SZACH!";
        int tw = glutBitmapLength(GLUT_BITMAP_HELVETICA_18, reinterpret_cast<const unsigned char*>(msg.c_str()));
        float bw = tw + 48.0f, bx = (g.width - bw) * 0.5f, by = g.height - 56.0f;
        rect(bx, by, bw, 40, 0.78f, 0.22f, 0.08f, 0.88f);
        text(GLUT_BITMAP_HELVETICA_18, bx + 24, by + 13, msg, 1, 0.96f, 0.88f);
    } else if (st == GameStatus::Checkmate || st == GameStatus::Stalemate) {
        std::string title = (st == GameStatus::Checkmate)
            ? std::string("KONIEC GRY - SZACH-MAT! Wygraly ") + (g.game.turn() == PieceColor::White ? "CZARNE" : "BIALE")
            : "KONIEC GRY - PAT! REMIS";
        std::string sub = "Nacisnij F5, aby rozpoczac nowa partie  |  Z - cofnij ruch";
        int tw1 = glutBitmapLength(GLUT_BITMAP_HELVETICA_18, reinterpret_cast<const unsigned char*>(title.c_str()));
        int tw2 = glutBitmapLength(GLUT_BITMAP_HELVETICA_12, reinterpret_cast<const unsigned char*>(sub.c_str()));
        float bw = std::max(tw1, tw2) + 64.0f, bh = 78.0f;
        float bx = (g.width - bw) * 0.5f, by = (g.height - bh) * 0.5f;
        rect(bx, by, bw, bh, st == GameStatus::Checkmate ? 0.62f : 0.18f, st == GameStatus::Checkmate ? 0.10f : 0.26f, st == GameStatus::Checkmate ? 0.12f : 0.38f, 0.90f);
        text(GLUT_BITMAP_HELVETICA_18, (g.width - tw1) * 0.5f, by + 44, title, 1, 0.95f, 0.80f);
        text(GLUT_BITMAP_HELVETICA_12, (g.width - tw2) * 0.5f, by + 18, sub, 0.9f, 0.9f, 0.92f);
    }

    // Pasek skrotow
    std::string hint = "LPM: Ruch | PPM: Kamera | Rolka: Zoom | 1-3: Widok | P: " +
        std::string(g.orthographic ? "Orto" : "Persp") +
        " | N: NormalMap | R: Odbicia | C: Cienie | F: Mgla | L: Swiatlo | M: Siatka | Z: Cofnij | F5: Reset";
    rect(0, 0, float(g.width), 24, 0.05f, 0.06f, 0.09f, 0.72f);
    text(GLUT_BITMAP_HELVETICA_12, 12, 7, hint, 0.78f, 0.82f, 0.88f);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

// --- Selekcja mysza (color-picking) ---

static Square pickSquareAt(int mx, int my) {
    glViewport(0, 0, g.width, g.height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    glUseProgram(g.flatProg);
    setMat4(g.flatProg, "uView", viewMatrix());
    setMat4(g.flatProg, "uProjection", projMatrix());

    // Pola (ID 1..64) i figury (ID 100..163)
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            int tileId = 1 + r * 8 + c;
            setVec4(g.flatProg, "uColor", {tileId / 255.0f, 0, 0, 1});
            setMat4(g.flatProg, "uModel", glm::translate(glm::mat4(1.0f), squarePos({r, c})));
            g.tileMesh.draw();

            const Piece& p = g.game.at(r, c);
            if (!p.empty()) {
                int pieceId = 100 + r * 8 + c;
                setVec4(g.flatProg, "uColor", {pieceId / 255.0f, 0, 0, 1});
                setMat4(g.flatProg, "uModel", pieceMatrix(p, squarePos({r, c})));
                g.pieceMeshes[int(p.type)].draw();
            }
        }
    }
    glFinish();

    unsigned char px[4] = {0, 0, 0, 0};
    glReadPixels(mx, g.height - 1 - my, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    int id = px[0];
    if (id >= 1 && id <= 64) return {(id - 1) / 8, (id - 1) % 8};
    if (id >= 100 && id <= 163) return {(id - 100) / 8, (id - 100) % 8};
    return {};
}

// --- Glowna petla renderowania ---

static void displayCallback() {
    static int lastMs = glutGet(GLUT_ELAPSED_TIME);
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = std::min((now - lastMs) / 1000.0f, 0.1f);
    lastMs = now;

    // Aktualizacja kamery, swiatla i animacji
    float k = std::clamp(dt * 8.0f, 0.0f, 1.0f);
    g.camYaw += (g.targetYaw - g.camYaw) * k;
    g.camPitch += (g.targetPitch - g.camPitch) * k;
    g.camDist += (g.targetDist - g.camDist) * k;
    if (g.animateLight) g.lightAngle += dt * 0.65f;
    if (g.animActive) {
        g.animElapsed += dt;
        if (g.animElapsed >= g.animDuration) g.animActive = false;
    }

    glViewport(0, 0, g.width, g.height);
    glClearColor(0.10f, 0.12f, 0.16f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, g.wireframe ? GL_LINE : GL_FILL);

    glm::mat4 view = viewMatrix();
    glm::mat4 proj = projMatrix();
    glm::vec3 mainLight(4.5f, 9.5f, 5.5f);
    glm::vec3 orbitLight(5.5f * std::cos(g.lightAngle), 4.2f, 5.5f * std::sin(g.lightAngle));

    glUseProgram(g.phongProg);
    setMat4(g.phongProg, "uView", view);
    setMat4(g.phongProg, "uProjection", proj);
    setVec3(g.phongProg, "uViewPos", cameraPos());
    setVec3(g.phongProg, "uLightPos[0]", mainLight);
    setVec3(g.phongProg, "uLightColor[0]", {1.0f, 0.96f, 0.90f});
    setFloat(g.phongProg, "uLightEnabled[0]", 1.0f);
    setVec3(g.phongProg, "uLightPos[1]", orbitLight);
    setVec3(g.phongProg, "uLightColor[1]", {0.45f, 0.65f, 1.0f});
    setFloat(g.phongProg, "uLightEnabled[1]", 1.0f);
    setInt(g.phongProg, "uTexture", 0);
    setInt(g.phongProg, "uNormalMap", 1);
    setInt(g.phongProg, "uUseFog", g.fog ? 1 : 0);
    setVec3(g.phongProg, "uFogColor", {0.10f, 0.12f, 0.16f});
    setFloat(g.phongProg, "uFogStart", 10.0f);
    setFloat(g.phongProg, "uFogEnd", 24.0f);

    Square checkedSq;
    if (g.game.status() == GameStatus::Check || g.game.status() == GameStatus::Checkmate) {
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 8; ++c)
                if (!g.game.at(r, c).empty() && g.game.at(r, c).type == PieceType::King && g.game.at(r, c).color == g.game.turn())
                    checkedSq = {r, c};
    }

    // 1. Odbicia lustrzane (bufor szablonowy)
    if (g.reflections && !g.wireframe) {
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glColorMask(0, 0, 0, 0);
        glDepthMask(GL_FALSE);
        drawBoard(checkedSq, 1.0f, false);

        glColorMask(1, 1, 1, 1);
        glDepthMask(GL_TRUE);
        glStencilFunc(GL_EQUAL, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
        glFrontFace(GL_CW);
        drawAllPieces(true);
        glFrontFace(GL_CCW);
        glDisable(GL_STENCIL_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    // 2. Szachownica
    if (g.reflections && !g.wireframe) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        drawBoard(checkedSq, 0.78f, g.normalMap);
        glDisable(GL_BLEND);
    } else {
        drawBoard(checkedSq, 1.0f, g.normalMap);
    }

    // 3. Drewniana rama
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g.woodTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, g.woodNorm);
    setInt(g.phongProg, "uUseTexture", 1);
    setInt(g.phongProg, "uUseNormalMap", g.normalMap ? 1 : 0);
    setFloat(g.phongProg, "uTexScale", 2.0f);
    setFloat(g.phongProg, "uAlpha", 1.0f);
    setVec3(g.phongProg, "uMatAmbient", {0.8f, 0.8f, 0.8f});
    setVec3(g.phongProg, "uMatDiffuse", {0.95f, 0.95f, 0.95f});
    setVec3(g.phongProg, "uMatSpecular", {0.3f, 0.3f, 0.3f});
    setFloat(g.phongProg, "uMatShininess", 24.0f);
    setVec3(g.phongProg, "uHighlightColor", {0, 0, 0});
    setFloat(g.phongProg, "uHighlightStrength", 0.0f);
    setMat4(g.phongProg, "uModel", glm::mat4(1.0f));
    setMat3(g.phongProg, "uNormalMatrix", glm::mat3(1.0f));
    g.frameMesh.draw();

    // 4. Cienie plaskie na planszy
    if (g.shadows && !g.wireframe) {
        glm::mat4 sMat = shadowMatrix(mainLight, 0.002f);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_STENCIL_TEST);
        glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glColorMask(0, 0, 0, 0);

        glUseProgram(g.flatProg);
        setMat4(g.flatProg, "uView", view);
        setMat4(g.flatProg, "uProjection", proj);
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 8; ++c) {
                setMat4(g.flatProg, "uModel", glm::translate(glm::mat4(1.0f), squarePos({r, c})));
                g.tileMesh.draw();
            }

        glColorMask(1, 1, 1, 1);
        glStencilFunc(GL_EQUAL, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        setVec4(g.flatProg, "uColor", {0.02f, 0.02f, 0.03f, 0.40f});

        for (int r = 0; r < 8; ++r) {
            for (int c = 0; c < 8; ++c) {
                const Piece& p = g.game.at(r, c);
                if (p.empty() || (g.animActive && p.id == g.animPieceId)) continue;
                setMat4(g.flatProg, "uModel", sMat * pieceMatrix(p, squarePos({r, c})));
                g.pieceMeshes[int(p.type)].draw();
            }
        }
        if (g.animActive) {
            float t = std::clamp(g.animElapsed / g.animDuration, 0.0f, 1.0f);
            glm::vec3 pos = glm::mix(g.animStart, g.animEnd, t * t * (3.0f - 2.0f * t));
            if (g.animJump) pos.y += std::sin(t * 3.14159265f) * 1.15f;
            setMat4(g.flatProg, "uModel", sMat * pieceMatrix(g.animPiece, pos));
            g.pieceMeshes[int(g.animPiece.type)].draw();
        }
        glDisable(GL_BLEND);
        glDisable(GL_STENCIL_TEST);
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }

    // 5. Figury 3D i interfejs HUD
    glUseProgram(g.phongProg);
    drawAllPieces(false);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    drawHUD();

    glutSwapBuffers();
}

// --- Obsluga myszy i klawiatury ---

static void mouseCallback(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN && !g.animActive) {
        Square clicked = pickSquareAt(x, y);
        if (!clicked.valid()) {
            g.selected = {};
            g.validMoves.clear();
            return;
        }
        if (g.selected.valid()) {
            for (const auto& vm : g.validMoves) {
                if (vm == clicked) {
                    Move mv;
                    if (g.game.makeMove(g.selected, clicked, mv)) {
                        g.animActive = true;
                        g.animPieceId = mv.moved.id;
                        g.animPiece = g.game.at(mv.to);
                        g.animStart = squarePos(mv.from);
                        g.animEnd = squarePos(mv.to);
                        g.animElapsed = 0.0f;
                        g.animJump = (mv.moved.type == PieceType::Knight);
                        g.animDuration = g.animJump ? 0.45f : 0.30f;
                        g.selected = {};
                        g.validMoves.clear();
                        return;
                    }
                }
            }
        }
        const Piece& p = g.game.at(clicked);
        if (!p.empty() && p.color == g.game.turn()) {
            g.selected = clicked;
            g.validMoves = g.game.legalMoves(clicked);
        } else {
            g.selected = {};
            g.validMoves.clear();
        }
    } else if (button == GLUT_RIGHT_BUTTON) {
        g.rightDragging = (state == GLUT_DOWN);
        g.lastMouseX = x;
        g.lastMouseY = y;
    } else if (button == 3 && state == GLUT_DOWN) {
        g.camDist = g.targetDist = std::clamp(g.targetDist - 0.8f, 5.5f, 22.0f);
    } else if (button == 4 && state == GLUT_DOWN) {
        g.camDist = g.targetDist = std::clamp(g.targetDist + 0.8f, 5.5f, 22.0f);
    }
}

static void motionCallback(int x, int y) {
    if (g.rightDragging) {
        g.camYaw = g.targetYaw -= (x - g.lastMouseX) * 0.4f;
        g.camPitch = g.targetPitch = std::clamp(g.targetPitch + (y - g.lastMouseY) * 0.35f, 10.0f, 88.0f);
        g.lastMouseX = x;
        g.lastMouseY = y;
    }
}

static void wheelCallback(int, int dir, int, int) {
    g.camDist = g.targetDist = std::clamp(g.targetDist + (dir > 0 ? -0.8f : 0.8f), 5.5f, 22.0f);
}

static void keyboardCallback(unsigned char key, int, int) {
    switch (key) {
        case 27:  glutLeaveMainLoop(); break;
        case '1': g.targetYaw = 0.0f; g.targetPitch = 42.0f; g.targetDist = 11.5f; break;
        case '2': g.targetYaw = 180.0f; g.targetPitch = 42.0f; g.targetDist = 11.5f; break;
        case '3': g.targetYaw = 0.0f; g.targetPitch = 88.0f; g.targetDist = 12.0f; break;
        case 'p': case 'P': g.orthographic = !g.orthographic; break;
        case 'n': case 'N': g.normalMap = !g.normalMap; break;
        case 'r': case 'R': g.reflections = !g.reflections; break;
        case 'c': case 'C': g.shadows = !g.shadows; break;
        case 'f': case 'F': g.fog = !g.fog; break;
        case 'l': case 'L': g.animateLight = !g.animateLight; break;
        case 'm': case 'M': g.wireframe = !g.wireframe; break;
        case 'z': case 'Z':
            if (!g.animActive && g.game.undo()) {
                g.selected = {};
                g.validMoves.clear();
            }
            break;
    }
}

static void specialCallback(int key, int, int) {
    if (key == GLUT_KEY_F5) {
        g.game.reset();
        g.selected = {};
        g.validMoves.clear();
        g.animActive = false;
    } else if (key == GLUT_KEY_LEFT)  g.camYaw = g.targetYaw -= 5.0f;
    else if (key == GLUT_KEY_RIGHT) g.camYaw = g.targetYaw += 5.0f;
    else if (key == GLUT_KEY_UP)    g.camPitch = g.targetPitch = std::clamp(g.targetPitch + 4.0f, 10.0f, 88.0f);
    else if (key == GLUT_KEY_DOWN)  g.camPitch = g.targetPitch = std::clamp(g.targetPitch - 4.0f, 10.0f, 88.0f);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_STENCIL | GLUT_MULTISAMPLE);
    glutInitWindowSize(g.width, g.height);
    glutCreateWindow("ChessGL (OpenGL / GLSL 1.30)");

    if (glewInit() != GLEW_OK) {
        std::cerr << "Blad inicjalizacji GLEW\n";
        return 1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    g.phongProg = loadShaderProgram("shaders/phong.vert", "shaders/phong.frag");
    g.flatProg  = loadShaderProgram("shaders/flat.vert", "shaders/flat.frag");
    if (!g.phongProg || !g.flatProg) return 1;

    g.tileMesh  = createTileMesh(1.0f, 0.14f);
    g.frameMesh = createFrameMesh(8.0f, 0.55f, 0.22f);
    g.pieceMeshes[int(PieceType::Pawn)]   = createPawnMesh();
    g.pieceMeshes[int(PieceType::Rook)]   = createRookMesh();
    g.pieceMeshes[int(PieceType::Knight)] = createKnightMesh();
    g.pieceMeshes[int(PieceType::Bishop)] = createBishopMesh();
    g.pieceMeshes[int(PieceType::Queen)]  = createQueenMesh();
    g.pieceMeshes[int(PieceType::King)]   = createKingMesh();

    g.woodTex        = createWoodAlbedoTex();
    g.woodNorm       = createWoodNormalTex();
    g.lightMarbleTex = createMarbleAlbedoTex(256, false);
    g.darkMarbleTex  = createMarbleAlbedoTex(256, true);
    g.marbleNorm     = createMarbleNormalTex();

    glutDisplayFunc(displayCallback);
    glutIdleFunc([]() { glutPostRedisplay(); });
    glutReshapeFunc([](int w, int h) { g.width = std::max(1, w); g.height = std::max(1, h); });
    glutMouseFunc(mouseCallback);
    glutMotionFunc(motionCallback);
    glutMouseWheelFunc(wheelCallback);
    glutKeyboardFunc(keyboardCallback);
    glutSpecialFunc(specialCallback);

    glutMainLoop();
    return 0;
}
