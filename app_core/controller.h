#pragma once

#include "decimal.h"
#include "qthread.h"

/**
 * @brief Класс "Контроллер", запускающий "Работника" в отдельном потоке.
 * Выполняет вычисления в одном фоновом потоке, не блокируя интерфейс.
 */
class Controller : public QObject
{
    Q_OBJECT
    /**
     * @brief Рабочий поток.
     */
    QThread workerThread;

public:
    /**
     * @brief Конструктор.
     * @param parent Родительский объект.
     */
    explicit Controller(QObject *parent = nullptr);
    void quit() {
        workerThread.quit();
        workerThread.wait();
    }

signals:
    /**
     * @brief Сигнализирует "Работнику" о запросе на выполнение.
     */
    void operate(int, QVector<dec_n::Decimal>, int id, int generation);

    /**
     * @brief Сигнализирует приложению о готовности результата.
     */
    void handle_results(int, int, QVector<dec_n::Decimal>, int id, int generation);
};

