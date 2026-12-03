/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/GeneradorMallas.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Vec2 {
    float u = 0.0f, v = 0.0f;
};

struct Vertice {
    Vec3 pos;
    Vec3 norm;
    Vec2 uv;
};

struct TriMalla {
    int a = 0, b = 0, c = 0;
    std::string material;
};

struct MallaBuilder {
    std::vector<Vertice> verts;
    std::vector<TriMalla> tris;

    int addVert(Vec3 p, Vec3 n, Vec2 uv) {
        verts.push_back({p, n, uv});
        return static_cast<int>(verts.size());  // 1-indexed OBJ
    }

    void addQuad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 n, float uScale = 1.0f, float vScale = 1.0f) {
        const int ia = addVert(a, n, {0.0f, 0.0f});
        const int ib = addVert(b, n, {uScale, 0.0f});
        const int ic = addVert(c, n, {uScale, vScale});
        const int id = addVert(d, n, {0.0f, vScale});
        tris.push_back({ia, ib, ic, {}});
        tris.push_back({ia, ic, id, {}});
    }

    void addTri(Vec3 a, Vec3 b, Vec3 c, Vec2 ua, Vec2 ub, Vec2 uc) {
        const Vec3 e1{b.x - a.x, b.y - a.y, b.z - a.z};
        const Vec3 e2{c.x - a.x, c.y - a.y, c.z - a.z};
        Vec3 n{e1.y * e2.z - e1.z * e2.y,
               e1.z * e2.x - e1.x * e2.z,
               e1.x * e2.y - e1.y * e2.x};
        const float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        if (l > 1e-6f) { n.x /= l; n.y /= l; n.z /= l; }
        const int ia = addVert(a, n, ua);
        const int ib = addVert(b, n, ub);
        const int ic = addVert(c, n, uc);
        tris.push_back({ia, ib, ic, {}});
    }
};

std::string minusculasLocal(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

Vec3 rotarEuler(Vec3 v, Vec3 deg) {
    const float rx = deg.x * kPi / 180.0f;
    const float ry = deg.y * kPi / 180.0f;
    const float rz = deg.z * kPi / 180.0f;
    // X
    float cy = std::cos(rx), sy = std::sin(rx);
    v = {v.x, v.y * cy - v.z * sy, v.y * sy + v.z * cy};
    // Y
    cy = std::cos(ry); sy = std::sin(ry);
    v = {v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy};
    // Z
    cy = std::cos(rz); sy = std::sin(rz);
    v = {v.x * cy - v.y * sy, v.x * sy + v.y * cy, v.z};
    return v;
}

Vec3 normalizar(Vec3 v) {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (l < 1e-6f) return {0.0f, 1.0f, 0.0f};
    return {v.x / l, v.y / l, v.z / l};
}

void leerVec3(const nlohmann::json& j, const char* clave, Vec3& out) {
    if (!j.contains(clave) || !j[clave].is_array() || j[clave].size() < 3) return;
    out.x = static_cast<float>(j[clave][0].get<double>());
    out.y = static_cast<float>(j[clave][1].get<double>());
    out.z = static_cast<float>(j[clave][2].get<double>());
}

void leerVec2(const nlohmann::json& j, const char* clave, Vec2& out) {
    if (!j.contains(clave)) return;
    if (j[clave].is_number()) {
        const float v = static_cast<float>(j[clave].get<double>());
        out = {v, v};
    } else if (j[clave].is_array() && j[clave].size() >= 2) {
        out.u = static_cast<float>(j[clave][0].get<double>());
        out.v = static_cast<float>(j[clave][1].get<double>());
    }
}

void agregarCajaLocal(MallaBuilder& dst, Vec3 half, bool uvWorldScale, Vec2 uvScale) {
    const float x = half.x, y = half.y, z = half.z;
    const float uX = uvWorldScale ? (2.0f * x * uvScale.u) : uvScale.u;
    const float uZ = uvWorldScale ? (2.0f * z * uvScale.u) : uvScale.u;
    const float vY = uvWorldScale ? (2.0f * y * uvScale.v) : uvScale.v;
    const float vZ = uvWorldScale ? (2.0f * z * uvScale.v) : uvScale.v;

    dst.addQuad({-x, -y,  z}, { x, -y,  z}, { x,  y,  z}, {-x,  y,  z}, { 0,  0,  1}, uX, vY);
    dst.addQuad({ x, -y, -z}, {-x, -y, -z}, {-x,  y, -z}, { x,  y, -z}, { 0,  0, -1}, uX, vY);
    dst.addQuad({ x, -y,  z}, { x, -y, -z}, { x,  y, -z}, { x,  y,  z}, { 1,  0,  0}, uZ, vY);
    dst.addQuad({-x, -y, -z}, {-x, -y,  z}, {-x,  y,  z}, {-x,  y, -z}, {-1,  0,  0}, uZ, vY);
    dst.addQuad({-x,  y,  z}, { x,  y,  z}, { x,  y, -z}, {-x,  y, -z}, { 0,  1,  0}, uX, vZ);
    dst.addQuad({-x, -y, -z}, { x, -y, -z}, { x, -y,  z}, {-x, -y,  z}, { 0, -1,  0}, uX, vZ);
}

void agregarRampaLocal(MallaBuilder& dst, Vec3 half, bool uvWorldScale, Vec2 uvScale) {
    // Rampa que sube desde +Z (y=-half.y) hasta -Z (y=+half.y).
    const float x = half.x, y = half.y, z = half.z;
    const float uX = uvWorldScale ? (2.0f * x * uvScale.u) : uvScale.u;
    const float vY = uvWorldScale ? (2.0f * y * uvScale.v) : uvScale.v;
    const float vZ = uvWorldScale ? (2.0f * z * uvScale.v) : uvScale.v;
    const float diag = std::sqrt((2.0f * y) * (2.0f * y) + (2.0f * z) * (2.0f * z));
    const float vDiag = uvWorldScale ? (diag * uvScale.v) : uvScale.v;

    // Base inferior
    dst.addQuad({-x, -y, -z}, { x, -y, -z}, { x, -y,  z}, {-x, -y,  z}, {0, -1, 0}, uX, vZ);
    // Cara trasera (-Z)
    dst.addQuad({ x, -y, -z}, {-x, -y, -z}, {-x,  y, -z}, { x,  y, -z}, {0, 0, -1}, uX, vY);
    // Pendiente inclinada
    const Vec3 nPend = normalizar({0.0f, 2.0f * z, 2.0f * y});
    dst.addQuad({-x, -y,  z}, { x, -y,  z}, { x,  y, -z}, {-x,  y, -z}, nPend, uX, vDiag);
    // Costados triangulares (+X y -X)
    dst.addTri({ x, -y,  z}, { x, -y, -z}, { x,  y, -z}, {0, 0}, {vZ, 0}, {vZ, vY});
    dst.addTri({-x, -y, -z}, {-x, -y,  z}, {-x,  y, -z}, {0, 0}, {vZ, 0}, {0, vY});
}

void agregarCilindroLocal(MallaBuilder& dst, int segs, Vec2 uvScale, float topScale = 1.0f) {
    const int n = std::clamp(segs, 6, 48);
    const float rBot = 0.5f;
    const float rTop = std::max(0.005f, 0.5f * topScale);
    const float slopeY = (rBot - rTop);
    for (int i = 0; i < n; ++i) {
        const float a0 = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(n);
        const float a1 = (2.0f * kPi * static_cast<float>(i + 1)) / static_cast<float>(n);
        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);
        const float u0 = (static_cast<float>(i) / static_cast<float>(n)) * uvScale.u;
        const float u1 = (static_cast<float>(i + 1) / static_cast<float>(n)) * uvScale.u;
        const Vec3 n0 = normalizar({c0, slopeY, s0});
        const Vec3 n1 = normalizar({c1, slopeY, s1});

        // Lateral
        const int b0 = dst.addVert({rBot * c0, -0.5f, rBot * s0}, n0, {u0, 0.0f});
        const int b1 = dst.addVert({rBot * c1, -0.5f, rBot * s1}, n1, {u1, 0.0f});
        const int t1 = dst.addVert({rTop * c1,  0.5f, rTop * s1}, n1, {u1, uvScale.v});
        const int t0 = dst.addVert({rTop * c0,  0.5f, rTop * s0}, n0, {u0, uvScale.v});
        dst.tris.push_back({b0, t0, t1, {}});
        dst.tris.push_back({b0, t1, b1, {}});

        // Tapa superior
        const int tc = dst.addVert({0.0f, 0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f});
        const int p0 = dst.addVert({rTop * c0, 0.5f, rTop * s0}, {0.0f, 1.0f, 0.0f}, {0.5f + 0.5f * c0, 0.5f + 0.5f * s0});
        const int p1 = dst.addVert({rTop * c1, 0.5f, rTop * s1}, {0.0f, 1.0f, 0.0f}, {0.5f + 0.5f * c1, 0.5f + 0.5f * s1});
        dst.tris.push_back({tc, p1, p0, {}});

        // Tapa inferior
        const int bc = dst.addVert({0.0f, -0.5f, 0.0f}, {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f});
        const int q0 = dst.addVert({rBot * c0, -0.5f, rBot * s0}, {0.0f, -1.0f, 0.0f}, {0.5f + 0.5f * c0, 0.5f + 0.5f * s0});
        const int q1 = dst.addVert({rBot * c1, -0.5f, rBot * s1}, {0.0f, -1.0f, 0.0f}, {0.5f + 0.5f * c1, 0.5f + 0.5f * s1});
        dst.tris.push_back({bc, q0, q1, {}});
    }
}

void agregarTaperedBoxLocal(MallaBuilder& dst, float topX, float topZ, Vec2 uvScale) {
    const float bx = 0.5f, bz = 0.5f;
    const float tx = 0.5f * std::max(0.05f, topX);
    const float tz = 0.5f * std::max(0.05f, topZ);
    const float y0 = -0.5f, y1 = 0.5f;
    auto quadAuto = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
        const Vec3 e1{b.x - a.x, b.y - a.y, b.z - a.z};
        const Vec3 e2{d.x - a.x, d.y - a.y, d.z - a.z};
        const Vec3 n = normalizar({e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x});
        dst.addQuad(a, b, c, d, n, uvScale.u, uvScale.v);
    };
    quadAuto({-bx, y0,  bz}, { bx, y0,  bz}, { tx, y1,  tz}, {-tx, y1,  tz}); // +Z
    quadAuto({ bx, y0, -bz}, {-bx, y0, -bz}, {-tx, y1, -tz}, { tx, y1, -tz}); // -Z
    quadAuto({ bx, y0,  bz}, { bx, y0, -bz}, { tx, y1, -tz}, { tx, y1,  tz}); // +X
    quadAuto({-bx, y0, -bz}, {-bx, y0,  bz}, {-tx, y1,  tz}, {-tx, y1, -tz}); // -X
    dst.addQuad({-tx, y1,  tz}, { tx, y1,  tz}, { tx, y1, -tz}, {-tx, y1, -tz}, {0,  1, 0}, uvScale.u, uvScale.v);
    dst.addQuad({-bx, y0, -bz}, { bx, y0, -bz}, { bx, y0,  bz}, {-bx, y0,  bz}, {0, -1, 0}, uvScale.u, uvScale.v);
}

void agregarDomoLocal(MallaBuilder& dst, int segs, Vec2 uvScale) {
    const int lon = std::clamp(segs, 8, 32);
    const int lat = std::max(4, lon / 3);
    for (int j = 0; j < lat; ++j) {
        const float v0 = static_cast<float>(j) / static_cast<float>(lat);
        const float v1 = static_cast<float>(j + 1) / static_cast<float>(lat);
        const float phi0 = v0 * (kPi * 0.5f);
        const float phi1 = v1 * (kPi * 0.5f);
        for (int i = 0; i < lon; ++i) {
            const float u0 = static_cast<float>(i) / static_cast<float>(lon);
            const float u1 = static_cast<float>(i + 1) / static_cast<float>(lon);
            const float th0 = u0 * 2.0f * kPi;
            const float th1 = u1 * 2.0f * kPi;
            auto pt = [](float phi, float th) -> std::pair<Vec3, Vec3> {
                Vec3 n{std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th)};
                return {{n.x * 0.5f, n.y * 0.5f, n.z * 0.5f}, n};
            };
            auto [p00, n00] = pt(phi0, th0); auto [p10, n10] = pt(phi0, th1);
            auto [p11, n11] = pt(phi1, th1); auto [p01, n01] = pt(phi1, th0);
            const int i00 = dst.addVert(p00, n00, {u0 * uvScale.u, v0 * uvScale.v});
            const int i10 = dst.addVert(p10, n10, {u1 * uvScale.u, v0 * uvScale.v});
            const int i11 = dst.addVert(p11, n11, {u1 * uvScale.u, v1 * uvScale.v});
            const int i01 = dst.addVert(p01, n01, {u0 * uvScale.u, v1 * uvScale.v});
            if (j > 0) dst.tris.push_back({i00, i01, i10, {}});
            dst.tris.push_back({i10, i01, i11, {}});
        }
    }
    // Base plana del domo (y = 0)
    const int c = dst.addVert({0, 0, 0}, {0, -1, 0}, {0.5f, 0.5f});
    for (int i = 0; i < lon; ++i) {
        const float a0 = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(lon);
        const float a1 = (2.0f * kPi * static_cast<float>(i + 1)) / static_cast<float>(lon);
        const int p0 = dst.addVert({0.5f * std::cos(a0), 0.0f, 0.5f * std::sin(a0)}, {0, -1, 0}, {0.5f, 0.5f});
        const int p1 = dst.addVert({0.5f * std::cos(a1), 0.0f, 0.5f * std::sin(a1)}, {0, -1, 0}, {0.5f, 0.5f});
        dst.tris.push_back({c, p0, p1, {}});
    }
}

void agregarEsferaLocal(MallaBuilder& dst, int segs, Vec2 uvScale, float estirarY = 0.0f) {
    const int lon = std::clamp(segs, 8, 36);
    const int lat = std::max(6, lon / 2);
    const float radio = estirarY > 0.0f ? 0.25f : 0.5f;
    const float medioCil = estirarY;
    for (int j = 0; j < lat; ++j) {
        const float v0 = static_cast<float>(j) / static_cast<float>(lat);
        const float v1 = static_cast<float>(j + 1) / static_cast<float>(lat);
        const float phi0 = v0 * kPi;
        const float phi1 = v1 * kPi;
        const float offY0 = (v0 < 0.5f) ? medioCil : -medioCil;
        const float offY1 = (v1 < 0.5f) ? medioCil : -medioCil;
        for (int i = 0; i < lon; ++i) {
            const float u0 = static_cast<float>(i) / static_cast<float>(lon);
            const float u1 = static_cast<float>(i + 1) / static_cast<float>(lon);
            const float th0 = u0 * 2.0f * kPi;
            const float th1 = u1 * 2.0f * kPi;

            auto pt = [&](float phi, float th, float offY) -> std::pair<Vec3, Vec3> {
                const float sp = std::sin(phi), cp = std::cos(phi);
                const float ct = std::cos(th), st = std::sin(th);
                Vec3 n{sp * ct, cp, sp * st};
                Vec3 p{n.x * radio, n.y * radio + offY, n.z * radio};
                return {p, n};
            };
            auto [p00, n00] = pt(phi0, th0, offY0);
            auto [p10, n10] = pt(phi0, th1, offY0);
            auto [p11, n11] = pt(phi1, th1, offY1);
            auto [p01, n01] = pt(phi1, th0, offY1);

            const int i00 = dst.addVert(p00, n00, {u0 * uvScale.u, v0 * uvScale.v});
            const int i10 = dst.addVert(p10, n10, {u1 * uvScale.u, v0 * uvScale.v});
            const int i11 = dst.addVert(p11, n11, {u1 * uvScale.u, v1 * uvScale.v});
            const int i01 = dst.addVert(p01, n01, {u0 * uvScale.u, v1 * uvScale.v});
            if (j > 0) dst.tris.push_back({i00, i01, i10, {}});
            if (j + 1 < lat) dst.tris.push_back({i10, i01, i11, {}});
        }
    }
}

struct AnilloLoft {
    Vec3 centro{0.0f, 0.0f, 0.0f};
    float rx = 0.2f;
    float frontZ = 0.2f;  // radio hacia -Z (frente)
    float backZ = 0.2f;   // radio hacia +Z (espalda)
};

void agregarMallaAnillos(MallaBuilder& dst, const std::vector<AnilloLoft>& anillos,
                         int segs, Vec2 uvScale, bool capInicio, bool capFin) {
    if (anillos.size() < 2) return;
    const int n = std::clamp(segs, 6, 36);
    const int R = static_cast<int>(anillos.size());

    // Calcular posiciones en grilla [R][n]
    std::vector<Vec3> pts(static_cast<size_t>(R * n));
    std::vector<Vec3> nrm(static_cast<size_t>(R * n), {0.0f, 0.0f, 0.0f});
    for (int r = 0; r < R; ++r) {
        const AnilloLoft& a = anillos[r];
        for (int i = 0; i < n; ++i) {
            const float th = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(n);
            const float ct = std::cos(th);
            const float st = std::sin(th);
            const float rz = (st < 0.0f) ? a.frontZ : a.backZ;
            pts[static_cast<size_t>(r * n + i)] = {
                a.centro.x + ct * a.rx,
                a.centro.y,
                a.centro.z + st * rz,
            };
        }
    }

    auto acumularTri = [&](int ia, int ib, int ic) {
        const Vec3& a = pts[ia];
        const Vec3& b = pts[ib];
        const Vec3& c = pts[ic];
        const Vec3 e1{b.x - a.x, b.y - a.y, b.z - a.z};
        const Vec3 e2{c.x - a.x, c.y - a.y, c.z - a.z};
        const Vec3 fn{e1.y * e2.z - e1.z * e2.y,
                      e1.z * e2.x - e1.x * e2.z,
                      e1.x * e2.y - e1.y * e2.x};
        for (int idx : {ia, ib, ic}) {
            nrm[idx].x += fn.x;
            nrm[idx].y += fn.y;
            nrm[idx].z += fn.z;
        }
    };

    for (int r = 0; r < R - 1; ++r) {
        for (int i = 0; i < n; ++i) {
            const int inext = (i + 1) % n;
            const int b0 = r * n + i;
            const int b1 = r * n + inext;
            const int t0 = (r + 1) * n + i;
            const int t1 = (r + 1) * n + inext;
            acumularTri(b0, t0, t1);
            acumularTri(b0, t1, b1);
        }
    }
    for (int k = 0; k < R * n; ++k) nrm[k] = normalizar(nrm[k]);

    // Emitir vertices y triangulos laterales (duplicando costura UV i == n)
    std::vector<int> vIdx(static_cast<size_t>(R * (n + 1)));
    for (int r = 0; r < R; ++r) {
        const float v = (static_cast<float>(r) / static_cast<float>(R - 1)) * uvScale.v;
        for (int i = 0; i <= n; ++i) {
            const int ii = i % n;
            const float u = (static_cast<float>(i) / static_cast<float>(n)) * uvScale.u;
            vIdx[static_cast<size_t>(r * (n + 1) + i)] =
                dst.addVert(pts[static_cast<size_t>(r * n + ii)], nrm[static_cast<size_t>(r * n + ii)], {u, v});
        }
    }
    for (int r = 0; r < R - 1; ++r) {
        for (int i = 0; i < n; ++i) {
            const int b0 = vIdx[static_cast<size_t>(r * (n + 1) + i)];
            const int b1 = vIdx[static_cast<size_t>(r * (n + 1) + i + 1)];
            const int t0 = vIdx[static_cast<size_t>((r + 1) * (n + 1) + i)];
            const int t1 = vIdx[static_cast<size_t>((r + 1) * (n + 1) + i + 1)];
            dst.tris.push_back({b0, t0, t1, {}});
            dst.tris.push_back({b0, t1, b1, {}});
        }
    }

    if (capInicio) {
        const AnilloLoft& a = anillos.front();
        const int bc = dst.addVert(a.centro, {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f});
        for (int i = 0; i < n; ++i) {
            const int inext = (i + 1) % n;
            const int q0 = dst.addVert(pts[static_cast<size_t>(i)], {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f});
            const int q1 = dst.addVert(pts[static_cast<size_t>(inext)], {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f});
            dst.tris.push_back({bc, q0, q1, {}});
        }
    }
    if (capFin) {
        const AnilloLoft& a = anillos.back();
        const int tc = dst.addVert(a.centro, {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f});
        const int base = (R - 1) * n;
        for (int i = 0; i < n; ++i) {
            const int inext = (i + 1) % n;
            const int p0 = dst.addVert(pts[static_cast<size_t>(base + i)], {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f});
            const int p1 = dst.addVert(pts[static_cast<size_t>(base + inext)], {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f});
            dst.tris.push_back({tc, p1, p0, {}});
        }
    }
}

void agregarExtremidadLocal(MallaBuilder& dst, Vec3 origen, Vec3 destino,
                            Vec2 rInicio, Vec2 rMedio, Vec2 rFin,
                            int segs, Vec2 uvScale, bool tapasRedondas) {
    const Vec3 diff{destino.x - origen.x, destino.y - origen.y, destino.z - origen.z};
    const float len = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
    if (len < 1e-4f) return;
    const Vec3 eje{diff.x / len, diff.y / len, diff.z / len};

    // Base ortonormal (der, fwd, eje) orientada consistentemente con el espacio mundo
    Vec3 ref = (std::fabs(eje.y) < 0.92f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    Vec3 der = normalizar({ref.y * eje.z - ref.z * eje.y,
                           ref.z * eje.x - ref.x * eje.z,
                           ref.x * eje.y - ref.y * eje.x});
    Vec3 fwd = normalizar({eje.y * der.z - eje.z * der.y,
                           eje.z * der.x - eje.x * der.z,
                           eje.x * der.y - eje.y * der.x});

    struct Estacion {
        Vec3 centro;
        float rx;
        float rz;
    };
    std::vector<Estacion> est;
    const float capR0 = 0.5f * (rInicio.u + rInicio.v);
    const float capR1 = 0.5f * (rFin.u + rFin.v);

    if (tapasRedondas) {
        est.push_back({{origen.x - eje.x * capR0 * 0.72f, origen.y - eje.y * capR0 * 0.72f, origen.z - eje.z * capR0 * 0.72f},
                       rInicio.u * 0.22f, rInicio.v * 0.22f});
        est.push_back({{origen.x - eje.x * capR0 * 0.35f, origen.y - eje.y * capR0 * 0.35f, origen.z - eje.z * capR0 * 0.35f},
                       rInicio.u * 0.78f, rInicio.v * 0.78f});
    }
    const float ts[5] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    for (float t : ts) {
        const float u1 = (1.0f - t);
        const float rx = u1 * u1 * rInicio.u + 2.0f * u1 * t * rMedio.u + t * t * rFin.u;
        const float rz = u1 * u1 * rInicio.v + 2.0f * u1 * t * rMedio.v + t * t * rFin.v;
        est.push_back({{origen.x + diff.x * t, origen.y + diff.y * t, origen.z + diff.z * t}, rx, rz});
    }
    if (tapasRedondas) {
        est.push_back({{destino.x + eje.x * capR1 * 0.35f, destino.y + eje.y * capR1 * 0.35f, destino.z + eje.z * capR1 * 0.35f},
                       rFin.u * 0.78f, rFin.v * 0.78f});
        est.push_back({{destino.x + eje.x * capR1 * 0.72f, destino.y + eje.y * capR1 * 0.72f, destino.z + eje.z * capR1 * 0.72f},
                       rFin.u * 0.22f, rFin.v * 0.22f});
    }

    const int n = std::clamp(segs, 6, 28);
    const int R = static_cast<int>(est.size());
    std::vector<Vec3> pts(static_cast<size_t>(R * n));
    std::vector<Vec3> nrm(static_cast<size_t>(R * n), {0.0f, 0.0f, 0.0f});

    for (int r = 0; r < R; ++r) {
        for (int i = 0; i < n; ++i) {
            const float th = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(n);
            const float ct = std::cos(th), st = std::sin(th);
            pts[static_cast<size_t>(r * n + i)] = {
                est[r].centro.x + der.x * (ct * est[r].rx) + fwd.x * (st * est[r].rz),
                est[r].centro.y + der.y * (ct * est[r].rx) + fwd.y * (st * est[r].rz),
                est[r].centro.z + der.z * (ct * est[r].rx) + fwd.z * (st * est[r].rz),
            };
        }
    }

    auto acumularTri = [&](int ia, int ib, int ic) {
        const Vec3& a = pts[ia];
        const Vec3& b = pts[ib];
        const Vec3& c = pts[ic];
        const Vec3 e1{b.x - a.x, b.y - a.y, b.z - a.z};
        const Vec3 e2{c.x - a.x, c.y - a.y, c.z - a.z};
        const Vec3 fn{e1.y * e2.z - e1.z * e2.y,
                      e1.z * e2.x - e1.x * e2.z,
                      e1.x * e2.y - e1.y * e2.x};
        for (int idx : {ia, ib, ic}) {
            nrm[idx].x += fn.x;
            nrm[idx].y += fn.y;
            nrm[idx].z += fn.z;
        }
    };

    for (int r = 0; r < R - 1; ++r) {
        for (int i = 0; i < n; ++i) {
            const int inext = (i + 1) % n;
            const int b0 = r * n + i;
            const int b1 = r * n + inext;
            const int t0 = (r + 1) * n + i;
            const int t1 = (r + 1) * n + inext;
            acumularTri(b0, b1, t1);
            acumularTri(b0, t1, t0);
        }
    }
    for (int k = 0; k < R * n; ++k) nrm[k] = normalizar(nrm[k]);

    std::vector<int> vIdx(static_cast<size_t>(R * (n + 1)));
    for (int r = 0; r < R; ++r) {
        const float v = (static_cast<float>(r) / static_cast<float>(R - 1)) * uvScale.v;
        for (int i = 0; i <= n; ++i) {
            const int ii = i % n;
            const float u = (static_cast<float>(i) / static_cast<float>(n)) * uvScale.u;
            vIdx[static_cast<size_t>(r * (n + 1) + i)] =
                dst.addVert(pts[static_cast<size_t>(r * n + ii)], nrm[static_cast<size_t>(r * n + ii)], {u, v});
        }
    }
    for (int r = 0; r < R - 1; ++r) {
        for (int i = 0; i < n; ++i) {
            const int b0 = vIdx[static_cast<size_t>(r * (n + 1) + i)];
            const int b1 = vIdx[static_cast<size_t>(r * (n + 1) + i + 1)];
            const int t0 = vIdx[static_cast<size_t>((r + 1) * (n + 1) + i)];
            const int t1 = vIdx[static_cast<size_t>((r + 1) * (n + 1) + i + 1)];
            dst.tris.push_back({b0, b1, t1, {}});
            dst.tris.push_back({b0, t1, t0, {}});
        }
    }

    // Cerrar polos extremos
    const Vec3 polo0{est.front().centro.x - eje.x * 0.01f, est.front().centro.y - eje.y * 0.01f, est.front().centro.z - eje.z * 0.01f};
    const Vec3 polo1{est.back().centro.x + eje.x * 0.01f, est.back().centro.y + eje.y * 0.01f, est.back().centro.z + eje.z * 0.01f};
    const Vec3 n0{-eje.x, -eje.y, -eje.z};
    const int c0 = dst.addVert(polo0, n0, {0.5f, 0.0f});
    const int c1 = dst.addVert(polo1, eje, {0.5f, 1.0f});
    for (int i = 0; i < n; ++i) {
        dst.tris.push_back({c0, vIdx[static_cast<size_t>(i + 1)], vIdx[static_cast<size_t>(i)], {}});
        const int base = (R - 1) * (n + 1);
        dst.tris.push_back({c1, vIdx[static_cast<size_t>(base + i)], vIdx[static_cast<size_t>(base + i + 1)], {}});
    }
}

void transformarYAnexar(MallaBuilder& global, const MallaBuilder& local, Vec3 pos, Vec3 rotDeg, Vec3 scale,
                        const std::string& material = std::string()) {
    const int baseIdx = static_cast<int>(global.verts.size());
    for (const Vertice& v : local.verts) {
        Vec3 p{v.pos.x * scale.x, v.pos.y * scale.y, v.pos.z * scale.z};
        p = rotarEuler(p, rotDeg);
        p.x += pos.x; p.y += pos.y; p.z += pos.z;

        // Normal: escalado inverso seguro + rotacion.
        Vec3 n{scale.x != 0.0f ? v.norm.x / scale.x : v.norm.x,
               scale.y != 0.0f ? v.norm.y / scale.y : v.norm.y,
               scale.z != 0.0f ? v.norm.z / scale.z : v.norm.z};
        n = normalizar(rotarEuler(n, rotDeg));
        global.verts.push_back({p, n, v.uv});
    }
    for (const auto& t : local.tris) {
        const std::string mat = !material.empty() ? material : t.material;
        global.tris.push_back({t.a + baseIdx, t.b + baseIdx, t.c + baseIdx, mat});
    }
}

bool agregarParte(MallaBuilder& global, const nlohmann::json& part, std::string& error) {
    const std::string prim = minusculasLocal(part.value("primitive", std::string("box")));
    const std::string matNombre = part.value("material", std::string());
    Vec3 pos{0.0f, 0.0f, 0.0f};
    Vec3 rot{0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};
    Vec2 uvScale{1.0f, 1.0f};
    leerVec3(part, "pos", pos);
    leerVec3(part, "position", pos);
    leerVec3(part, "rot", rot);
    leerVec3(part, "rotation", rot);
    leerVec3(part, "scale", scale);
    leerVec3(part, "size", scale);
    leerVec2(part, "uvScale", uvScale);
    const bool uvWorldScale = part.value("uvWorldScale", false);
    const int segments = part.value("segments", 16);

    MallaBuilder local;
    if (prim == "box" || prim == "cube" || prim == "cubo") {
        if (uvWorldScale) {
            agregarCajaLocal(local, {scale.x * 0.5f, scale.y * 0.5f, scale.z * 0.5f}, true, uvScale);
            scale = {1.0f, 1.0f, 1.0f};
        } else {
            agregarCajaLocal(local, {0.5f, 0.5f, 0.5f}, false, uvScale);
        }
    } else if (prim == "tapered_box" || prim == "trapezoid" || prim == "torso") {
        float tx = 0.8f, tz = 0.8f;
        if (part.contains("topScale")) {
            if (part["topScale"].is_number()) { tx = tz = static_cast<float>(part["topScale"].get<double>()); }
            else if (part["topScale"].is_array() && part["topScale"].size() >= 2) {
                tx = static_cast<float>(part["topScale"][0].get<double>());
                tz = static_cast<float>(part["topScale"][1].get<double>());
            }
        }
        agregarTaperedBoxLocal(local, tx, tz, uvScale);
    } else if (prim == "ramp" || prim == "wedge" || prim == "rampa") {
        if (uvWorldScale) {
            agregarRampaLocal(local, {scale.x * 0.5f, scale.y * 0.5f, scale.z * 0.5f}, true, uvScale);
            scale = {1.0f, 1.0f, 1.0f};
        } else {
            agregarRampaLocal(local, {0.5f, 0.5f, 0.5f}, false, uvScale);
        }
    } else if (prim == "cylinder" || prim == "cilindro") {
        agregarCilindroLocal(local, segments, uvScale, 1.0f);
    } else if (prim == "frustum" || prim == "cono_truncado") {
        const float ts = static_cast<float>(part.value("topScale", 0.65));
        agregarCilindroLocal(local, segments, uvScale, ts);
    } else if (prim == "cone" || prim == "cono") {
        agregarCilindroLocal(local, segments, uvScale, 0.02f);
    } else if (prim == "dome" || prim == "hemisphere" || prim == "domo" || prim == "casco") {
        agregarDomoLocal(local, segments, uvScale);
    } else if (prim == "sphere" || prim == "esfera") {
        agregarEsferaLocal(local, segments, uvScale, 0.0f);
    } else if (prim == "capsule" || prim == "capsula") {
        agregarEsferaLocal(local, segments, uvScale, 0.25f);
    } else if (prim == "loft" || prim == "lathe" || prim == "cuerpo") {
        if (!part.contains("rings") || !part["rings"].is_array() || part["rings"].size() < 2) {
            error = "La primitiva loft requiere 'rings' con al menos 2 anillos";
            return false;
        }
        std::vector<AnilloLoft> anillos;
        anillos.reserve(part["rings"].size());
        for (const auto& rj : part["rings"]) {
            if (!rj.is_object()) continue;
            AnilloLoft a;
            if (rj.contains("pos") && rj["pos"].is_array() && rj["pos"].size() >= 3) {
                a.centro = {static_cast<float>(rj["pos"][0].get<double>()),
                            static_cast<float>(rj["pos"][1].get<double>()),
                            static_cast<float>(rj["pos"][2].get<double>())};
            } else {
                a.centro = {static_cast<float>(rj.value("cx", 0.0)),
                            static_cast<float>(rj.value("y", 0.0)),
                            static_cast<float>(rj.value("cz", 0.0))};
            }
            const float rBase = static_cast<float>(rj.value("r", 0.15));
            a.rx = static_cast<float>(rj.value("rx", static_cast<double>(rBase)));
            const float rz = static_cast<float>(rj.value("rz", static_cast<double>(rBase)));
            a.frontZ = static_cast<float>(rj.value("frontZ", static_cast<double>(rz)));
            a.backZ = static_cast<float>(rj.value("backZ", static_cast<double>(rz)));
            anillos.push_back(a);
        }
        const bool capInicio = part.value("capStart", true);
        const bool capFin = part.value("capEnd", true);
        agregarMallaAnillos(local, anillos, segments, uvScale, capInicio, capFin);
    } else if (prim == "limb" || prim == "extremidad" || prim == "segmento") {
        Vec3 origen{0.0f, 0.0f, 0.0f};
        Vec3 destino{0.0f, 1.0f, 0.0f};
        if (!part.contains("from") || !part.contains("to")) {
            error = "La primitiva limb requiere 'from' y 'to' ([x,y,z])";
            return false;
        }
        leerVec3(part, "from", origen);
        leerVec3(part, "to", destino);
        auto leerRadio = [&](const char* clave, Vec2 def) -> Vec2 {
            if (!part.contains(clave)) return def;
            const auto& v = part[clave];
            if (v.is_number()) {
                const float r = static_cast<float>(v.get<double>());
                return {r, r};
            }
            if (v.is_array() && v.size() >= 2) {
                return {static_cast<float>(v[0].get<double>()), static_cast<float>(v[1].get<double>())};
            }
            return def;
        };
        const Vec2 r0 = leerRadio("startRadius", {0.06f, 0.06f});
        const Vec2 r1 = leerRadio("endRadius", r0);
        const Vec2 rM = leerRadio("midRadius", {0.5f * (r0.u + r1.u), 0.5f * (r0.v + r1.v)});
        const bool caps = part.value("caps", true);
        agregarExtremidadLocal(local, origen, destino, r0, rM, r1, segments, uvScale, caps);
    } else if (prim == "arch" || prim == "arco") {
        // Marco / arco de puerta compuesto (2 pilares + dintel superior).
        const float w = scale.x, h = scale.y, d = scale.z;
        const float pilarW = std::max(0.15f, w * 0.22f);
        const float dintelH = std::max(0.15f, h * 0.26f);
        const float pilarH = h - dintelH;
        MallaBuilder p1, p2, top;
        agregarCajaLocal(p1, {pilarW * 0.5f, pilarH * 0.5f, d * 0.5f}, uvWorldScale, uvScale);
        agregarCajaLocal(p2, {pilarW * 0.5f, pilarH * 0.5f, d * 0.5f}, uvWorldScale, uvScale);
        agregarCajaLocal(top, {w * 0.5f, dintelH * 0.5f, d * 0.5f}, uvWorldScale, uvScale);
        transformarYAnexar(local, p1, {-w * 0.5f + pilarW * 0.5f, -h * 0.5f + pilarH * 0.5f, 0.0f}, {0, 0, 0}, {1, 1, 1});
        transformarYAnexar(local, p2, { w * 0.5f - pilarW * 0.5f, -h * 0.5f + pilarH * 0.5f, 0.0f}, {0, 0, 0}, {1, 1, 1});
        transformarYAnexar(local, top, {0.0f, h * 0.5f - dintelH * 0.5f, 0.0f}, {0, 0, 0}, {1, 1, 1});
        scale = {1.0f, 1.0f, 1.0f};
    } else {
        error = "Primitiva no soportada: " + prim + " (usa box, tapered_box, ramp, cylinder, frustum, cone, dome, capsule, sphere o arch)";
        return false;
    }

    transformarYAnexar(global, local, pos, rot, scale, matNombre);
    return true;
}

}  // namespace

bool crearMallaObj(const fs::path& destino, const nlohmann::json& spec,
                   ResumenMallaGenerada& resumen, std::string& error) {
    MallaBuilder malla;
    int partes = 0;

    if (spec.contains("parts") && spec["parts"].is_array() && !spec["parts"].empty()) {
        for (const auto& p : spec["parts"]) {
            if (!p.is_object()) continue;
            if (!agregarParte(malla, p, error)) return false;
            ++partes;
        }
    } else {
        if (!agregarParte(malla, spec, error)) return false;
        partes = 1;
    }

    if (malla.verts.empty() || malla.tris.empty()) {
        error = "La malla generada quedó vacía";
        return false;
    }

    std::error_code ec;
    if (!destino.parent_path().empty()) fs::create_directories(destino.parent_path(), ec);
    std::ofstream out(destino, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        error = "No se pudo abrir " + destino.string() + " para escribir el modelo .obj";
        return false;
    }

    out << "# Malla generada por FunshiCLI asset.mesh.create\n";
    out << std::fixed << std::setprecision(5);
    for (const Vertice& v : malla.verts) {
        out << "v " << v.pos.x << ' ' << v.pos.y << ' ' << v.pos.z << '\n';
    }
    for (const Vertice& v : malla.verts) {
        out << "vt " << v.uv.u << ' ' << v.uv.v << '\n';
    }
    for (const Vertice& v : malla.verts) {
        out << "vn " << v.norm.x << ' ' << v.norm.y << ' ' << v.norm.z << '\n';
    }
    std::string matActual;
    for (const auto& t : malla.tris) {
        if (!t.material.empty() && t.material != matActual) {
            out << "usemtl " << t.material << '\n';
            matActual = t.material;
        }
        out << "f " << t.a << '/' << t.a << '/' << t.a << ' '
            << t.b << '/' << t.b << '/' << t.b << ' '
            << t.c << '/' << t.c << '/' << t.c << '\n';
    }

    if (!out.good()) {
        error = "Error escribiendo " + destino.string();
        return false;
    }
    resumen.vertices = static_cast<int>(malla.verts.size());
    resumen.triangulos = static_cast<int>(malla.tris.size());
    resumen.partes = partes;
    return true;
}

}  // namespace funshi::assets
