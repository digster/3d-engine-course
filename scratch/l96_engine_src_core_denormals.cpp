// engine/src/core/denormals.cpp — see the header. Lesson 9.6.
#include <engine/core/denormals.hpp>

#if defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#include <xmmintrin.h>
#define ENGINE_DENORMALS_SSE 1
#elif defined(_M_ARM64)
#include <intrin.h>
#endif

#include <limits>

namespace engine {

void flush_denormals()
{
#if defined(ENGINE_DENORMALS_SSE)
    // Two bits of the control register: results (flush to zero, bit 15) and operands
    // (denormals are zero, bit 6).
    _mm_setcsr(_mm_getcsr() | 0x8040u);
#elif defined(__aarch64__)
    // One bit for both: FZ, bit 24 of FPCR.
    unsigned long long control = 0;
    __asm__ volatile("mrs %0, fpcr" : "=r"(control));
    __asm__ volatile("msr fpcr, %0" : : "r"(control | (1ull << 24)));
#elif defined(_M_ARM64)
    _WriteStatusReg(ARM64_FPCR, _ReadStatusReg(ARM64_FPCR) | (1ll << 24));
#endif
}

bool denormals_are_flushed()
{
    // `volatile`, or the compiler works it out by itself, on its own processor.
    const volatile float tiny = std::numeric_limits<float>::denorm_min();
    const volatile float one = 1.0f;
    return tiny * one == 0.0f;
}

} // namespace engine
