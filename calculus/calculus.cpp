#include "calculus.h"


namespace calculus {

std::map<bignum::u128::U128, int> factor(bignum::u128::U128 x, int& error) {
    error = NO_ERRORS;
    return u128::utils::factor_parallel(x);
}

bignum::u128::U128 get_random(bool half, int &error)
{
    error = NO_ERRORS;
    return half ? u128::utils::get_random_half_value() :  u128::utils::get_random_value();
}

}

dec_n::Decimal doIt(int operation, dec_n::Decimal x, dec_n::Decimal y, int& error_code)
{
    error_code = calculus::NO_ERRORS;
    dec_n::Decimal result {};
    const bool x_is_neg = x.IsNegative();
    const bool y_is_neg = y.IsNegative();
    const bool both_have_the_same_sign = x_is_neg == y_is_neg;
    switch (operation) {
    case calculus::ADD:
    {
        result = x + y;
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        break;
    }
    case calculus::SUB:
    {
        result = x - y;
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        break;
    }
    case calculus::MULT:
    {
        result = x * y;
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        if (both_have_the_same_sign && result.IsNegative()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        break;
    }
    case calculus::NEG:
    {
        result = -x;
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else if (result.IsNotANumber()) {
            error_code = calculus::NOT_A_NUMBER;
        } else {
            return result;
        }
        break;
    }
    case calculus::SQRT:
    {
        result = dec_n::Sqrt(x);
        if (result.IsNotANumber()) {
            error_code = calculus::NOT_A_NUMBER;
        } else {
            return result;
        }
        break;
    }
    case calculus::SQR:
    {
        result = x * x;
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        break;
    }
    case calculus::RECIPROC:
    {
        if (x.IsZero()) {
            error_code = calculus::ZERO_DIVISION;
        } else {
            dec_n::Decimal one;
            one.SetDecimal(bignum::u128::U128{1}, bignum::u128::U128{0});
            result = one / x;
            if (result.IsOverflowed()) {
                error_code = calculus::NOT_FINITE;
            } else {
                return result;
            }
        }
        break;
    }
    case calculus::LN:
    {
        result = dec_n::Ln(x);
        if (result.IsNotANumber()) {
            error_code = calculus::NOT_A_NUMBER;
        } else if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        }
        else {
            return result;
        }
        break;
    }
    case calculus::EXP:
    {
        result = dec_n::Exp(x);
        if (result.IsNotANumber()) {
            error_code = calculus::NOT_A_NUMBER;
        } else if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        }
        else {
            return result;
        }
        break;
    }
    case calculus::DIV:
    {
        if (!y.IsZero()) {
            result = x / y;
            if (result.IsOverflowed()) {
                error_code = calculus::NOT_FINITE;
            } else {
                return result;
            }
            if (both_have_the_same_sign && result.IsNegative()) {
                error_code = calculus::NOT_FINITE;
            } else {
                return result;
            }
        } else {
            error_code = calculus::ZERO_DIVISION;
        }
        break;
    }
    case calculus::POW:
    {
        result = dec_n::Pow(x, y);
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        }
        else if (result.IsNotANumber()) {
            error_code = calculus::NOT_A_NUMBER;
        }
        else {
            return result;
        }
        break;
    }
    case calculus::ROUND:
    {
        result = x.Round();
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        break;
    }
    case calculus::FIX_NINES:
    {
        result = x.FixNines();
        if (result.IsOverflowed()) {
            error_code = calculus::NOT_FINITE;
        } else {
            return result;
        }
        break;
    }
    case calculus::SEPARATOR:
    {
        error_code = calculus::UNKNOW_OP;
        break;
    }
    default:
        error_code = calculus::UNKNOW_OP;
    }
    return dec_n::Decimal{};
}

void stopCalculation()
{
    u128::Globals::SetStop(true);
}
