#pragma once

#include "u128.hpp"
#include "i128.hpp"
#include "ubig.hpp"
#include <cassert>
#include <cstdint>
#include <utility> // std::pair

namespace u128_utils
{

using namespace bignum::u128;

/**
 * @brief Целочисленный квадратный корень sqrt(x).
 * @param exact Возвращает true, если x — полный квадрат.
 */
inline U128 isqrt(const U128& x, bool& exact)
{
    if (x == 0) {
        exact = true;
        return 0;
    }

    // Начальное приближение: 2^(ceil(bits/2))
    U128 x0 = U128{1} << ((x.bit_width() + 1) / 2);
    U128 x1;

    for (;;) {
        U128 remainder;
        // ОПТИМИЗАЦИЯ: Получаем частное и остаток за один проход
        U128 quotient = U128::divide<true, true>(x, x0, &remainder);

        x1 = (x0 + quotient) >> 1;

        // В целочисленном методе Ньютона x1 >= x0 означает сходимость к floor(sqrt)
        if (x1 >= x0) {
            exact = (x0 * x0 == x);
            return x0;
        }
        x0 = x1;
    }
}

// Перегрузка для удобства
inline U128 isqrt(const U128& x) {
    bool dummy;
    return isqrt(x, dummy);
}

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

/**
 * @brief Целочисленная степень числа.
 * @details Расчет идет по модулю 2^128 (как и int_power_fast).
 * @param x
 * @param y
 * @return
 */
inline U128 int_power(const U128& x, unsigned y)
{
    return int_power_fast(x, static_cast<uint32_t>(y));
}

/**
 * @brief Целочисленный корень m-й степени из x.
 * @details Для вычисления x0^(m-1) используется контроль переполнения:
 *          если степень не помещается в 128 бит, то она заведомо больше x,
 *          и соответствующее частное равно нулю.
 */
inline U128 nroot(const U128& x, uint32_t m)
{
    if (m == 0) return 0;
    if (x <= 1 || m == 1) return x;
    if (m >= 128) return (x > 0) ? U128{1} : U128{0};
    if (m == 2) return isqrt(x);

    // 1. Начальное приближение "сверху"
    // Берем 2^(ceil(bit_width / m))
    uint32_t target_bits = (x.bit_width() + m - 1) / m;
    U128 x0 = U128{1} << target_bits;

    // Страховка: если 2^target_bits оказался больше x
    if (x0 > x) x0 = x;

    U128 m_val{m};

    for (;;) {
        bool p_overflow = false;
        U128 p = int_power_fast(x0, m - 1, &p_overflow);
        U128 quotient = (p_overflow || p == 0) ? U128{0} : (x / p);

        // Стандартная формула Ньютона: x1 = ((m-1)*x0 + quotient) / m
        // Чтобы избежать переполнения (m-1)*x0, считаем через разность:
        U128 x1;
        if (x0 > quotient) {
            // Идем вниз: x1 = x0 - (x0 - quotient) / m
            U128 diff = (x0 - quotient) / m_val;

            // КРИТИЧЕСКИЙ МОМЕНТ: если diff == 0, но x0 > quotient,
            // это не значит, что мы на месте. Это значит, что шаг < 1.
            // В целых числах нам нужно принудительно сделать шаг -1.
            if (diff == 0) x1 = x0 - 1;
            else x1 = x0 - diff;
        } else {
            // Если x0 <= quotient, мы либо нашли корень, либо зашли снизу.
            // Метод Ньютона сверху вниз гарантирует, что x0 >= floor(root).
            return x0;
        }

        // Если x1 перелетел через корень (стал слишком маленьким)
        // или если мы начали расти — останавливаемся.
        if (x1 >= x0) return x0;

        x0 = x1;
    }
}

/**
 * @brief Наибольший общий делитель (алгоритм Евклида).
 */
inline U128 gcd(U128 a, U128 b)
{
    while (b != U128{0})
    {
        U128 t = a % b;
        a = b;
        b = t;
    }
    return a;
}

/**
 * @brief Умножение двух чисел по заданному модулю.
 * @return (x*y) mod m.
 */
inline U128 mult_mod(const U128& x, const U128& y, const U128& m)
{
    assert(m != 0);
    using namespace bignum;
    using U256 = UBig<U128>;
    const U256 z = U256::mult_ext(x, y);
    return (z / m).second;
}

/**
 * @brief Возведение в степень по модулю: base^exp mod m.
 * @details Экспонента — 128-битная; сложность O(128) умножений по модулю.
 */
inline U128 mod_pow(U128 base, U128 exp, const U128& m)
{
    assert(m != 0);
    if (m == U128{1}) return U128{0};
    U128 result{1};
    base %= m;
    while (exp != U128{0})
    {
        if ((exp & U128{1}) != U128{0})
            result = mult_mod(result, base, m);
        exp >>= 1;
        if (exp != U128{0})
            base = mult_mod(base, base, m);
    }
    return result;
}

/**
 * @brief Возвращает величину, обратную x по модулю m.
 * @param a Входное число.
 * @param m Модуль.
 * @param success Флаг успешности нахождения обратной величины.
 * @return Обратная к x величина, y, так, что y*x = 1 mod m.
 */
inline U128 modular_inverse(U128 a, U128 m, bool &success)
{
    using namespace bignum::i128;
    const I128 m0 = m;
    I128 y = 0;
    I128 x = 1;
    success = false;
    if (m == 1)
        return 0; // кольцо вычетов по модулю 1 тривиально
    if (a == 0)
        return 0;
    while (a > 1)
    {
        if (m == 0)
            return U128{};
        const I128 q = a / m;
        I128 temp = m;
        m = a % m;
        a = temp.unsigned_part();
        temp = y;
        y = x - q * y;
        x = temp;
    }
    x += x < 0 ? m0 : 0;
    success = true;
    return x.unsigned_part();
}

/**
 * @brief Деление числа x на y по модулю p. По определению без остатка.
 * @details Возвращает наименьшее неотрицательное q, для которого
 *          q*y = x (mod p). Если решения нет — возвращает 0.
 *          Вычисление не зацикливается и не переполняется при больших p.
 */
inline U128 div_mod(const U128& x, const U128& y, const U128& p)
{
    assert(p != 0);
    const auto rx = x % p;
    const auto ry = y % p;
    if (ry == 0)
    {
        assert(rx == 0);
        return 0;
    }

    // q * ry = rx (mod p) разрешимо тогда и только тогда,
    // когда gcd(ry, p) делит rx.
    const U128 g = gcd(ry, p);
    if ((rx % g) != 0)
        return 0;

    const U128 p1 = p / g;
    if (p1 == U128{1})
        return 0; // решения сравнимы по модулю 1, канонический ответ — 0

    const U128 ry1 = ry / g;
    const U128 rx1 = rx / g;

    bool ok = false;
    const U128 inv = modular_inverse(ry1, p1, ok);
    if (!ok)
        return 0;
    return mult_mod(rx1, inv, p1);
}

/**
 * @brief Является ли число x квадратичным вычетом по модулю p.
 * @details Для p <= 65535 используется точный перебор (работает и для
 *          составных p). Для больших p предполагается, что p — простое
 *          нечётное число, и применяется критерий Эйлера.
 */
inline bool is_quadratic_residue(const U128& x, const U128& p)
{
    assert(p != 0);
    if (p == U128{1})
        return true;

    const auto rx = x % p;
    if (rx == 0 || p == U128{2})
        return true;

    if (p <= U128{65535})
    {
        for (U128 y = 0; y < p; y++)
        {
            if ((y * y) % p == rx)
                return true;
        }
        return false;
    }

    return mod_pow(rx, (p - U128{1}) >> 1, p) == U128{1};
}

/**
 * @brief Квадратный корень числа x по модулю p.
 * @details Возвращает пару корней (меньший, больший). Если корней нет или
 *          x == 0 mod p, возвращает (0, 0) — как и раньше, вызывающий код
 *          должен отдельно проверять x % p == 0.
 *          Для p <= 65535 используется точный перебор (в том числе для
 *          составных p); для больших p предполагается простое нечётное p
 *          и используется алгоритм Тонелли — Шенкса.
 */
inline std::pair<U128, U128> sqrt_mod(const U128& x, const U128& p)
{
    assert(p != 0);
    const auto rx = x % p;
    if (rx == 0 || p == U128{1})
        return {U128{0}, U128{0}};
    if (p == U128{2})
        return {U128{1}, U128{1}};

    if (p <= U128{65535})
    {
        U128 result[2];
        int idx = 0;
        for (U128 y = 0; y < p; y++)
        {
            if ((y * y) % p == rx)
            {
                result[idx++] = y;
                if (idx == 2)
                    break;
            }
        }
        if (idx == 0)
            return {U128{0}, U128{0}};
        if (idx == 1)
            result[1] = result[0];
        return {result[0], result[1]};
    }

    // --- Тонелли — Шенкса для нечётного простого p ---
    if (mod_pow(rx, (p - U128{1}) >> 1, p) != U128{1})
        return {U128{0}, U128{0}};

    U128 q = p - U128{1};
    unsigned s = 0;
    while ((q & U128{1}) == U128{0})
    {
        q >>= 1;
        ++s;
    }

    // Поиск квадратичного невычета.
    U128 z{2};
    while (mod_pow(z, (p - U128{1}) >> 1, p) != (p - U128{1}))
    {
        ++z;
        if (z >= p)
            return {U128{0}, U128{0}};
    }

    U128 c = mod_pow(z, q, p);
    U128 t = mod_pow(rx, q, p);
    U128 r = mod_pow(rx, (q + U128{1}) >> 1, p);
    unsigned m = s;

    while (t != U128{1})
    {
        unsigned i = 0;
        U128 t2 = t;
        while (t2 != U128{1} && i < m)
        {
            t2 = mult_mod(t2, t2, p);
            ++i;
        }
        if (i == m)
            return {U128{0}, U128{0}};

        const U128 b = mod_pow(c, U128{1} << (m - i - 1), p);
        r = mult_mod(r, b, p);
        c = mult_mod(b, b, p);
        t = mult_mod(t, c, p);
        m = i;
    }

    const U128 other = p - r;
    return (r < other) ? std::pair<U128, U128>{r, other}
                       : std::pair<U128, U128>{other, r};
}

} // namespace u128_utils
