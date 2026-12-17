// Регрессионные тесты числового ядра (I128 / Decimal).
//
// Покрывают исправленные дефекты:
//   1. I128: знак частного хранится только в поле sign, модуль = |X|/|Y|
//      (усечение к нулю, без евклидовой коррекции Q -= 1). Из-за прежней
//      коррекции I128{-3} / 2 давало -2 вместо -1 и ломало арифметику Decimal.
//   2. I128: сравнение с нулём при разных знаках (0 == -5 и т.п.).
//   3. Decimal::operator< для отрицательных чисел.
//
// Сборка и запуск (Qt не требуется, всё заголовочное):
//   g++ -std=c++20 -O2 -I.. numeric_regression_test.cpp -o numeric_regression_test
//   ./numeric_regression_test

#include "decimal.h"

#include <cstdint>
#include <iostream>
#include <string>

using bignum::u128::U128;
using bignum::i128::I128;
using bignum::i128::Sign;
using dec_n::Decimal;

static int g_failures = 0;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            ++g_failures;                                               \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " \
                      << #cond << "\n";                                 \
        }                                                               \
    } while (0)

static Decimal D(const std::string& s)
{
    Decimal d;
    d.SetStringRepresentation(s);
    return d;
}

static std::string S(const Decimal& d)
{
    return std::string(d.ValueAsStringView());
}

// 1. Деление I128: знак — только в sign, модуль = |X|/|Y|.
static void test_i128_division_sign()
{
    {
        const auto& [q, r] = I128{U128{3}, Sign{true}} / I128{U128{2}}; // -3 / 2
        CHECK(q == -I128{1ull});
        CHECK(r == -I128{1ull});
    }
    {
        const auto& [q, r] = I128{U128{7}, Sign{true}} / I128{U128{2}}; // -7 / 2
        CHECK(q == -I128{3ull});
        CHECK(r == -I128{1ull});
    }
    {
        const auto& [q, r] = I128{U128{7}} / I128{U128{2}, Sign{true}}; // 7 / -2
        CHECK(q == -I128{3ull});
        CHECK(r == I128{1ull});
    }
    {
        const auto& [q, r] = I128{U128{7}, Sign{true}} / I128{U128{2}, Sign{true}}; // -7 / -2
        CHECK(q == I128{3ull});
        CHECK(r == -I128{1ull});
    }
    {
        // Модуль частного не зависит от знаков операндов.
        const I128 d{U128{7}};
        const I128 q_pos = (I128{U128{100}} / d).first;
        const I128 q_neg = (I128{U128{100}, Sign{true}} / d).first;
        CHECK(q_pos == I128{14ull});
        CHECK(q_neg == -I128{14ull});
        CHECK(q_pos.unsigned_part() == q_neg.unsigned_part());
    }
    {
        // Полуширинное деление: знак также только в sign, остаток — по модулю.
        const auto& [q, r] = I128{U128{555}, Sign{true}} / uint64_t{7}; // -555 / 7
        CHECK(q == -I128{79ull});
        CHECK(r == 2ull);
    }
}

// 2. Сравнение I128 с нулём.
static void test_i128_zero_comparison()
{
    const I128 zero{U128{0}};
    const I128 neg{U128{5}, Sign{true}};      // -5
    const I128 neg_zero{U128{0}, Sign{true}}; // -0
    const I128 pos{U128{5}};

    CHECK(!(zero == neg));
    CHECK(zero != neg);
    CHECK(zero > neg);
    CHECK(zero >= neg);
    CHECK(!(zero < neg));
    CHECK(!(zero <= neg));

    CHECK(neg_zero < pos);
    CHECK(neg_zero <= pos);
    CHECK(!(neg_zero > pos));
    CHECK(!(neg_zero == pos));
    CHECK(neg_zero == zero);
}

// 3. Порядок Decimal (в том числе для отрицательных).
static void test_decimal_ordering()
{
    CHECK(!(D("-5,3") < D("-5,7")));
    CHECK(D("-5,7") < D("-5,3"));
    CHECK(D("-5,7") <= D("-5,3"));
    CHECK(D("-5,3") > D("-5,7"));
    CHECK(D("-5,3") >= D("-5,7"));

    CHECK(D("5,3") < D("5,7"));
    CHECK(!(D("5,7") < D("5,3")));

    CHECK(D("-0,5") < D("0,3"));
    CHECK(!(D("0,3") < D("-0,5")));
    CHECK(!(D("-5,0") < D("-5,0")));
    CHECK(D("-2,0") < D("-1,0"));
    CHECK(D("-1,0") < D("0,0"));
    CHECK(D("-1,5") < D("-0,5"));
}

// Арифметика Decimal: регрессия на отрицательные результаты.
static void test_decimal_arithmetic()
{
    CHECK(S(D("-0,9") - D("0,6")) == "-1,500000000000000000");
    CHECK(S(D("-0,5") - D("0,6")) == "-1,100000000000000000");
    CHECK(S(D("0,5") - D("1")) == "-0,500000000000000000");
    CHECK(S(D("-0,5") + D("-0,5")) == "-1,000000000000000000");
    CHECK(S(D("-0,5") + D("-1")) == "-1,500000000000000000");
    CHECK(S(D("-0,5") * D("3")) == "-1,500000000000000000");
    CHECK(S(D("0,9") + D("0,6")) == "1,500000000000000000");
}

// 4. Точность и отображение Decimal.
static void test_decimal_formatting_and_parsing()
{
    const Decimal exact = D("0,999999999999999999");
    CHECK(S(exact) == "0,999999999999999999");

    CHECK(D("1,9").ToFormattedString(0) == "2");
    CHECK(D("-1,9").ToFormattedString(0) == "-2");
    CHECK(D("-0,4").ToFormattedString(0) == "0");
    CHECK(D("9,9").ToFormattedString(0) == "10");
    CHECK(D("-0,0004").ToFormattedString(3) == "0,000");
    CHECK(D("-0,0005").ToFormattedString(3) == "-0,001");

    const std::string max_u128 = "340282366920938463463374607431768211455";
    const Decimal max_value = D(max_u128);
    CHECK(!max_value.IsOverflowed());
    CHECK(S(max_value) == max_u128 + ",000000000000000000");
    const Decimal overflowed = D("340282366920938463463374607431768211456");
    CHECK(overflowed.IsOverflowed());
    CHECK(S(overflowed) == "inf");

    CHECK(D(",5") == D("0,5"));
    CHECK(D("12abc34").IsNotANumber());
    CHECK(D("12..34").IsNotANumber());
    CHECK(D("1,2,3").IsNotANumber());
    CHECK(D("1a").IsNotANumber());

    const Decimal nan;
    CHECK(nan.IsNotANumber());
    CHECK(!(nan == D("0")));
    CHECK(Ln(D("0")).IsNotANumber());
    CHECK(!Ln(D("0")).IsOverflowed());
}

// 5. Exp / Pow: переполнение и краевые случаи.
static void test_exp_pow_edges()
{
    CHECK(Pow(D("0"), D("0")) == D("1"));
    CHECK(Pow(D("0"), D("-1")).IsOverflowed());
    CHECK(Pow(D("2"), D("10")) == D("1024"));
    CHECK(Pow(D("2"), D("-2")) == D("0,25"));
    CHECK(Pow(D("1"), D("100000000000000000000")) == D("1"));
    CHECK(Pow(D("2"), D("100000000000000000000")).IsOverflowed());

    CHECK(Exp(D("0")) == D("1"));
    CHECK(!Exp(D("1")).IsOverflowed());
    CHECK(Exp(D("89")).IsOverflowed());
    CHECK(Exp(D("100000000000000000000")).IsOverflowed());
    const Decimal very_negative = Exp(D("-100000000000000000000"));
    CHECK(very_negative.IsZero());
}

// 4. FixNines: схлопывание хвоста девяток с шумом переменной длины.
static void test_fix_nines()
{
    // Шум длиной 5 цифр после цепочки из 13 девяток (регрессия:
    // раньше допускалось только 4 цифры шума и число не менялось).
    CHECK(S(D("9800,999999999999983616").FixNines()) == "9801,000000000000000000");
    CHECK(S(D("-9800,999999999999983616").FixNines()) == "-9801,000000000000000000");

    // Шум короче цепочки — по-прежнему схлопывается.
    CHECK(S(D("344,999999999999999629").FixNines()) == "345,000000000000000000");
    CHECK(S(D("0,999999999999998361").FixNines()) == "1,000000000000000000");

    // Шум длиннее цепочки — число значащее, трогать нельзя.
    CHECK(S(D("0,999983616000000000").FixNines()) == "0,999983616000000000");

    // Перенос в целую часть и обычные числа.
    CHECK(S(D("9,999999999999999999").FixNines()) == "10,000000000000000000");
    CHECK(S(D("9800,500000000000000000").FixNines()) == "9800,500000000000000000");
    CHECK(S(D("0,123456789012345678").FixNines()) == "0,123456789012345678");
    CHECK(S(D("9800").FixNines()) == "9800,000000000000000000");
}

// 6. Переключатель режимов округления при отображении (↓ / 5/4 / ↑).
static void test_rounding_modes()
{
    using dec_n::RoundingMode;

    const Decimal pos = D("1,2345");
    CHECK(pos.ToFormattedString(3, RoundingMode::TRUNCATE) == "1,234");
    CHECK(pos.ToFormattedString(3, RoundingMode::HALF_UP) == "1,235");
    CHECK(pos.ToFormattedString(3, RoundingMode::UP) == "1,235");

    const Decimal pos_small = D("1,2341");
    CHECK(pos_small.ToFormattedString(3, RoundingMode::TRUNCATE) == "1,234");
    CHECK(pos_small.ToFormattedString(3, RoundingMode::HALF_UP) == "1,234");
    CHECK(pos_small.ToFormattedString(3, RoundingMode::UP) == "1,235");

    const Decimal neg = D("-1,2341");
    CHECK(neg.ToFormattedString(3, RoundingMode::TRUNCATE) == "-1,234");
    CHECK(neg.ToFormattedString(3, RoundingMode::HALF_UP) == "-1,234");
    CHECK(neg.ToFormattedString(3, RoundingMode::UP) == "-1,235");

    const Decimal exact = D("-1,2340");
    CHECK(exact.ToFormattedString(3, RoundingMode::TRUNCATE) == "-1,234");
    CHECK(exact.ToFormattedString(3, RoundingMode::HALF_UP) == "-1,234");
    CHECK(exact.ToFormattedString(3, RoundingMode::UP) == "-1,234");

    CHECK(D("1,2000").ToFormattedString(3, RoundingMode::UP) == "1,200");
    CHECK(D("-0,0001").ToFormattedString(3, RoundingMode::TRUNCATE) == "0,000");
    CHECK(D("-0,0001").ToFormattedString(3, RoundingMode::UP) == "-0,001");

    CHECK(D("1,9").ToFormattedString(0, RoundingMode::TRUNCATE) == "1");
    CHECK(D("1,9").ToFormattedString(0, RoundingMode::HALF_UP) == "2");
    CHECK(D("1,9").ToFormattedString(0, RoundingMode::UP) == "2");
    CHECK(D("1,1").ToFormattedString(0, RoundingMode::UP) == "2");
    CHECK(D("-1,9").ToFormattedString(0, RoundingMode::TRUNCATE) == "-1");
    CHECK(D("-1,9").ToFormattedString(0, RoundingMode::HALF_UP) == "-2");
    CHECK(D("-1,9").ToFormattedString(0, RoundingMode::UP) == "-2");
    CHECK(D("-0,1").ToFormattedString(0, RoundingMode::TRUNCATE) == "0");
    CHECK(D("-0,1").ToFormattedString(0, RoundingMode::UP) == "-1");

    Decimal nan; nan.SetNotANumber();
    CHECK(nan.ToFormattedString(3, RoundingMode::UP).empty());
    const Decimal overflowed = D("340282366920938463463374607431768211456");
    CHECK(overflowed.ToFormattedString(0, RoundingMode::UP) == "inf");
}

int main()
{
    test_i128_division_sign();
    test_i128_zero_comparison();
    test_decimal_ordering();
    test_decimal_arithmetic();
    test_decimal_formatting_and_parsing();
    test_exp_pow_edges();
    test_fix_nines();
    test_rounding_modes();

    if (g_failures == 0) {
        std::cout << "All numeric regression tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " check(s) failed.\n";
    return 1;
}
