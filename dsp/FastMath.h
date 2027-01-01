#pragma once
// 無分支、可被編譯器自動向量化的 exp / log（相對誤差約 1e-8）。
// 注意：本檔不可用 -ffast-math 編譯（會破壞 round 技巧）。
#include <cstdint>
#include <cstring>
namespace fm {
inline double exp(double x) noexcept {
    x = x < -700.0 ? -700.0 : (x > 700.0 ? 700.0 : x);
    const double magic = 6755399441055744.0; // 1.5 * 2^52
    const double t = x * 1.4426950408889634 + magic;
    uint64_t bits; std::memcpy(&bits, &t, 8);
    const double f = (x - (t - magic) * 0.6931471805599453);
    const double p = 1.0 + f*(1.0 + f*(0.5 + f*(1.0/6 + f*(1.0/24 + f*(1.0/120 + f*(1.0/720 + f*(1.0/5040)))))));
    bits = (bits + 1023ULL) << 52;
    double s; std::memcpy(&s, &bits, 8);
    return p * s;
}
inline double log(double x) noexcept { // x > 0、正規數；只用無號位移，方便 SSE/AVX2/NEON 向量化
    uint64_t b; std::memcpy(&b, &x, 8);
    const uint64_t off = 0x3FE6A09E667F3BCDULL, bias = 1023ULL << 52;
    const uint64_t e = (b - off + bias) >> 52;            // 指數 + 1023
    const uint64_t mb = b - ((e - 1023ULL) << 52);
    double m; std::memcpy(&m, &mb, 8);
    const uint64_t eb = e | 0x4330000000000000ULL;        // 整數轉 double 技巧
    double ex; std::memcpy(&ex, &eb, 8);
    ex -= 4503599627370496.0 + 1023.0;
    const double s = (m - 1.0) / (m + 1.0), z = s*s;
    return ex * 0.6931471805599453
         + 2.0*s*(1.0 + z*(1.0/3 + z*(1.0/5 + z*(1.0/7 + z*(1.0/9 + z*(1.0/11))))));
}
// softplus 與其導數（sigmoid）
inline void softplus(double x, double& y, double& dy) noexcept {
    const double c = x > 40.0 ? 40.0 : (x < -60.0 ? -60.0 : x);   // 下限避免非正規數拖慢
    const double e = fm::exp(c);
    y = fm::log(1.0 + e) + (x > 40.0 ? x - 40.0 : 0.0);
    // 極負時 log(1+e) 精度不足，改用 e 本身
    y = x < -16.0 ? e : y;
    dy = e / (1.0 + e);
}
}
