#pragma once
#include <juce_core/juce_core.h>
#include <Eigen/Core>
#include <vector>

// The small amount of neural network maths that Sample Lab needs. Models come from tools/export_models.py.
namespace msg::lab
{
using Matrix = Eigen::Matrix<float, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;
using MatrixMap = Eigen::Map<Matrix>;
using ConstMatrixMap = Eigen::Map<const Matrix>;

struct Tensor
{
    std::vector<int> shape;
    std::vector<float> data;
    int size (int i) const { return shape[(size_t) i]; }
};

// Reads a .msgw file. Returns nothing if the file is missing or damaged.
inline std::vector<Tensor> loadTensors (juce::InputStream& in)
{
    char magic[4] {};
    if (in.read (magic, 4) != 4 || std::memcmp (magic, "MSGW", 4) != 0) return {};
    const int count = in.readInt();
    if (count < 1 || count > 1000) return {};
    std::vector<Tensor> out ((size_t) count);
    for (auto& t : out)
    {
        const bool small = in.readInt() == 1;
        const int rank = in.readInt();
        if (rank < 1 || rank > 5) return {};
        juce::int64 total = 1;
        for (int i = 0; i < rank; ++i)
        {
            t.shape.push_back (in.readInt());
            if (t.shape.back() < 1 || t.shape.back() > 100000) return {};
            total *= t.shape.back();
        }
        if (total > 50000000) return {};
        t.data.resize ((size_t) total);
        if (small)
        {
            const int last = t.shape.back();
            std::vector<float> scale ((size_t) last);
            std::vector<juce::int8> raw ((size_t) total);
            if (in.read (scale.data(), last * 4) != last * 4 || in.read (raw.data(), (int) total) != (int) total) return {};
            for (juce::int64 i = 0; i < total; ++i) t.data[(size_t) i] = (float) raw[(size_t) i] * scale[(size_t) (i % last)];
        }
        else if (in.read (t.data.data(), (int) total * 4) != (int) total * 4) return {};
    }
    return out;
}

// An image of numbers: height x width x channels, stored in that order.
struct Image
{
    int h = 0, w = 0, c = 0;
    std::vector<float> data;
    Image() = default;
    Image (int height, int width, int channels) : h (height), w (width), c (channels), data ((size_t) (height * width * channels), 0.0f) {}
    float* row (int y) { return data.data() + (size_t) y * (size_t) (w * c); }
    const float* row (int y) const { return data.data() + (size_t) y * (size_t) (w * c); }
};

struct ConvShape { int strideH = 1, strideW = 1, padTop = 0, padLeft = 0, outH = 0, outW = 0, dilation = 1; };

// Kernel order: height, width, in, out.
inline Image conv (const Image& in, const Tensor& kernel, const Tensor& bias, ConvShape s)
{
    const int kh = kernel.size (0), kw = kernel.size (1), kin = kernel.size (2), kout = kernel.size (3);
    jassert (kin == in.c);
    Image out (s.outH, s.outW, kout);
    const int patch = kh * kw * kin;
    // Work on a few rows at a time so the working memory stays small.
    const int rowsAtOnce = std::max (1, 512 / s.outW);
    std::vector<float> patches ((size_t) (rowsAtOnce * s.outW * patch));
    const ConstMatrixMap k (kernel.data.data(), patch, kout);
    const Eigen::Map<const Eigen::RowVectorXf> b (bias.data.data(), kout);
    for (int y0 = 0; y0 < s.outH; y0 += rowsAtOnce)
    {
        const int rows = std::min (rowsAtOnce, s.outH - y0);
        float* p = patches.data();
        for (int y = y0; y < y0 + rows; ++y)
            for (int x = 0; x < s.outW; ++x)
                for (int j = 0; j < kh; ++j)
                {
                    const int sy = y * s.strideH - s.padTop + j * s.dilation;
                    if (sy < 0 || sy >= in.h) { std::fill (p, p + kw * kin, 0.0f); p += kw * kin; continue; }
                    const float* src = in.row (sy);
                    const int sx0 = x * s.strideW - s.padLeft;
                    if (s.dilation == 1 && sx0 >= 0 && sx0 + kw <= in.w)
                    {
                        std::copy (src + sx0 * kin, src + (sx0 + kw) * kin, p);
                        p += kw * kin;
                    }
                    else
                        for (int i = 0; i < kw; ++i, p += kin)
                        {
                            const int sx = sx0 + i * s.dilation;
                            if (sx < 0 || sx >= in.w) std::fill (p, p + kin, 0.0f);
                            else std::copy (src + sx * kin, src + (sx + 1) * kin, p);
                        }
                }
        MatrixMap o (out.row (y0), rows * s.outW, kout);
        o.noalias() = ConstMatrixMap (patches.data(), rows * s.outW, patch) * k;
        o.rowwise() += b;
    }
    return out;
}

// Doubles the size. Kernel order: height, width, out, in. Same edges as TensorFlow's "SAME".
inline Image convUp (const Image& in, const Matrix& kernelT, int kh, int kw, int kout, const Tensor& bias)
{
    Image out (in.h * 2, in.w * 2, kout);
    const int patch = kh * kw * kout, pad = (kh - 2) / 2;
    Matrix rowPatches;
    for (int y = 0; y < in.h; ++y)
    {
        rowPatches.noalias() = ConstMatrixMap (in.row (y), in.w, in.c) * kernelT;
        for (int j = 0; j < kh; ++j)
        {
            const int dy = y * 2 - pad + j;
            if (dy < 0 || dy >= out.h) continue;
            float* dst = out.row (dy);
            for (int x = 0; x < in.w; ++x)
            {
                const float* src = rowPatches.data() + (size_t) x * (size_t) patch + (size_t) (j * kw * kout);
                const int from = std::max (0, pad - x * 2), to = std::min (kw, out.w - x * 2 + pad);
                float* d = dst + (x * 2 - pad + from) * kout;
                const float* s = src + from * kout;
                for (int i = 0, n = (to - from) * kout; i < n; ++i) d[i] += s[i];
            }
        }
    }
    MatrixMap (out.data.data(), out.h * out.w, kout).rowwise() += Eigen::Map<const Eigen::RowVectorXf> (bias.data.data(), kout);
    return out;
}

inline void scaleShift (Image& im, const Tensor& scale, const Tensor& shift)
{
    MatrixMap m (im.data.data(), im.h * im.w, im.c);
    m.array().rowwise() *= Eigen::Map<const Eigen::RowVectorXf> (scale.data.data(), im.c).array();
    m.rowwise() += Eigen::Map<const Eigen::RowVectorXf> (shift.data.data(), im.c);
}

inline void elu (Image& im)
{
    // exp is slow, so only the negative numbers pay for it.
    for (auto& v : im.data) if (v < 0.0f) v = std::exp (v) - 1.0f;
}

inline void relu (Image& im) { for (auto& v : im.data) v = std::max (0.0f, v); }
inline void sigmoid (Image& im) { for (auto& v : im.data) v = 1.0f / (1.0f + std::exp (-v)); }

inline Image joinChannels (const Image& a, const Image& b)
{
    Image out (a.h, a.w, a.c + b.c);
    for (int i = 0, n = a.h * a.w; i < n; ++i)
    {
        std::copy (a.data.begin() + i * a.c, a.data.begin() + (i + 1) * a.c, out.data.begin() + i * out.c);
        std::copy (b.data.begin() + i * b.c, b.data.begin() + (i + 1) * b.c, out.data.begin() + i * out.c + a.c);
    }
    return out;
}
} // namespace msg::lab
