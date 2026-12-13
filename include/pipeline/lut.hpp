#pragma once
// 3D colour lookup tables: validated container, identity generator, trilinear sampling and an Adobe .cube parser.
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include "core/result.hpp"
#include "ue/color_grading.hpp"

namespace ue::pipeline {

class Lut3D {
public:
    // Index layout matches ue::ColorGradingSettings: ((r*N + g)*N + b), red varies slowest.
    static core::Result<Lut3D> Create(int size, std::vector<float> rgb) {
        if (size < 2 || size > 128) return core::Result<Lut3D>(core::ErrorCode::OutOfRange, "LUT size must be in [2, 128]");
        size_t n = (size_t)size;
        if (rgb.size() != n * n * n * 3) return core::Result<Lut3D>(core::ErrorCode::InvalidArgument, "LUT data must hold size^3 RGB triples");
        for (float v : rgb) if (!std::isfinite(v)) return core::Result<Lut3D>(core::ErrorCode::InvalidArgument, "LUT contains non-finite values");
        Lut3D l; l.n_ = size; l.data_ = std::move(rgb);
        return l;
    }
    static Lut3D Identity(int size) {
        size = std::min(std::max(size, 2), 128);
        std::vector<float> d; d.reserve((size_t)size * size * size * 3);
        float inv = 1.0f / (float)(size - 1);
        for (int r = 0; r < size; ++r) for (int g = 0; g < size; ++g) for (int b = 0; b < size; ++b) { d.push_back(r * inv); d.push_back(g * inv); d.push_back(b * inv); }
        Lut3D l; l.n_ = size; l.data_ = std::move(d);
        return l;
    }
    int Size() const { return n_; }
    bool Empty() const { return n_ == 0; }

    // Trilinear lookup, inputs clamped to [0,1].
    void Sample(float r, float g, float b, float out[3]) const {
        if (n_ == 0) { out[0] = r; out[1] = g; out[2] = b; return; }
        float c[3] = {r, g, b}; int i0[3], i1[3]; float f[3];
        for (int k = 0; k < 3; ++k) {
            float x = std::isfinite(c[k]) ? std::min(std::max(c[k], 0.0f), 1.0f) : 0.0f;
            x *= (float)(n_ - 1);
            i0[k] = std::min((int)x, n_ - 1); i1[k] = std::min(i0[k] + 1, n_ - 1); f[k] = x - (float)i0[k];
        }
        for (int ch = 0; ch < 3; ++ch) {
            auto at = [&](int ir, int ig, int ib) { return data_[(((size_t)ir * n_ + ig) * n_ + ib) * 3 + (size_t)ch]; };
            float c00 = at(i0[0], i0[1], i0[2]) * (1 - f[2]) + at(i0[0], i0[1], i1[2]) * f[2];
            float c01 = at(i0[0], i1[1], i0[2]) * (1 - f[2]) + at(i0[0], i1[1], i1[2]) * f[2];
            float c10 = at(i1[0], i0[1], i0[2]) * (1 - f[2]) + at(i1[0], i0[1], i1[2]) * f[2];
            float c11 = at(i1[0], i1[1], i0[2]) * (1 - f[2]) + at(i1[0], i1[1], i1[2]) * f[2];
            float c0 = c00 * (1 - f[1]) + c01 * f[1], c1 = c10 * (1 - f[1]) + c11 * f[1];
            out[ch] = c0 * (1 - f[0]) + c1 * f[0];
        }
    }
    // Packs into the RGBA layout consumed by ue::ApplyColorGrading.
    void ApplyTo(ue::ColorGradingSettings& s) const {
        s.lutSize = n_; s.lut.clear();
        s.lut.reserve(data_.size() / 3 * 4);
        for (size_t i = 0; i < data_.size(); i += 3) { s.lut.push_back(data_[i]); s.lut.push_back(data_[i + 1]); s.lut.push_back(data_[i + 2]); s.lut.push_back(1.0f); }
    }

    // Adobe/Resolve .cube (LUT_3D_SIZE, optional TITLE / DOMAIN_MIN / DOMAIN_MAX 0..1 only). In .cube files the RED
    // index varies fastest; this converts to the engine's red-slowest layout. Strict: any malformed line is an error.
    static core::Result<Lut3D> ParseCube(const std::string& text) {
        std::istringstream in(text); std::string line; int n = 0, size = 0;
        std::vector<float> raw;
        auto fail = [&](const std::string& m) { return core::Result<Lut3D>(core::ErrorCode::ParseError, m, n); };
        while (std::getline(in, line)) {
            ++n;
            size_t h = line.find('#'); if (h != std::string::npos) line.erase(h);
            std::istringstream ls(line); std::string first; if (!(ls >> first)) continue;
            if (first == "TITLE" || first == "LUT_1D_SIZE") { if (first == "LUT_1D_SIZE") return fail("1D LUTs are not supported"); continue; }
            if (first == "LUT_3D_SIZE") {
                if (size != 0) return fail("LUT_3D_SIZE defined twice");
                if (!(ls >> size) || size < 2 || size > 128) return fail("LUT_3D_SIZE must be in [2, 128]");
                continue;
            }
            if (first == "DOMAIN_MIN" || first == "DOMAIN_MAX") {
                float a, b, c; if (!(ls >> a >> b >> c)) return fail("bad domain");
                float want = first == "DOMAIN_MIN" ? 0.0f : 1.0f;
                if (a != want || b != want || c != want) return fail("only the default 0..1 domain is supported");
                continue;
            }
            if (size == 0) return fail("data before LUT_3D_SIZE");
            char* e1 = nullptr; char* e2 = nullptr; char* e3 = nullptr;
            std::string s2, s3; if (!(ls >> s2 >> s3)) return fail("expected three values");
            double a = std::strtod(first.c_str(), &e1), b = std::strtod(s2.c_str(), &e2), c = std::strtod(s3.c_str(), &e3);
            if (*e1 || *e2 || *e3 || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) return fail("bad number");
            std::string extra; if (ls >> extra) return fail("unexpected trailing token");
            raw.push_back((float)a); raw.push_back((float)b); raw.push_back((float)c);
        }
        if (size == 0) return core::Result<Lut3D>(core::ErrorCode::ParseError, "missing LUT_3D_SIZE");
        size_t N = (size_t)size;
        if (raw.size() != N * N * N * 3) return core::Result<Lut3D>(core::ErrorCode::ParseError, "expected " + std::to_string(N * N * N) + " entries, found " + std::to_string(raw.size() / 3));
        std::vector<float> d(raw.size());
        for (size_t b = 0; b < N; ++b) for (size_t g = 0; g < N; ++g) for (size_t r = 0; r < N; ++r) {
            size_t src = ((b * N + g) * N + r) * 3, dst = ((r * N + g) * N + b) * 3;
            d[dst] = raw[src]; d[dst + 1] = raw[src + 1]; d[dst + 2] = raw[src + 2];
        }
        return Create(size, std::move(d));
    }

private:
    int n_ = 0;
    std::vector<float> data_;
};

}  // namespace ue::pipeline
