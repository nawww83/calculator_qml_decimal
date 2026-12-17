#pragma once

#include <cassert>   // assert
#include <array>     // std::array
#include <string>    // std::string
#include <climits>   // CHAR_BIT
#include <algorithm> // std::clamp
#include "i128.hpp"    // I128
#include "ubig.hpp"
#include "u128_utils.h"
#include "defines.h"

namespace dec_n {

using namespace bignum::i128;

constexpr int undigits(char d) {
    if (d >= '0' && d <= '9') return d - '0';
    return -1;
}

namespace chars {
    static const char minus_sign = '-';
    static const char separator = ',';
    static const char alternative_separator = '.';
    static const char null = '\0';
    static const char zero = '0';
}

/**
 * @brief Класс для хранения строкового представления Decimal числа,
 * основанного на 128-битных целой и дробной частей.
 */
class Vector128 {
    /**
     * @brief Наибольшее количество хранимых символов.
     */
    static constexpr int MAX_SIZE = 80;

    /**
     * @brief Буфер символов строкового представления числа.
     */
    std::array<char, MAX_SIZE + 1> mBuffer{};

    /**
     * @brief Значимый размер буфера.
     */
    int mRealSize = 0;

    /**
     * @brief Приводит размер к отрезку [0, MAX_SIZE].
     * @param size Входной размер.
     * @return Ограниченный отрезком размер.
     */
    int BoundSize(int size) const {
        return std::clamp(size, 0, MAX_SIZE);
    }

    /**
     * @brief Заполнить входными данными внутренний буфер.
     * @param input Указатель на начало строкового представления числа.
     * @param size Длина строкового представления числа.
     */
    void FillData(const char* input, int size) {
        mRealSize = BoundSize(size);
        // Копируем данные
        std::copy_n(input, mRealSize, mBuffer.begin());
        // Обнуляем оставшуюся часть (включая защитный ноль в конце)
        std::fill(mBuffer.begin() + mRealSize, mBuffer.end(), chars::null);
    }
public:
    /**
     * @brief Конструктор по умолчанию.
     */
    explicit Vector128() = default;

    /**
     * @brief Конструктор.
     * @param str
     */
    Vector128(const std::string& str) noexcept {
        FillData(str.data(), str.size());
    }

    Vector128(std::string&& str) = delete;

    /**
     * @brief Конструктор копирования.
     * @param other
     */
    Vector128(const Vector128& other) noexcept {
        FillData(other.mBuffer.data(), other.RealSize());
    }

    Vector128(Vector128&& other) = delete;

    Vector128& operator=(const std::string& str) {
        FillData(str.data(), str.size());
        return *this;
    }

    Vector128& operator=(const Vector128& other) {
        FillData(other.mBuffer.data(), other.RealSize());
        return *this;
    }

    char& operator[](int i) noexcept {
        assert(i >= 0);
        assert(i < MAX_SIZE);
        return mBuffer[i];
    }

    char operator[](int i) const noexcept {
        assert(i >= 0);
        assert(i < MAX_SIZE);
        return mBuffer[i];
    }

    int RealSize() const {
        return mRealSize;
    }

    static int MaxSize() {
        return MAX_SIZE;
    }

    void Resize(int new_size) {
        mRealSize = BoundSize(new_size);
        mBuffer[mRealSize] = chars::null;
    }

    /**
     * @brief Получить строковое представления числа.
     */
    auto GetStringView() const noexcept {
        return std::string_view(mBuffer.data(), mRealSize);
    }
};


using U256 = bignum::UBig<U128>;

/**
 * @brief Режим округления дробной части при отображении.
 * Соответствует переключателю бухгалтерских калькуляторов:
 * ↓ (отбрасывание), 5/4 (математическое), ↑ (вверх от нуля).
 */
enum class RoundingMode {
    TRUNCATE = 0,
    HALF_UP = 1,
    UP = 2
};

class Decimal {
    static struct _Static
    {
        /**
         * @brief Постоянная внутренняя точность вычислений (18 знаков).
         */
        static constexpr int INTERNAL_WIDTH = 18;

        /**
         * @brief Постоянный эталонный знаменатель 10^18.
         */
        I128 mDenominator = u128::utils::int_power(10, INTERNAL_WIDTH);
    } global;

    /**
     * @brief Целая часть числа.
     */
    I128 mInteger {0};

    /**
     * @brief Числитель дробной части числа.
     */
    I128 mNominator {0};

    /**
     * @brief Измененный знаменатель. В процессе операций иногда требуется изменить знаменатель.
     * Если значение -1, то знаменатель не изменился.
     * Значение по умолчанию равно нулю для отработки NaN.
     */
    I128 mChangedDenominator {0};

    /**
     * @brief Строковое представление числа.
     */
    Vector128 mStringRepresentation;

    /**
     * @brief Преобразовать компоненты Decimal в строковое представление числа.
     */
    void TransformToString() {
        if (IsOverflowed()) {
            mStringRepresentation = "inf";
            return;
        }
        if (IsNotANumber()) {
            mStringRepresentation = "";
            return;
        }
        mChangedDenominator = mChangedDenominator == -I128{1} ? global.mDenominator : mChangedDenominator;
        // Сократим общий множитель.
        auto gcd = u128::utils::gcd(mNominator.unsigned_part(), mChangedDenominator.unsigned_part());
        if (!mNominator.is_zero() && gcd > I128{1}) {
            mNominator = (mNominator / gcd).first;
            mChangedDenominator = (mChangedDenominator / gcd).first;
        }
        auto r = mInteger;
        const int the_sign = IsNegative();
        // Выделим целую часть при необходимости.
        if (mNominator.abs() >= mChangedDenominator) {
            const auto& [tmp, remainder] = mNominator / mChangedDenominator;
            r = the_sign == 0 ? r + tmp : r - tmp;
            if (r.is_overflow()) {
                mStringRepresentation = "inf";
                return;
            }
            if (mNominator.is_nonegative()) {
                const auto& res = mNominator - mChangedDenominator * tmp;
                mNominator = res;
            } else {
                const auto& res = mNominator + mChangedDenominator * tmp;
                mNominator = res;
            }
        }
        // Пересчитаем числитель и знаменатель к эталонным.
        I128 fraction = mNominator.is_negative() ? -mNominator : mNominator;
        const auto& etalon_denominator = global.mDenominator;
        if (etalon_denominator != mChangedDenominator) {
            fraction = fraction * etalon_denominator;
            if (!fraction.is_singular())
                std::tie(fraction, std::ignore) = fraction / mChangedDenominator;
        }
        if (fraction.is_singular()) { // Улучшаем точность дробной части.
            // Может возникнуть, например, когда делим два больших сопоставимых числа.
            fraction = mNominator.is_negative() ? -mNominator : mNominator;
            if (etalon_denominator < mChangedDenominator) {
                const auto& scale = (mChangedDenominator / etalon_denominator).first;
                fraction = (fraction / scale).first;
            } else
            if (etalon_denominator > mChangedDenominator && mChangedDenominator.is_positive()) {
                const auto& [scale, rem] = etalon_denominator / mChangedDenominator;
                fraction = fraction * scale + ((rem * fraction) / mChangedDenominator).first;
            }
        }
        // Восстанавливаем эталонные числитель и знаменатель.
        mNominator = mNominator.is_negative() ? -fraction : fraction;
        mChangedDenominator = global.mDenominator;
        //
        const int separator_length = global.INTERNAL_WIDTH < 1 ? 0 : 1;
        const auto& r_len = u128::utils::num_of_digits(r.unsigned_part());
        const int required_length = (r_len + separator_length + global.INTERNAL_WIDTH) + (the_sign != 0 ? 1 : 0);
        // Целая часть, разделитель, дробная часть (precision), знак.
        assert(required_length <= Vector128::MaxSize());
        assert(required_length > 0);
        mStringRepresentation.Resize(required_length);
        mStringRepresentation[0] = the_sign != 0 ? chars::minus_sign : mStringRepresentation[0];
        if (r.is_zero())
            mStringRepresentation[required_length - global.INTERNAL_WIDTH - 1 - separator_length] = chars::zero;
        r = r.abs();
        if (r.is_overflow()) {
            mStringRepresentation = "inf";
            return;
        }

        U128 ru = r.unsigned_part();
        const U128 divisor_10{10ull};

        for (int i = 0; ru != U128{0}; i++) {
            U128 remainder;
            // Передаем указатель &remainder в третий аргумент.
            // Функция запишет туда остаток, а вернет частное.
            U128 quotient = U128::divide<true, true>(ru, divisor_10, &remainder);

            // Используем публичный метод .low() для получения индекса символа
            mStringRepresentation[required_length - global.INTERNAL_WIDTH - 1 - separator_length - i]
                = DIGITS[remainder.low()];
            ru = quotient;
        }

        if (separator_length > 0)
            mStringRepresentation[required_length - 1 - global.INTERNAL_WIDTH] = chars::separator;

        U128 fraction_u = fraction.unsigned_part();
        for (int i = 0; i < global.INTERNAL_WIDTH; i++) {
            U128 remainder;
            U128 quotient = U128::divide<true, true>(fraction_u, divisor_10, &remainder);

            mStringRepresentation[required_length - 1 - i] = DIGITS[remainder.low()];
            fraction_u = quotient;
        }
    }

    /**
     * @brief Преобразовать строковое представление числа в компоненты Decimal.
     */
    void TransformToDecimal()
    {
        mInteger = I128{0};
        mNominator = I128{0};
        mChangedDenominator = I128{0};

        const std::string_view input = mStringRepresentation.GetStringView();
        if (input.empty()) {
            return; // NaN
        }
        if (input == "inf") {
            mInteger = -I128{1};
            mNominator = -I128{1};
            return;
        }

        size_t index = 0;
        bool negative = false;
        if (input[index] == chars::minus_sign) {
            negative = true;
            ++index;
        } else if (input[index] == '+') {
            ++index;
        }

        const U128 max_value = U128::max();
        const U128 ten{10};
        U128 accum_integer{0};
        size_t integer_digits = 0;
        bool is_overflow = false;

        while (index < input.size() && input[index] >= '0' && input[index] <= '9') {
            const U128 digit{static_cast<uint64_t>(input[index] - '0')};
            // Проверка до умножения: accum * 10 + digit не должно выйти за 2^128 - 1.
            if (accum_integer > (max_value - digit) / ten) {
                is_overflow = true;
                break;
            }
            accum_integer = accum_integer * ten + digit;
            ++index;
            ++integer_digits;
        }

        if (is_overflow) {
            mInteger = -I128{1};
            mNominator = -I128{1};
            mStringRepresentation = "inf";
            return;
        }

        bool has_separator = false;
        if (index < input.size() &&
            (input[index] == chars::separator || input[index] == chars::alternative_separator)) {
            has_separator = true;
            ++index;
        }

        // Без целой части допустима только дробь вида ",5" или ".5".
        if (integer_digits == 0 &&
            !(has_separator && index < input.size() && input[index] >= '0' && input[index] <= '9')) {
            return; // NaN
        }

        U128 accum_nominator{0};
        int fraction_digits = 0;
        while (index < input.size() && input[index] >= '0' && input[index] <= '9') {
            if (fraction_digits < global.INTERNAL_WIDTH) {
                accum_nominator = accum_nominator * ten
                                  + U128{static_cast<uint64_t>(input[index] - '0')};
                ++fraction_digits;
            }
            ++index;
        }

        // Любые символы кроме цифр (включая второй разделитель) делают ввод не числом.
        if (index != input.size()) {
            mInteger = I128{0};
            mNominator = I128{0};
            mChangedDenominator = I128{0};
            return;
        }

        while (fraction_digits < global.INTERNAL_WIDTH) {
            accum_nominator = accum_nominator * ten;
            ++fraction_digits;
        }

        mInteger = I128{accum_integer, false};
        if (negative) {
            mInteger = -mInteger;
        }
        mNominator = I128{accum_nominator, false};
        if (negative && mInteger.is_zero()) {
            mNominator = -mNominator;
        }
        mChangedDenominator = global.mDenominator;
    }

public:
    explicit Decimal() {
        TransformToString();
    }

    Decimal operator-() const {
        Decimal result = *this;
        if (result.IsNotANumber() || result.IsOverflowed()) return result;
        if (result.mInteger.is_zero()) {
            result.mNominator = -result.mNominator;
        } else {
            result.mInteger = -result.mInteger;
        }
        result.TransformToString();
        return result;
    }

    static constexpr int GetInternalWidth() {
        return _Static::INTERNAL_WIDTH;
    }

    /**
     * @brief Получить строковое представление с заданным числом знаков после запятой.
     * @param display_width Количество знаков после запятой (от 0 до 18).
     * @param mode Режим округления отбрасываемой части.
     */
    std::string ToFormattedString(int display_width,
                                  RoundingMode mode = RoundingMode::HALF_UP) const {
        std::string_view full = mStringRepresentation.GetStringView();
        if (full == "inf" || full.empty() || full == "nan") return std::string(full);

        const bool negative = full.front() == chars::minus_sign;
        if (negative) {
            full.remove_prefix(1);
        }

        const auto sep_pos = full.find_first_of(".,");
        if (sep_pos == std::string_view::npos) return std::string(mStringRepresentation.GetStringView());

        const int width = display_width > 0 ? display_width : 0;
        std::string integer_part(full.substr(0, sep_pos));
        const std::string_view source_fraction = full.substr(sep_pos + 1);
        if (integer_part.empty()) {
            integer_part = "0";
        }

        std::string fraction_part;
        bool has_tail = false;
        std::string_view tail;
        bool need_round_up = false;

        if (width > 0) {
            const size_t width_size = static_cast<size_t>(width);
            if (source_fraction.size() <= width_size) {
                fraction_part.assign(source_fraction);
                fraction_part.append(width_size - source_fraction.size(), '0');
            } else {
                fraction_part.assign(source_fraction.substr(0, width_size));
                tail = source_fraction.substr(width_size);
                has_tail = true;
            }
        } else if (!source_fraction.empty()) {
            tail = source_fraction;
            has_tail = true;
        }

        if (has_tail) {
            switch (mode) {
            case RoundingMode::TRUNCATE:
                need_round_up = false;
                break;
            case RoundingMode::UP:
                need_round_up =
                    tail.find_first_not_of('0') != std::string_view::npos;
                break;
            case RoundingMode::HALF_UP:
            default:
                need_round_up = !tail.empty() && tail.front() >= '5';
                break;
            }
        }

        if (need_round_up) {
            std::string digits = integer_part + fraction_part;
            int idx = static_cast<int>(digits.size()) - 1;
            bool carry = true;
            while (idx >= 0 && carry) {
                if (digits[idx] == '9') {
                    digits[idx] = '0';
                    --idx;
                } else {
                    ++digits[idx];
                    carry = false;
                }
            }
            if (carry) {
                digits.insert(digits.begin(), '1');
            }

            const size_t width_size = static_cast<size_t>(width);
            if (width_size == 0) {
                integer_part = digits;
                fraction_part.clear();
            } else {
                integer_part = digits.substr(0, digits.size() - width_size);
                fraction_part = digits.substr(digits.size() - width_size);
            }
        }

        // Не показываем знак у нуля, полученного после округления (например, -0,4 -> 0).
        const bool integer_is_zero = integer_part.find_first_not_of('0') == std::string::npos;
        const bool fraction_is_zero =
            fraction_part.find_first_not_of('0') == std::string::npos;
        const bool is_zero = integer_is_zero && (width == 0 || fraction_is_zero);

        std::string res;
        res.reserve(integer_part.size() + fraction_part.size() + 2);
        if (negative && !is_zero) {
            res.push_back(chars::minus_sign);
        }
        res += integer_part;
        if (width > 0) {
            res.push_back(chars::separator);
            res += fraction_part;
        }
        return res;
    }

    /**
     * @brief Установить ноль.
     */
    void SetZero() {
        SetDecimal(I128{0}, I128{0}, global.mDenominator);
    }

    /**
     * @brief Установить NaN.
     */
    void SetNotANumber() {
        SetDecimal(I128{0}, I128{0}, I128{0});
    }

    /**
     * @brief Установить Inf.
     */
    void SetInfinity() {
        SetDecimal(-I128{1}, -I128{1});
    }

    /**
     * @brief Установить Decimal число покомпонентно.
     * @param integer Целая часть
     * @param nominator Числитель дробной части.
     * @param denominator Знаменатель дробной части.
     */
    void SetDecimal(I128 integer, I128 nominator, I128 denominator = -I128{1}) {
        mInteger = integer;
        mNominator = nominator;
        mChangedDenominator = denominator;
        // Сделать прямое-обратное преобразования для формирования знаменателя 10^width.
        TransformToString();
        TransformToDecimal();
    }

    /**
     * @brief Прямая установка компонент без обратного парсинга из строки.
     */
    void SetRawDecimal(I128 integer, I128 nominator) {
        mInteger = integer;
        mNominator = nominator;
        mChangedDenominator = global.mDenominator;
        TransformToString();
    }

    /**
     * @brief Число целое.
     * @return Да/нет.
     */
    bool IsInteger() const {
        return mNominator.is_zero() && mChangedDenominator.is_positive();
    }

    /**
     * @brief Произошло переполнение при выполнении операции.
     * @return Да/нет.
     */
    bool IsOverflowed() const {
        return (mInteger.is_negative() && mNominator.is_negative()) ||
               (mInteger.is_overflow() || mNominator.is_overflow());
    }

    /**
     * @brief Не является числом.
     * @return Да/нет.
     */
    bool IsNotANumber() const {
        return (mInteger.is_zero() && mNominator.is_zero() && mChangedDenominator.is_zero()) ||
               (mInteger.is_nan() || mNominator.is_nan());
    }

    /**
     * @brief Число отрицательное в узком (сильном) смысле.
     * Здесь число по модулю не меньше единицы и знак хранится в целой части.
     * @return Да/нет.
     */
    bool IsStrongNegative() const {
        return mInteger.is_negative() && mNominator.is_nonegative() && mChangedDenominator.is_positive();
    }

    /**
     * @brief Число отрицательное в широком (слабом) смысле.
     * Здесь число по модулю меньше единице и знак хранится в числителе.
     * @return Да/нет.
     */
    bool IsWeakNegative() const {
        return mInteger.is_zero() && mNominator.is_negative() && mChangedDenominator.is_positive();
    }

    /**
     * @brief Число отрицательное.
     * @return Да/нет.
     */
    bool IsNegative() const {
        return IsStrongNegative() || IsWeakNegative();
    }

    /**
     * @brief Число есть ноль.
     * @return Да/нет.
     */
    bool IsZero() const {
        return mInteger.is_zero() && mNominator.is_zero() && mChangedDenominator.is_positive();
    }

    auto ValueAsStringView() const {
        return mStringRepresentation.GetStringView();
    }

    auto IntegerPart() const {
        return mInteger;
    }

    auto Nominator() const {
        return mNominator;
    }

    static auto Denominator() {
        return global.mDenominator;
    }

    Decimal Abs() const {
        Decimal result = *this;
        if (result.IsNegative()) {
            result = -result;
        }
        return result;
    }

    /**
     * @brief Установить строковое представление числа.
     * @param str Строковое представление числа.
     */
    void SetStringRepresentation(const std::string& str) {
        mStringRepresentation = str;
        TransformToDecimal();
        TransformToString();
    }

    /**
     * @brief operator ==
     * @param other
     * @return
     */
    bool operator==(const Decimal& other) const {
        const bool lhs_overflow = IsOverflowed();
        const bool rhs_overflow = other.IsOverflowed();
        if (lhs_overflow || rhs_overflow) {
            return lhs_overflow && rhs_overflow;
        }
        const bool lhs_nan = IsNotANumber();
        const bool rhs_nan = other.IsNotANumber();
        if (lhs_nan || rhs_nan) {
            return lhs_nan && rhs_nan;
        }
        return mInteger == other.mInteger &&
               mNominator == other.mNominator &&
               mChangedDenominator == other.mChangedDenominator;
    }

    /**
     * @brief operator <
     * @param other
     * @return
     */
    bool operator<(const Decimal& other) const {
        const bool neg1 = IsNegative();
        const bool neg2 = other.IsNegative();
        if (neg1 != neg2) {
            // Отрицательное число всегда меньше неотрицательного.
            return neg1;
        }
        // Сравниваем модули: сначала по целой части, затем по числителю.
        const I128 mag1_int = mInteger.abs();
        const I128 mag1_nom = mNominator.abs();
        const I128 mag2_int = other.mInteger.abs();
        const I128 mag2_nom = other.mNominator.abs();
        bool mag_less;
        bool mag_equal;
        if (mag1_int != mag2_int) {
            mag_less = mag1_int < mag2_int;
            mag_equal = false;
        } else {
            mag_less = mag1_nom < mag2_nom;
            mag_equal = (mag1_nom == mag2_nom);
        }
        // Для отрицательных чисел больший модуль означает меньшее значение.
        return neg1 ? (!mag_less && !mag_equal) : mag_less;
    }

    bool operator>(const Decimal& other) const { return other < *this; }
    bool operator<=(const Decimal& other) const { return !(*this > other); }
    bool operator>=(const Decimal& other) const { return !(*this < other); }
    bool operator!=(const Decimal& other) const { return !(*this == other); }

    /**
     * @brief Оператор сложения двух чисел.
     * @param other Второй операнд.
     * @return Результат сложения двух чисел.
     */
    Decimal operator+(const Decimal& other) const {
        Decimal result;
        if (other.IsOverflowed() || this->IsOverflowed()) {
            result.SetInfinity();
            return result;
        }
        if (other.IsNotANumber() || this->IsNotANumber()) {
            result.SetNotANumber();
            return result;
        }
        const int neg1 = IsNegative();
        const int neg2 = other.IsNegative();
        auto tmp_integer_part = mInteger + other.mInteger;
        auto tmp_nominator = mNominator + other.mNominator;
        bool is_overflow1 = tmp_integer_part.is_overflow();
        bool is_overflow2 = tmp_nominator.is_overflow();
        if (is_overflow1 || is_overflow2) {
            result.SetInfinity();
            return result;
        }
        auto sum = tmp_integer_part;
        auto f = mNominator.abs() + other.mNominator.abs();
        const bool have_differ_signs = neg1 ^ neg2;
        if (neg1 && !neg2) {
            f = -mNominator.abs() + other.mNominator.abs();
        }
        if (!neg1 && neg2) {
            f = mNominator.abs() - other.mNominator.abs();
        }
        if (have_differ_signs) {
            if (f.is_negative() && sum.is_negative()) {
                f = -f;
            } else
                if (f.is_negative() && sum.is_positive()) {
                    f += global.mDenominator;
                    sum -= 1;
                } else
                    if (f.is_positive() && sum.is_negative()) {
                        f -= global.mDenominator;
                        sum += 1;
                        if (!sum.is_zero()) {
                            f = f.abs();
                        }
                    }
        }
        if (neg1 && neg2) {
            if (sum.is_zero()) {
                f = -f;
            }
        }
        result.SetDecimal(sum, f);
        return result;
    }

    Decimal operator-(const Decimal& other) const {
        Decimal res;
        res.SetDecimal(-other.mInteger, other.mInteger.is_zero() ? -other.mNominator : other.mNominator);
        return res + *this;
    }

    /**
     * @brief Оператор сложения с целым числом.
     * @param other Целое число.
     * @return Результат сложения, this + other, с точностью width.
     */
    Decimal operator+(const I128& other) const {
        Decimal N; N.SetDecimal( other, I128{0});
        return *this + N;
    }

    /**
     * @brief Оператор вычитания целого числа.
     * @param other Целое число.
     * @return Результат вычитания, this - other, с точностью width.
     */
    Decimal operator-(const I128& other) const {
        Decimal N; N.SetDecimal( other, I128{0} );
        return *this - N;
    }

    /**
     * @brief Оператор умножения двух чисел.
     * @param other Второй операнд.
     * @return Результат умножения двух чисел.
     */
    Decimal operator*(const Decimal& other) const {
        Decimal result;
        if (other.IsOverflowed() || this->IsOverflowed()) {
            result.SetInfinity();
            return result;
        }
        if (other.IsNotANumber() || this->IsNotANumber()) {
            result.SetNotANumber();
            return result;
        }
        auto integer_part = mInteger * other.mInteger;
        if (integer_part.is_overflow()) {
            result.SetInfinity();
            return result;
        }
        const bool all_integers = mNominator.is_zero() && other.mNominator.is_zero();
        auto fraction_part = integer_part * u64{0};
        if (all_integers) {
            result.SetDecimal(integer_part, fraction_part);
            return result;
        }
        const bool neg1 = IsNegative();
        const bool neg2 = other.IsNegative();
        const bool left_integer = mNominator.is_zero() && !other.mNominator.is_zero();
        if (left_integer) {
            const auto A = mInteger.abs() * other.mNominator.abs();
            if (A.is_overflow()) {
                Decimal N; N.SetDecimal( mInteger, I128{0} ); // Через Decimal вычисляется точно.
                Decimal M; M.SetDecimal( global.mDenominator, I128{0} );
                Decimal P; P.SetDecimal( other.mNominator, I128{0} );
                N = N / M;
                N = N * P;
                result.SetDecimal(integer_part, I128{0});
                result = result + N;
                return result;
            }
            const auto& [tmp, remainder] = A / global.mDenominator;
            integer_part += (neg1 ^ neg2) ? -tmp : tmp;
            fraction_part = A - tmp * global.mDenominator;
            if (neg1 ^ neg2) {
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
            result.SetDecimal(integer_part, fraction_part);
            return result;
        }
        const bool right_integer = !mNominator.is_zero() && other.mNominator.is_zero();
        if (right_integer) {
            const auto& A = mNominator.abs() * other.mInteger.abs();
            if (A.is_overflow()) {
                Decimal N; N.SetDecimal( other.mInteger, I128{0} ); // Через Decimal вычисляется точно.
                Decimal M; M.SetDecimal( global.mDenominator, I128{0} );
                Decimal P; P.SetDecimal( mNominator, I128{0} );
                N = N / M;
                N = N * P;
                result.SetDecimal(integer_part, I128{0});
                result = result + N;
                return result;
            }
            const auto& [tmp, remainder] = A / global.mDenominator;
            integer_part += (neg1 ^ neg2) ? -tmp : tmp;
            fraction_part = A - tmp * global.mDenominator;
            if (neg1 ^ neg2) {
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
            result.SetDecimal(integer_part, fraction_part);
            return result;
        }
        // Оба дробные, и хотя бы один из них имеет ненулевую целую часть.
        if ((!right_integer && !left_integer) && (!this->mInteger.is_zero() || !other.mInteger.is_zero())) {
            if (this->mInteger.abs() >= other.mInteger.abs()) {
                Decimal N; N.SetDecimal(this->mInteger, I128{0});
                result = N * other;
                Decimal M; M.SetDecimal(I128{0}, (this->mInteger.is_negative() ? -this->mNominator : this->mNominator));
                result = result + M * other;
                return result;
            } else {
                Decimal N; N.SetDecimal(other.mInteger, I128{0});
                result = N * (*this);
                Decimal M; M.SetDecimal(I128{0}, (other.mInteger.is_negative() ? -other.mNominator : other.mNominator));
                result = result + M * (*this);
                return result;
            }
        }
        if (!neg1 && !neg2) {
            const auto A = mInteger*other.mNominator + mNominator*other.mInteger + ((mNominator*other.mNominator)/global.mDenominator).first;
            if (A.is_overflow()) {
                result.SetInfinity();
                return result;
            }
            const auto& [tmp, remainder] = A / global.mDenominator;
            integer_part += tmp;
            // fraction_part = A - tmp * global.mDenominator;
            fraction_part = remainder;
        }
        if (neg1 && neg2) {
            const int neg1_strong = IsStrongNegative();
            const int neg2_strong = other.IsStrongNegative();
            const int neg1_weak = IsWeakNegative();
            const int neg2_weak = other.IsWeakNegative();
            if (neg1_strong && neg2_strong) {
                const auto& A = mInteger.abs()*other.mNominator + other.mInteger.abs()*mNominator + ((mNominator*other.mNominator)/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto& [tmp, remainder] = A / global.mDenominator;
                integer_part += tmp;
                // fraction_part = A - tmp * global.mDenominator;
                fraction_part = remainder;

            }
            if (neg1_weak && neg2_strong) {
                const auto& A = other.mInteger.abs()*mNominator.abs() + ((mNominator.abs()*other.mNominator)/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto [tmp, remainder] = A / global.mDenominator;
                integer_part += tmp;
                // fraction_part = A - tmp * global.mDenominator;
                fraction_part = remainder;
            }
            if (neg1_strong && neg2_weak) {
                const auto& A = mInteger.abs()*other.mNominator.abs() + ((mNominator*other.mNominator.abs())/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto [tmp, remainder] = A / global.mDenominator;
                integer_part += tmp;
                // fraction_part = A - tmp * global.mDenominator;
                fraction_part = remainder;
            }
            if (neg1_weak && neg2_weak) {
                const auto& [A, remainder] = (mNominator.abs()*other.mNominator.abs())/global.mDenominator;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto& [tmp, remainder2] = A / global.mDenominator;
                integer_part += tmp;
                // fraction_part = A - tmp * global.mDenominator;
                fraction_part = remainder2;
            }
        }
        if (neg1 && !neg2) {
            const int neg1_strong = IsStrongNegative();
            const int neg1_weak = IsWeakNegative();
            if (neg1_strong) {
                const auto& A = mInteger.abs()*other.mNominator + other.mInteger*mNominator + ((mNominator*other.mNominator)/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto& [tmp, remainder] = A / global.mDenominator;
                integer_part = integer_part.abs() + tmp;
                fraction_part = A - tmp * global.mDenominator;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
            if (neg1_weak) {
                const auto& A = other.mInteger*mNominator.abs() + ((mNominator.abs()*other.mNominator)/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto& [tmp, remainder] = A / global.mDenominator;
                integer_part = tmp;
                fraction_part = A - tmp * global.mDenominator;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
        }
        if (!neg1 && neg2) {
            const int neg2_strong = other.IsStrongNegative();
            const int neg2_weak = other.IsWeakNegative();
            if (neg2_strong) {
                const auto& A = mInteger*other.mNominator + other.mInteger.abs()*mNominator + ((mNominator*other.mNominator)/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto& [tmp, remainder] = A / global.mDenominator;
                integer_part = integer_part.abs() + tmp;
                fraction_part = A - tmp * global.mDenominator;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
            if (neg2_weak) {
                const auto& A = mInteger*other.mNominator.abs() + ((mNominator*other.mNominator.abs())/global.mDenominator).first;
                if (A.is_overflow()) {
                    result.SetInfinity();
                    return result;
                }
                const auto& [tmp, remainder] = A / global.mDenominator;
                integer_part = tmp;
                fraction_part = A - tmp * global.mDenominator;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
        }
        result.SetDecimal(integer_part, fraction_part);
        return result;
    }

    /**
     * @brief Оператор деления двух чисел.
     * @param other Делитель.
     * @return Результат деления двух чисел, this / other, с точностью width.
     */
    Decimal operator/(const Decimal& other) const {
        Decimal result;
        if (IsNotANumber() || other.IsNotANumber()) {
            result.SetNotANumber();
            return result;
        }
        if (other.IsZero()) {
            if (this->IsZero()) {
                result.SetNotANumber();
            } else {
                result.SetInfinity();
            }
            return result;
        }
        if (other.IsOverflowed()) {
            if (this->IsOverflowed()) {
                result.SetNotANumber();
            } else {
                result.SetZero();
            }
            return result;
        }
        if (this->IsOverflowed()) {
            result.SetInfinity();
            return result;
        }
        const bool neg1 = IsNegative();
        const bool neg2 = other.IsNegative();
        const bool all_integers = mNominator.is_zero() && other.mNominator.is_zero();
        if (all_integers) {
            const auto& A = mInteger.abs();
            const auto& B = other.mInteger.abs();
            auto [integer_part, remainder] = A / B;
            auto fraction_part = A - integer_part * B;
            if (neg1 ^ neg2) {
                integer_part = integer_part.is_zero() ? integer_part : -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
            result.SetDecimal(integer_part, fraction_part, B);
            return result;
        }
        const bool denominator_is_integer = other.mNominator.is_zero() && !other.mInteger.is_zero();
        if (denominator_is_integer) {
            const auto& A = mInteger.abs();
            const auto& B = other.mInteger.abs();
            const auto& [div_part, remainder] = A / B;
            const auto& mod_part = A - div_part * B;
            auto integer_part = div_part + (mod_part / B).first;
            auto [fraction_part, remainder2] = (mNominator.abs() + mod_part * global.mDenominator) / B;
            if (neg1 ^ neg2) {
                integer_part = integer_part.is_zero() ? integer_part : -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
            }
            result.SetDecimal(integer_part, fraction_part);
            return result;
        }
        const bool nominator_has_integer = !mInteger.is_zero();
        if (nominator_has_integer) {
            const I128& tmp = mInteger.abs() * global.mDenominator + mNominator.abs();
            if (tmp.is_overflow()) {
                Decimal N; N.SetDecimal( mInteger, mNominator );
                const bool sign = other.IsNegative();
                const auto& D = other.mNominator.abs() + global.mDenominator*other.mInteger.abs();
                Decimal M; M.SetDecimal( sign ? -D : D, I128{0} );
                Decimal P; P.SetDecimal(global.mDenominator, I128{0} );
                const auto old_N = N;
                N = N / M; // Точность теряется, вычисляем ошибку E.
                const auto& E = old_N - N * M;
                N = N * P;
                result = N + ((E * P) / M);
                return result;
            }
        }
        if (!neg1 && !neg2) {
            const auto& A = mInteger * global.mDenominator + mNominator;
            const auto& B = other.mInteger * global.mDenominator + other.mNominator;
            const auto& [integer_part, remainder] = A / B;
            const auto& fraction_part = A - integer_part * B;
            result.SetDecimal(integer_part, fraction_part, B);
        }
        if (neg1 && neg2) {
            const int neg1_strong = IsStrongNegative();
            const int neg2_strong = other.IsStrongNegative();
            const int neg1_weak = IsWeakNegative();
            const int neg2_weak = other.IsWeakNegative();
            if (neg1_strong && neg2_strong) {
                const auto& A = mInteger.abs() * global.mDenominator + mNominator;
                const auto& B = other.mInteger.abs() * global.mDenominator + other.mNominator;
                const auto& [integer_part, remainder] = A / B;
                const auto& fraction_part = A - integer_part * B;
                result.SetDecimal(integer_part, fraction_part, B);
            }
            if (neg1_weak && neg2_weak) {
                auto [integer_part, remainder] = mNominator / other.mNominator;
                const auto& A = mNominator.abs();
                const auto& B = other.mNominator.abs();
                const auto& [div_part, remainder2] = A / B;
                const auto& fraction_part = A - div_part * B;
                result.SetDecimal(integer_part, fraction_part, B);
            }
            if (neg1_strong && neg2_weak) {
                const auto A = mInteger.abs() * global.mDenominator + mNominator;
                const auto B = other.mNominator.abs();
                auto [integer_part, remainder] = A / B;
                auto fraction_part = A - integer_part * B;
                result.SetDecimal(integer_part, fraction_part, B);
            }
            if (neg1_weak && neg2_strong) {
                const auto& A = mNominator.abs();
                const auto& B = other.mInteger.abs() * global.mDenominator + other.mNominator;
                const auto& [integer_part, remainder] = A / B;
                const auto& fraction_part = A - integer_part * B;
                result.SetDecimal(integer_part, fraction_part, B);
            }
        }
        if (neg1 && !neg2) {
            const int neg1_strong = IsStrongNegative();
            const int neg1_weak = IsWeakNegative();
            if (neg1_strong) {
                const auto& A = mInteger.abs() * global.mDenominator + mNominator;
                const auto& B = other.mInteger * global.mDenominator + other.mNominator;
                auto [integer_part, remainder] = A / B;
                auto fraction_part = A - integer_part * B;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
                result.SetDecimal(integer_part, fraction_part, B);
            }
            if (neg1_weak) {
                const auto& A = mNominator.abs();
                const auto& B = other.mInteger * global.mDenominator + other.mNominator;
                auto [integer_part, remainder] = A / B;
                auto fraction_part = A - integer_part * B;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
                result.SetDecimal(integer_part, fraction_part, B);
            }
        }
        if (!neg1 && neg2) {
            const int neg2_strong = other.IsStrongNegative();
            const int neg2_weak = other.IsWeakNegative();
            if (neg2_strong) {
                const auto& A = mInteger * global.mDenominator + mNominator;
                const auto& B = other.mInteger.abs() * global.mDenominator + other.mNominator;
                auto [integer_part, remainder] = A / B;
                auto fraction_part = A - integer_part * B;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
                result.SetDecimal(integer_part, fraction_part, B);
            }
            if (neg2_weak) {
                const auto& A = mInteger * global.mDenominator + mNominator;
                const auto& B = other.mNominator.abs();
                auto [integer_part, remainder] = A / B;
                auto fraction_part = A - integer_part * B;
                integer_part = -integer_part;
                fraction_part = integer_part.is_zero() ? -fraction_part : fraction_part;
                result.SetDecimal(integer_part, fraction_part, B);
            }
        }
        return result;
    }

    /**
     * @brief Оператор деления на целое число.
     * @param other Делитель.
     * @return Результат деления двух чисел, this / other, с точностью width.
     */
    Decimal operator/(const I128& other) const {
        Decimal N; N.SetDecimal( other, I128{0} );
        return *this / N;
    }

    // "Плюшки"

    /**
     * @brief Округление до ближайшего целого (half away from zero).
     */
    Decimal Round() const {
        if (IsNotANumber() || IsOverflowed()) return *this;
        if (IsInteger()) return *this;

        Decimal result = *this;
        I128 abs_nom = mNominator.abs();
        I128 denom = global.mDenominator;

        // Проверяем условие: abs_nom / denom >= 0.5 <=> 2 * abs_nom >= denom
        I128 double_nom = abs_nom * 2ull;
        bool round_up = false;

        if (!double_nom.is_overflow()) {
            round_up = (double_nom >= denom);
        } else {
            // Если произошло переполнение при умножении на 2
            round_up = (abs_nom >= (denom / 2ull).first);
        }

        I128 new_int = mInteger;
        if (round_up) {
            if (IsNegative()) {
                new_int -= I128{1};
            } else {
                new_int += I128{1};
            }
        }

        result.SetDecimal(new_int, I128{0});
        return result;
    }

    /**
     * @brief Схлопывает цепочки девяток в дробной части, включая случаи с шумом на конце
     * (например, 344,999999999999999629 -> 345,000...).
     */
    Decimal FixNines() const {
        if (IsNotANumber() || IsOverflowed()) return *this;
        if (IsInteger()) return *this;

        std::string s(mStringRepresentation.GetStringView());
        auto sep_pos = s.find_first_of(".,");
        if (sep_pos == std::string::npos) return *this;

        // 1. Отрезаем нули внутреннего заполнителя на конце
        int end_idx = static_cast<int>(s.size()) - 1;
        while (end_idx > static_cast<int>(sep_pos) && s[end_idx] == '0') {
            end_idx--;
        }

        // 2. Ищем длинную цепочку девяток с конца, допуская шум после нее.
        //    Длина шума не фиксирована: она не может превышать длину самой
        //    цепочки, иначе уже нельзя отличить "машинный хвост" от
        //    значащей части числа (например, 0,999983616 -> 1 - нельзя).
        int best_nine_start = -1; // индекс символа ПЕРЕД первой девяткой
        int best_nine_count = 0;

        // Перебираем возможную длину шума от 0 до начала дробной части
        for (int noise_len = 0; end_idx - noise_len > static_cast<int>(sep_pos); ++noise_len) {
            int cur = end_idx - noise_len;
            if (s[cur] != '9') continue;

            int count = 0;
            while (cur > static_cast<int>(sep_pos) && s[cur] == '9') {
                count++;
                cur--;
            }
            // Значимая цепочка: минимум 3 девятки подряд и длиннее шума.
            if (count >= 3 && count > noise_len && count > best_nine_count) {
                best_nine_count = count;
                best_nine_start = cur;
            }
        }

        if (best_nine_count < 3 || best_nine_start < 0) {
            return *this;
        }

        // 3. Отрезаем всё, начиная с девяток и до конца
        std::string trimmed = s.substr(0, best_nine_start + 1);

        if (!trimmed.empty() && (trimmed.back() == ',' || trimmed.back() == '.')) {
            trimmed.pop_back();
        }

        // 4. Каскадное прибавление единицы
        bool carry = true;
        int idx = static_cast<int>(trimmed.size()) - 1;

        while (idx >= 0 && carry) {
            if (trimmed[idx] == ',' || trimmed[idx] == '.') {
                idx--;
                continue;
            }
            if (trimmed[idx] == '-') {
                break;
            }

            if (trimmed[idx] == '9') {
                trimmed[idx] = '0';
                carry = true;
                idx--;
            } else {
                trimmed[idx]++;
                carry = false;
            }
        }

        if (carry) {
            if (trimmed.empty()) {
                trimmed = "1";
            } else if (trimmed[0] == '-') {
                trimmed.insert(1, "1");
            } else {
                trimmed.insert(0, "1");
            }
        }

        Decimal res;
        res.SetStringRepresentation(trimmed);
            return res;
    }
};

inline Decimal Sqrt(Decimal x) {
    if (x.IsNotANumber() || x.IsOverflowed()) return x;
    if (x.IsZero()) return x;
    if (x.IsNegative()) {
        Decimal nan; nan.SetNotANumber();
        return nan;
    }

    U128 X_int = x.IntegerPart().abs().unsigned_part();
    U128 X_nom = x.Nominator().abs().unsigned_part();
    const U128 D = Decimal::Denominator().unsigned_part(); // 10^18

    // 1. Извлекаем целую часть корня
    U128 R0 = u128::utils::isqrt(X_int);
    U128 Rem = X_int - (R0 * R0);

    // 2. Полный масштабированный остаток (Rem * 10^18 + X_nom) * 10^18
    U256 rem_scaled = U256::mult_ext(Rem, D) + U256(X_nom);
    U256 rem_x_D = rem_scaled * U256(D);
    U256 two_R0_D = U256::mult_ext(R0 << 1, D);

    // 3. Бинарный поиск числителя frac (от 0 до 10^18 - 1) за фиксированные 60 шагов
    // Ищем максимальное frac такое, что: (two_R0_D + frac) * frac <= rem_x_D
    U128 frac_low(0);
    U128 frac_high = D - U128(1); // максимум 10^18 - 1
    U128 final_nom(0);

    while (frac_low <= frac_high) {
        U128 mid = (frac_low + frac_high) >> 1;
        U256 mid_256(mid);
        U256 test = (two_R0_D + mid_256) * mid_256;

        if (test <= rem_x_D) {
            final_nom = mid;
            frac_low = mid + U128(1);
        } else {
            if (mid == U128(0)) break;
            frac_high = mid - U128(1);
        }
    }

    Decimal result;
    result.SetRawDecimal(I128(R0, false), I128(final_nom, false));
        return result;
}

inline Decimal ln_inner(Decimal x) {
    if (x.IsNotANumber() || x.IsOverflowed()) return x;
    if (x.IsZero()) {
        // ln(0) не определён: возвращаем NaN, чтобы UI показал «Не число»,
        // а не «Переполнение».
        Decimal nan; nan.SetNotANumber();
        return nan;
    }

    // Логарифм отрицательного числа не определен (NaN)
    if (x.IsNegative()) {
        Decimal nan; nan.SetNotANumber();
        return nan;
    }

    Decimal one; one.SetDecimal(1, 0);
    Decimal zero; zero.SetDecimal(0, 0);

    if ((x - one).IsZero()) return zero;

    Decimal LN2; LN2.SetStringRepresentation("0.693147180559945309");
    Decimal two; two.SetDecimal(2, 0);

    // Правильные границы приведения
    Decimal upper_bound; upper_bound.SetStringRepresentation("1.414213562373095049"); // Sqrt(2)
    Decimal lower_bound; lower_bound.SetStringRepresentation("0.707106781186547524"); // 1/Sqrt(2)

    int k = 0;

    // Шаг 1: Грубое приведение к диапазону [1/sqrt(2), sqrt(2)]
    while (!(x - upper_bound).IsNegative()) {
        x = x / two;
        k++;
    }
    while ((x - lower_bound).IsNegative()) {
        x = x * two;
        k--;
    }

    // --- ТРЮК ДЛЯ ИТЕРАЦИИ ЧИСЕЛ МЕНЬШЕ 1 ---
    bool invert_sub_sum = false;
    if ((x - one).IsNegative()) {
        x = one / x;
        invert_sub_sum = true;
    }

    // Шаг 2: ИТЕРАЦИОННЫЙ ПРОЦЕСС БРЕЙДИ
    Decimal a = Sqrt(two);
    Decimal w = LN2 / two;
    Decimal sum; sum.SetDecimal(0, 0);

    // Условие !w.IsZero() зависит от точности вашего Decimal.
    // Если разрядов много, лучше итерировать фиксированное число раз (например, 60-100 итераций)
    while (!w.IsZero()) {
        if (!(x - a).IsNegative()) {
            x = x / a;
            sum = sum + w;
        }
        a = Sqrt(a);
        w = w / two;
    }

    // Шаг 3: Финальная сборка
    Decimal k_dec;
    if (k >= 0) {
        k_dec.SetDecimal(k, 0);
    } else {
        k_dec.SetDecimal(I128{static_cast<bignum::u128::u64>(-k), true}, 0);
    }

    if (invert_sub_sum) {
        return (k_dec * LN2) - sum;
    }

    return sum + (k_dec * LN2);
}

inline Decimal Ln(Decimal x) {
    return ln_inner(x);
}

inline Decimal exp_inner(Decimal x)
{
    if (x.IsNotANumber() || x.IsOverflowed()) return x;

    Decimal zero; zero.SetDecimal(0, 0);
    Decimal one; one.SetDecimal(1, 0);

    if (x.IsZero()) {
        return one;
    }

    Decimal LN2; LN2.SetStringRepresentation("0.693147180559945309");

    // 1. Обработка отрицательных чисел: exp(-x) = 1 / exp(x)
    if (x.IsNegative()) {
        const Decimal positive = exp_inner(-x);
        if (positive.IsNotANumber()) return positive;
        if (positive.IsOverflowed()) return zero; // exp(-большое) стремится к нулю
        return one / positive;
    }

    // exp(x) при x >= 89 заведомо больше максимального 128-битного целого.
    Decimal overflow_boundary; overflow_boundary.SetDecimal(89, 0);
    if (!(x < overflow_boundary)) {
        Decimal inf; inf.SetInfinity();
        return inf;
    }

    // 2. Выделяем целую часть k = floor(x / ln2)
    // Разделим x на ln2, чтобы понять, сколько степеней двойки нужно вынести
    Decimal k_dec = x / LN2;
    // Truncate / Floor (для положительного x это floor)
    k_dec.SetDecimal(k_dec.IntegerPart(), 0);

    if (k_dec.IntegerPart() >= I128{128}) {
        Decimal inf; inf.SetInfinity();
        return inf;
    }

    // Остаток r = x - k * ln2
    Decimal r = x - (k_dec * LN2);

    // 3. Вычисление exp(r) через ряд Тейлора: 1 + r + r^2/2! + r^3/3! + ...
    // N берется фиксированным под нужную точность (для 128 бит обычно 30-35)
    const int N = 35;
    Decimal sum = one;

    for (int i = N; i >= 1; i--) {
        Decimal count;
        count.SetDecimal(i, 0);
        // sum = 1 + (r / i) * sum;
        sum = one + (r * sum) / count;
    }

    // 4. Сборка результата: sum * 2^k
    // После проверки k_dec < 128 значение гарантированно помещается в int.
    const int k = static_cast<int>(k_dec.IntegerPart().unsigned_part().low());
    Decimal two; two.SetDecimal(2, 0);

    for (int i = 0; i < k; i++) {
        sum = sum * two;
        if (sum.IsOverflowed()) return sum;
    }

    return sum;
}

inline Decimal Exp(Decimal x) {
    return exp_inner(x);
}

inline Decimal pow_inner(Decimal x, Decimal y)
{
    Decimal one; one.SetDecimal(1, 0);
    Decimal zero; zero.SetDecimal(0, 0);

    if (x.IsNotANumber() || y.IsNotANumber()) {
        Decimal nan; nan.SetNotANumber();
        return nan;
    }
    if (x.IsOverflowed() || y.IsOverflowed()) {
        Decimal inf; inf.SetInfinity();
        return inf;
    }

    // x^0 = 1, включая 0^0.
    if (y.IsZero()) {
        return one;
    }
    if (x.IsZero()) {
        if (y.IsNegative()) {
            Decimal inf; inf.SetInfinity();
            return inf; // 0^(-n) = +бесконечность
        }
        return zero;
    }

    // Быстрое возведение в неотрицательную целую степень (двоичное возведение в квадрат).
    auto power_uint = [&](bignum::u128::U128 exponent) -> Decimal {
        Decimal base = x;
        Decimal result = one;
        while (exponent != 0) {
            if ((exponent & 1) != 0) {
                result = result * base;
                if (result.IsOverflowed()) return result;
            }
            exponent >>= 1;
            if (exponent != 0) {
                base = base * base;
                if (base.IsOverflowed()) return base;
            }
        }
        return result;
    };

    // Целая степень.
    if (y.IsInteger()) {
        const auto exponent = y.Abs().IntegerPart().unsigned_part();
        Decimal result = power_uint(exponent);
        if (y.IsNegative()) {
            if (result.IsOverflowed()) return zero;
            return one / result;
        }
        return result;
    }

    // Полуцелая степень (N.5): x^N * sqrt(x).
    Decimal two_dec; two_dec.SetDecimal(2, 0);
    Decimal double_y = y * two_dec;
    if (!double_y.IsOverflowed() && double_y.IsInteger()) {
        Decimal floor_y;
        floor_y.SetDecimal(y.IntegerPart(), 0);

        const auto exponent = floor_y.Abs().IntegerPart().unsigned_part();
        Decimal result_int = power_uint(exponent);
        if (!y.IsNegative() && result_int.IsOverflowed()) return result_int;
        if (y.IsNegative() && result_int.IsOverflowed()) return zero;

        Decimal root = Sqrt(x);
        if (root.IsNotANumber()) return root;
        result_int = result_int * root;

        if (!y.IsNegative() && result_int.IsOverflowed()) return result_int;
        if (y.IsNegative()) {
            if (result_int.IsOverflowed() || result_int.IsZero()) return zero;
            return one / result_int;
        }
        return result_int;
    }

    // Произвольная вещественная степень: x^y = exp(y * ln(x)).
    Decimal result = y * Ln(x);
    return Exp(result);
}

inline Decimal Pow(Decimal x, Decimal y)
{
    return pow_inner(x, y);
}

inline Decimal::_Static Decimal::global;

}
