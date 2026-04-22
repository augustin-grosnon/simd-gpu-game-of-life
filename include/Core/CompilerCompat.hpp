#pragma once

#if defined(_MSC_VER)
    #define COMPILER_MSVC 1
    #define COMPILER_GCC 0
    #define COMPILER_CLANG 0
#elif defined(__GNUC__) && !defined(__clang__)
    #define COMPILER_MSVC 0
    #define COMPILER_GCC 1
    #define COMPILER_CLANG 0
#elif defined(__clang__)
    #define COMPILER_MSVC 0
    #define COMPILER_GCC 0
    #define COMPILER_CLANG 1
#else
    #define COMPILER_MSVC 0
    #define COMPILER_GCC 0
    #define COMPILER_CLANG 0
    #warning "Unknown compiler"
#endif

#if defined(_WIN32) || defined(_WIN64)
    #define PLATFORM_WINDOWS 1
    #define PLATFORM_LINUX 0
    #define PLATFORM_MACOS 0
#elif defined(__linux__)
    #define PLATFORM_WINDOWS 0
    #define PLATFORM_LINUX 1
    #define PLATFORM_MACOS 0
#elif defined(__APPLE__)
    #define PLATFORM_WINDOWS 0
    #define PLATFORM_LINUX 0
    #define PLATFORM_MACOS 1
#else
    #define PLATFORM_WINDOWS 0
    #define PLATFORM_LINUX 0
    #define PLATFORM_MACOS 0
    #warning "Unknown platform"
#endif

#if COMPILER_MSVC
    #include <intrin.h>
    #include <immintrin.h>

    #pragma warning(push)
    #pragma warning(disable: 4996)
    #pragma warning(disable: 4244)
    #pragma warning(disable: 4267)

    #define __builtin_prefetch(addr, rw, locality) _mm_prefetch((const char*)(addr), _MM_HINT_T0 + (locality))
    #define __builtin_ctzll(x) _tzcnt_u64(x)
    #define __builtin_popcountll(x) __popcnt64(x)

    #define __restrict__ __restrict

    #define FORCE_INLINE __forceinline
    #define NO_INLINE __declspec(noinline)

    #define PRAGMA_UNROLL(n) __pragma(loop(unroll_count(n)))

    #pragma warning(pop)

#elif COMPILER_GCC || COMPILER_CLANG
    #include <immintrin.h>

    #define FORCE_INLINE inline __attribute__((always_inline))
    #define NO_INLINE __attribute__((noinline))

    #define PRAGMA_UNROLL(n)

#else
    #define FORCE_INLINE inline
    #define NO_INLINE
    #define __restrict__

    #include <bit>
    #if __cpp_lib_bit_ops >= 201907L
        #define __builtin_ctzll(x) std::countr_zero((uint64_t)(x))
        #define __builtin_popcountll(x) std::popcount((uint64_t)(x))
    #else
        inline int __builtin_ctzll(uint64_t x) {
            if (x == 0) return 64;
            int count = 0;
            while ((x & 1) == 0) {
                x >>= 1;
                count++;
            }
            return count;
        }

        inline int __builtin_popcountll(uint64_t x) {
            int count = 0;
            while (x) {
                count += x & 1;
                x >>= 1;
            }
            return count;
        }
    #endif

    #define __builtin_prefetch(addr, rw, locality) ((void)0)
    #define PRAGMA_UNROLL(n)

#endif

#if COMPILER_GCC || COMPILER_CLANG
    #define LIKELY(x) __builtin_expect(!!(x), 1)
    #define UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
    #define LIKELY(x) (x)
    #define UNLIKELY(x) (x)
#endif

#if defined(__cplusplus) && __cplusplus >= 202002L
    #define ATTR_LIKELY [[likely]]
    #define ATTR_UNLIKELY [[unlikely]]
#elif COMPILER_GCC && __GNUC__ >= 9
    #define ATTR_LIKELY [[likely]]
    #define ATTR_UNLIKELY [[unlikely]]
#else
    #define ATTR_LIKELY
    #define ATTR_UNLIKELY
#endif

#if PLATFORM_WINDOWS && COMPILER_MSVC
    #include <malloc.h>
    #define aligned_alloc(alignment, size) _aligned_malloc(size, alignment)
    #define aligned_free(ptr) _aligned_free(ptr)

    #pragma comment(lib, "user32.lib")
    #pragma comment(lib, "gdi32.lib")
    #pragma comment(lib, "shell32.lib")
    #pragma comment(lib, "kernel32.lib")
    #pragma comment(lib, "ole32.lib")
    #pragma comment(lib, "oleaut32.lib")
    #pragma comment(lib, "uuid.lib")
    #pragma comment(lib, "winmm.lib")
    #pragma comment(lib, "advapi32.lib")
    #pragma comment(lib, "version.lib")
    #pragma comment(lib, "imm32.lib")
    #pragma comment(lib, "setupapi.lib")

#else
    #include <cstdlib>
    #define aligned_free(ptr) std::free(ptr)
#endif
