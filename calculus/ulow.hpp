#pragma once

#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>   // std::pair

namespace low64
{
/**
 * @brief Класс для хранения 64-битного беззнакового числа ("половинки").
 */
class ULOW
{
public:
    /**
     * @brief Явная разрядность типа.
     * @details Используется bignum::generic::bit_size, чтобы UBig<ULOW>
     *          имел корректную ширину (128 бит), а не 0.
     */
    static constexpr uint32_t WIDTH = 64;

    // --- Конструкторы ---
    constexpr ULOW() noexcept = default;
    constexpr ULOW(uint64_t value) noexcept : mValue(value) {}

    // --- Сравнение (C++20) ---
    auto operator<=>(const ULOW&) const = default;

    // --- Доступ к данным ---
    [[nodiscard]] constexpr uint64_t operator()() const noexcept { return mValue; }
    [[nodiscard]] constexpr uint64_t& operator()() noexcept { return mValue; }

    /**
     * @brief Младшие 64 бита (совместимо с U128/UBig::to_uint64()).
     */
    [[nodiscard]] constexpr uint64_t to_uint64() const noexcept { return mValue; }

    // --- Унарные операторы ---
    [[nodiscard]] constexpr ULOW operator~() const noexcept { return ULOW{~mValue}; }
    [[nodiscard]] constexpr ULOW operator-() const noexcept { return ULOW{0ull - mValue}; }

    // --- Бинарная арифметика и битовые операции ---
    // Используем лаконичную форму для лучшей оптимизации NRVO
    [[nodiscard]] constexpr ULOW operator<<(uint32_t s) const noexcept
    {
        return ULOW{s >= WIDTH ? 0ull : (mValue << s)};
    }
    [[nodiscard]] constexpr ULOW operator>>(uint32_t s) const noexcept
    {
        return ULOW{s >= WIDTH ? 0ull : (mValue >> s)};
    }

    constexpr ULOW& operator<<=(uint32_t s) noexcept
    {
        mValue = s >= WIDTH ? 0ull : (mValue << s);
        return *this;
    }
    constexpr ULOW& operator>>=(uint32_t s) noexcept
    {
        mValue = s >= WIDTH ? 0ull : (mValue >> s);
        return *this;
    }

    [[nodiscard]] constexpr ULOW operator&(const ULOW& rhs) const noexcept { return ULOW{mValue & rhs.mValue}; }
    [[nodiscard]] constexpr ULOW operator|(const ULOW& rhs) const noexcept { return ULOW{mValue | rhs.mValue}; }
    [[nodiscard]] constexpr ULOW operator^(const ULOW& rhs) const noexcept { return ULOW{mValue ^ rhs.mValue}; }

    constexpr ULOW& operator&=(const ULOW& rhs) noexcept { mValue &= rhs.mValue; return *this; }
    constexpr ULOW& operator|=(const ULOW& rhs) noexcept { mValue |= rhs.mValue; return *this; }
    constexpr ULOW& operator^=(const ULOW& rhs) noexcept { mValue ^= rhs.mValue; return *this; }

    [[nodiscard]] constexpr ULOW operator+(const ULOW& rhs) const noexcept { return ULOW{mValue + rhs.mValue}; }
    [[nodiscard]] constexpr ULOW operator-(const ULOW& rhs) const noexcept { return ULOW{mValue - rhs.mValue}; }
    [[nodiscard]] constexpr ULOW operator*(const ULOW& rhs) const noexcept { return ULOW{mValue * rhs.mValue}; }

    constexpr ULOW& operator+=(const ULOW& rhs) noexcept { mValue += rhs.mValue; return *this; }
    constexpr ULOW& operator-=(const ULOW& rhs) noexcept { mValue -= rhs.mValue; return *this; }
    constexpr ULOW& operator*=(const ULOW& rhs) noexcept { mValue *= rhs.mValue; return *this; }

    // --- Инкремент / декремент (требуются, например, если ULOW
    //     используется в качестве "половинки" в UBig) ---
    constexpr ULOW& operator++() noexcept { ++mValue; return *this; }
    constexpr ULOW  operator++(int) noexcept { ULOW tmp{*this}; ++mValue; return tmp; }
    constexpr ULOW& operator--() noexcept { --mValue; return *this; }
    constexpr ULOW  operator--(int) noexcept { ULOW tmp{*this}; --mValue; return tmp; }

    // --- Деление и остаток ---
    [[nodiscard]] constexpr std::pair<ULOW, ULOW> operator/(const ULOW& rhs) const noexcept {
        assert(rhs.mValue != 0);
        if (rhs.mValue == 0)
            return { ULOW{0}, ULOW{0} };
        return { ULOW{mValue / rhs.mValue}, ULOW{mValue % rhs.mValue} };
    }

    constexpr ULOW& operator/=(const ULOW& rhs) noexcept {
        assert(rhs.mValue != 0);
        if (rhs.mValue == 0) {
            mValue = 0;
            return *this;
        }
        mValue /= rhs.mValue;
        return *this;
    }

    // --- Взаимодействие с внешними типами (UBig) ---
    /**
     * @brief Оператор умножения (ULOW * UBig).
     * Использует концепт C++20, чтобы не перехватывать лишние типы.
     * ULOW исключён, иначе ограничение ссылается само на себя.
     */
    template <typename T>
    requires (!std::is_same_v<std::decay_t<T>, ULOW>) && requires(T t, ULOW u) { t * u; }
    [[nodiscard]] constexpr T operator*(const T& rhs) const {
        return rhs * (*this);
    }

    template <typename T>
    requires (!std::is_same_v<std::decay_t<T>, ULOW>)
    T& operator*=(const T&) = delete;

    // --- Утилиты ---
    [[nodiscard]] constexpr int countl_zero() const noexcept {
        return std::countl_zero(mValue);
    }

    [[nodiscard]] constexpr int countr_zero() const noexcept {
        return std::countr_zero(mValue);
    }

    [[nodiscard]] constexpr int popcount() const noexcept {
        return std::popcount(mValue);
    }

    [[nodiscard]] constexpr int mod10() const noexcept {
        return static_cast<int>(mValue % 10ull);
    }

    /**
     * @brief Максимально возможное значение.
     */
    [[nodiscard]] static constexpr ULOW max() noexcept {
        return ULOW{std::numeric_limits<uint64_t>::max()};
    }

    /**
     * @brief Минимально возможное значение.
     */
    [[nodiscard]] static constexpr ULOW min() noexcept {
        return ULOW{0};
    }

    static constexpr ULOW get_max_value() noexcept {
        return ULOW{std::numeric_limits<uint64_t>::max()};
    }

private:
    uint64_t mValue{0};
};
}
