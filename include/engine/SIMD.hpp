#pragma once

#include "Parameters.hpp"

#include <cstdint>
#include <immintrin.h>

namespace gol::engine
{
    template<int Bits> struct mxi;

#ifndef USE_AVX512
    template<>
    struct mxi<256>
    {
        using native = __m256i;
        native v;
        static constexpr int lanes = 4;

        constexpr mxi() = default;
        constexpr mxi(const native x) : v(x) {}
        constexpr explicit operator native() const { return v; }

        static auto zero() -> mxi                      { return _mm256_setzero_si256(); }
        static auto ones() -> mxi                      { return _mm256_set1_epi64x(-1LL); }
        static auto set1(const uint64_t x) -> mxi     { return _mm256_set1_epi64x(static_cast<std::int64_t>(x)); }

        static auto load(const void *const p) -> mxi { return _mm256_load_si256(static_cast<const native*>(p)); }
        void store(void *const p) const      { _mm256_store_si256(static_cast<native*>(p), v); }

        friend auto operator~(const mxi a) -> mxi              { return _mm256_xor_si256(a.v, ones().v); }
        friend auto operator|(const mxi a, const mxi b) -> mxi { return _mm256_or_si256(a.v, b.v); }
        friend auto operator&(const mxi a, const mxi b) -> mxi { return _mm256_and_si256(a.v, b.v); }
        friend auto operator^(const mxi a, const mxi b) -> mxi { return _mm256_xor_si256(a.v, b.v); }

        auto operator|=(const mxi b) -> mxi & { v = _mm256_or_si256(v, b.v); return *this; }
        auto operator&=(const mxi b) -> mxi & { v = _mm256_and_si256(v, b.v); return *this; }
        auto operator^=(const mxi b) -> mxi & { v = _mm256_xor_si256(v, b.v); return *this; }

        friend auto operator<<(const mxi a, const int s) -> mxi { return _mm256_slli_epi64(a.v, s); }
        friend auto operator>>(const mxi a, const int s) -> mxi { return _mm256_srli_epi64(a.v, s); }

        auto operator<<=(const int s) -> mxi & { v = _mm256_slli_epi64(v, s); return *this; }
        auto operator>>=(const int s) -> mxi & { v = _mm256_srli_epi64(v, s); return *this; }

        friend auto andnot(const mxi a, const mxi b) -> mxi { return _mm256_andnot_si256(a.v, b.v); }

        [[nodiscard]]
        auto testz() const -> bool { return _mm256_testz_si256(v, v) != 0; }
    };
#else
    template<>
    struct mxi<512>
    {
        using native = __m512i;
        native v{};
        static constexpr int lanes = 8;

        constexpr mxi() = default;
        constexpr mxi(const native x) : v(x) {}
        constexpr explicit operator native() const { return v; }

        static auto zero() -> mxi                      { return _mm512_setzero_si512(); }

        static auto ones() -> mxi                      { return _mm512_set1_epi64(-1LL); }
        static auto set1(const uint64_t x) -> mxi     { return _mm512_set1_epi64(static_cast<std::int64_t>(x)); }

        // static auto load(const void *const p) -> mxi { return _mm512_load_si512(p); } // TODO: put back aligned versions (currently causing memory issues, probably a misalignment?)
        // void store(void *const p) const      { _mm512_store_si512(p, v); }
        static auto load(const void *const p) -> mxi { return _mm512_loadu_si512(p); }
        void store(void *const p) const      { _mm512_storeu_si512(p, v); }

        friend auto operator~(const mxi a) -> mxi              { return _mm512_xor_si512(a.v, ones().v); }
        friend auto operator|(const mxi a, const mxi b) -> mxi { return _mm512_or_si512(a.v, b.v); }
        friend auto operator&(const mxi a, const mxi b) -> mxi { return _mm512_and_si512(a.v, b.v); }
        friend auto operator^(const mxi a, const mxi b) -> mxi { return _mm512_xor_si512(a.v, b.v); }

        auto operator|=(const mxi b) -> mxi & { v = _mm512_or_si512(v, b.v); return *this; }
        auto operator&=(const mxi b) -> mxi & { v = _mm512_and_si512(v, b.v); return *this; }
        auto operator^=(const mxi b) -> mxi & { v = _mm512_xor_si512(v, b.v); return *this; }

        friend auto operator<<(const mxi a, const int s) -> mxi { return _mm512_slli_epi64(a.v, s); }
        friend auto operator>>(const mxi a, const int s) -> mxi { return _mm512_srli_epi64(a.v, s); }

        auto operator<<=(const int s) -> mxi & { v = _mm512_slli_epi64(v, s); return *this; }
        auto operator>>=(const int s) -> mxi & { v = _mm512_srli_epi64(v, s); return *this; }

        friend auto andnot(const mxi a, const mxi b) -> mxi { return _mm512_andnot_si512(a.v, b.v); }

        [[nodiscard]]
        auto testz() const -> bool { return _mm512_test_epi64_mask(v, v) == 0; }
    };
#endif

    using m256i = mxi<256>;
#ifdef USE_AVX512
    using m512i = mxi<512>;
    using SIMDBlock = mxi<512>;
#else
    using SIMDBlock = mxi<256>;
#endif
}
