#pragma once

#include "AppCore.h"
#include "calculus.h"
#include "decimal.h"
#include "qobject.h"
#include "i128.hpp"

/**
 * @brief Класс "Работник", живущий в отдельном потоке и вызывающий библиотечную функцию расчета.
 */
class Worker : public QObject
{
    Q_OBJECT
private:
    QVector<dec_n::Decimal> mValue {dec_n::Decimal()};
public:
    /**
     * @brief Конструктор.
     * @param parent Родительский объект.
     */
    explicit Worker(QObject *parent = nullptr) {Q_UNUSED(parent)};
public slots:
    /**
     * @brief Выполняет вызов библиотечной функции. Вызывается контроллером.
     * Уведомляет контроллер о готовности результата.
     * @param operation Код операции.
     * @param operands Операнды.
     */
    void do_work(int operation, QVector<dec_n::Decimal> operands, int id, int generation) {
        int error_code = calculus::NO_ERRORS;
        // Флаг остановки сбрасываем именно в рабочем потоке перед стартом,
        // чтобы не снять остановку предыдущего ещё завершающегося расчёта.
        u128::Globals::SetStop(false);
        u128::Globals::BeginCalculation(static_cast<uint64_t>(generation));
        if (operation == calculus::FACTOR) {
            auto f = calculus::factor(operands[0].IntegerPart().unsigned_part(), error_code);
            mValue.clear();
            dec_n::Decimal p;
            dec_n::Decimal q;
            for (auto [p_, q_] : f) {
                p.SetDecimal(p_, bignum::i128::I128{0});
                q.SetDecimal(bignum::i128::I128{static_cast<bignum::u128::u64>(q_), 0}, bignum::u128::U128{0});
                mValue.push_back(p);
                mValue.push_back(q);
            }
        } else if (operation == calculus::RANDINT || operation == calculus::RANDINT64)
        {
            bool half = operation == calculus::RANDINT64;
            auto val = calculus::get_random(half, error_code);
            mValue.resize(1);
            mValue[0].SetDecimal( val, 0 );
        }
        else {
            mValue.resize(1);
            // Операнды копируются.
            mValue[0] = doIt(operation, operands[0], operands[1], error_code);
        }
        u128::Globals::EndCalculation();
        emit results_ready(error_code, operation, mValue, id, generation);
    }

signals:
    /**
     * @brief Уведомляет контроллер о готовности результата.
     */
    void results_ready(int, int, QVector<dec_n::Decimal>, int id, int generation);
};

