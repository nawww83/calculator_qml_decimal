#pragma once

#include "u128.hpp"
#include <cstdint>

namespace u128_utils
{

using namespace bignum::u128;

namespace detail
{
/**
 * @brief Умножение с обнаружением переполнения по модулю 2^128.
 * @param overflow true, если точное произведение не помещается в U128.
 */
inline U128 mul_checked(U128 a, U128 b, bool &overflow) noexcept
{
    if (a == U128{0} || b == U128{0})
    {
        overflow = false;
        return U128{0};
    }
    const U128 p = a * b;
    // При переполнении p < a*b, поэтому p / a < b.
    overflow = (U128::divide<true, false>(p, a, nullptr) != b);
    return p;
}
} // namespace detail

/**
 * @brief Быстрое возведение в степень x^y mod 2^128.
 * Использует алгоритм бинарного возведения в квадрат.
 * @param overflow Если не nullptr, получает true, если точный x^y не помещается
 *                 в 128 бит (результат в этом случае — x^y mod 2^128).
 */
inline U128 int_power_fast(U128 x, uint32_t y, bool *overflow = nullptr) noexcept
{
    if (overflow) *overflow = false;
    if (y == 0) return U128{1};
    if (x == 0) return U128{0};
    if (x == 1) return U128{1};
    if (x == 2)
    {
        if (y < 128) return U128{1} << y;
        if (overflow) *overflow = true;
        return U128{0};
    }

    U128 result{1};
    bool ovf = false;
    for (;;) {
        if (y & 1)
        {
            bool o = false;
            result = detail::mul_checked(result, x, o);
            ovf = ovf || o;
        }
        y >>= 1;
        if (y == 0) break;
        bool o = false;
        x = detail::mul_checked(x, x, o);
        ovf = ovf || o;
    }
    if (overflow) *overflow = ovf;
    return result;
}

} // namespace u128_utils
