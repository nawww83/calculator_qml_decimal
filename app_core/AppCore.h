#pragma once

#include "controller.h"
#include "decimal.h"
#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QHash>
#include <QString>
#include <QVector>

namespace dec_n { class Decimal; }

Q_DECLARE_METATYPE(dec_n::Decimal);

namespace OperationEnums {
Q_NAMESPACE
enum Operations {
    CLEAR_ALL = -2, // Служебные операции.
    EQUAL     = -1,
    ADD = 0,        // Двухоперандные операции.
    SUB,
    MULT,
    DIV,
    POW,
    SEPARATOR_OP_TYPE, // Разделитель двухоперандных/однооперандных операций.
    SQRT,
    SQR,
    RECIPROC,
    LN,           // Натуральный логарифм.
    EXP,           // Экспонента.
    ROUND,        // Округление к ближайшему целому.
    FIX_NINES,    // Схлопывание паразитных девяток на конце.
    NEGATION,
    FACTOR,         // Разложить на простые множители.
    SEPARATOR_IO, // Разделитель операций ввода
    MAX_INT_VALUE,  // Получить наибольшее целое (положительное) число.
    RANDINT,         // Случайное целое полноразрядное число.
    RANDINT64       // Случайное целое 64-битное число.
};
Q_ENUM_NS(Operations)
}

namespace StateEnums {
Q_NAMESPACE
enum States {
    RESETTED = -1,  // Начальное состояние "Сброс".
    EQUAL_TO_OP,    // Введена некоторая операция после "Enter".
    EQUALS_LOOP,    // Зацикливание операции: "Enter" нажата дважды или больше.
    OP_LOOP,        // Зацикливание операции: введены две или более операции без нажатия "Enter".
    OP_TO_EQUAL     // Нажата "Enter" после некоторой операции.
};
Q_ENUM_NS(States)
}

enum Errors {
    NO_ERRORS = 0,    // Нет ошибок.
    UNKNOWN_OP,       // Неизвестная операция.
    ZERO_DIVISION,    // Деление на ноль.
    NOT_FINITE,       // Переполнение.
    NOT_A_NUMBER      // Не число.
};

/**
 * @brief Одна запись журнала операций.
 */
struct HistoryEntry {
    QString time;
    int id = -1;
    QString kind;
    QString headline;
    QString detail;
    QString duration;
};

/**
 * @brief Инкрементальная модель истории для ListView.
 *
 * Вместо переотправки всего QVariantList при каждой записи сообщает
 * ListView только о добавленной/удалённой строке — повторные операции
 * не перестраивают весь список делегатов.
 */
class HistoryModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        TimeRole = Qt::UserRole + 1,
        IdRole,
        KindRole,
        HeadlineRole,
        DetailRole,
        DurationRole
    };

    static constexpr int MAX_ROWS = 500;

    explicit HistoryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void appendEntry(const HistoryEntry &entry);
    void clear();

private:
    QVector<HistoryEntry> m_entries;
};

/**
 * @brief Основной класс приложения (бизнес-логика).
 * Связывается с пространством QML для отображения GUI.
 * Связывается с "Наблюдателями" для формирования/обработки потока
 * запросов/ответов в/от библиотечной функции.
 */
class AppCore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int userDisplayWidth READ userDisplayWidth NOTIFY changeDecimalWidth)
    Q_PROPERTY(int roundingMode READ roundingMode NOTIFY roundingModeChanged)
    Q_PROPERTY(QAbstractListModel* history READ history CONSTANT)
    Q_PROPERTY(bool memoryUsed READ memoryUsed NOTIFY memoryChanged)
    Q_PROPERTY(QString memoryText READ memoryText NOTIFY memoryChanged)

public:
    /**
     * @brief Конструктор.
     * @param parent Родительский объект.
     */
    explicit AppCore(QObject *parent = nullptr);
    ~AppCore();

    // Дефолтная точность задана в одном месте — здесь:
    static constexpr int DEFAULT_DISPLAY_WIDTH = 3;

    // Режим округления по умолчанию — математический 5/4.
    static constexpr int DEFAULT_ROUNDING_MODE =
        static_cast<int>(dec_n::RoundingMode::HALF_UP);

    // Максимальное количество строк истории, хранимых в памяти.
    static constexpr int MAX_HISTORY_SIZE = HistoryModel::MAX_ROWS;

    // Количество слотов для идентификаторов запросов и таймеров.
    static constexpr int REQUEST_SLOTS = 256;

    int userDisplayWidth() const { return m_userDisplayWidth; }

    /**
     * @brief Текущий режим округления отображения (dec_n::RoundingMode).
     */
    int roundingMode() const { return m_roundingMode; }

    /**
     * @brief Инкрементальная модель истории операций для QML ListView.
     */
    QAbstractListModel *history() const { return const_cast<HistoryModel *>(&m_history); }

    /**
     * @brief Признак того, что в памяти калькулятора есть число.
     */
    bool memoryUsed() const { return m_memoryUsed; }

    /**
     * @brief Число из памяти в виде, пригодном для показа (округлено до
     * текущей точности дисплея). Внутри хранится полное значение.
     */
    QString memoryText() const { return m_memoryText; }

signals:

    /**
     * @brief Очистить поле ввода.
     */
    void clearInputField();

    /**
     * @brief Установить результат вычисления в поле ввода.
     * @param val Строковое представление числа-результата.
     */
    void setInput(QString val);

    /**
     * @brief setEnableFactorButton
     * @param val
     */
    void setEnableFactorButton(bool val);

    /**
     * @brief Показать результат во вспомогательном поле только для чтения.
     * @param val Строковое представление результата.
     * @param is_number Результат: число или нет.
     */
    void showTempResult(QString val, bool is_number);

    /**
     * @brief Показать разложение на простые множители во вспомогательном поле.
     * @param val Строковое представление разложения, например "= 2^2 · 3 · 5".
     */
    void showFactorResult(QString val);

    /**
     * @brief Показать текущую операцию во вспомогательном поле.
     * @param operation Строковое представление операции.
     */
    void showCurrentOperation(QString operation);

    /**
     * @brief Очистить вспомогательное поле результата.
     */
    void clearTempResult();

    /**
     * @brief Очистить вспомогательное поле текущей операции.
     */
    void clearCurrentOperation();

    /**
     * @brief Установить количество знаков после запятой на валидатор формы.
     * @param width Количество знаков после запятой.
     */
    void changeDecimalWidth(int width);

    /**
     * @brief Содержимое памяти калькулятора изменилось.
     */
    void memoryChanged();

    /**
     * @brief Изменился режим округления отображения.
     */
    void roundingModeChanged();

public slots:

    /**
     * @brief Обработать операцию в соответствии с бизнес-логикой калькулятора.
     * Вызывается из пространства QML.
     * @param requested_operation Запрашиваемая операция (кнопка калькулятора).
     * @param input_value Введенное число в строковом представлении (если имеется).
     */
    void process(int requested_operation, QString input_value="");

    /**
     * @brief Обработать результат из фонового потока и обновить GUI.
     * @param id Идентификатор запроса/ответа.
     * @param generation Поколение запроса (устаревшие результаты отбрасываются).
     */
    void handle_results_queue(int, int, QVector< dec_n::Decimal >, int id, int generation);

    /**
     * @brief Запрос на изменение количества знаков после запятой у чисел Decimal.
     * @param width Количество знаков после запятой.
     */
    void change_decimal_width(int width, bool quiet = false);

    /**
     * @brief Установить режим округления отображения.
     * @param mode dec_n::RoundingMode (0 — отбрасывание, 1 — 5/4, 2 — вверх).
     * @param input_value Текущий текст поля ввода (чтобы не затереть правку).
     */
    Q_INVOKABLE void setRoundingMode(int mode, const QString &input_value);

    /**
     * @brief Очистить историю операций.
     */
    Q_INVOKABLE void clearHistory();

    /**
     * @brief Положить число с дисплея в память калькулятора.
     *
     * Если дисплей не редактировался после результата, в память попадает
     * полное внутреннее значение (18 знаков), а не округленный текст.
     * @param input_value Текст поля ввода.
     */
    Q_INVOKABLE void memoryStore(const QString &input_value);

    /**
     * @brief Извлечь число из памяти на дисплей (с полной точностью).
     */
    Q_INVOKABLE void memoryRecall();

protected:

    /**
     * @brief Регистр для хранения вводимых пользователем чисел.
     */
    dec_n::Decimal mRegister[2];

    /**
     * @brief Предыдущее введенное значение числа.
     */
    dec_n::Decimal mPreviousValue;

    /**
     * @brief Текст, который последним был показан в поле ввода как результат.
     *
     * Пока пользователь не изменил этот текст, операции выполняются над
     * полным внутренним значением mDisplayValue (18 знаков), а не над
     * округленным до m_userDisplayWidth текстом дисплея. Это не дает
     * погрешности накапливаться при цепочках операций (например, 1/x дважды).
     */
    QString mLastShownInput;

    /**
     * @brief Полное значение, соответствующее показанному тексту поля ввода.
     * Актуально, пока mLastShownInput совпадает с содержимым поля ввода.
     */
    dec_n::Decimal mDisplayValue;

    /**
     * @brief Число в памяти калькулятора — всегда с полной точностью.
     */
    dec_n::Decimal mMemoryValue;

    /**
     * @brief Признак того, что в памяти есть число.
     */
    bool m_memoryUsed = false;

    /**
     * @brief Показ числа из памяти с текущей точностью дисплея.
     */
    QString m_memoryText;

    /**
     * @brief Текущая запрашиваемая операция.
     */
    int mCurrentOperation;

    /**
     * @brief Текущее состояние калькулятора.
     */
    int mState;

    /**
     * @brief Текущий код ошибки.
     */
    int mErrorCode;

    /**
     * @brief Текущий индекс запроса.
     */
    int mRequestIdx = 0;

    /**
     * @brief Поколение запросов; увеличивается при сбросе/отмене,
     * чтобы отбросить результаты уже неактуальных вычислений.
     */
    int mGeneration = 0;

    /**
     * @brief Текущий режим округления отображения.
     */
    int m_roundingMode = DEFAULT_ROUNDING_MODE;

    /**
     * @brief Преобразовать число в строку с учётом точности и режима округления.
     */
    QString formatDecimal(const dec_n::Decimal &value) const;

    /**
     * @brief Сброс калькулятора.
     */
    void Reset();

    /**
     * @brief Обработать введенную операцию.
     * @param value Введенное число.
     * @param operation Введенная операция.
     */
    void DoWork(dec_n::Decimal value, int operation);

private:
    Q_DISABLE_COPY(AppCore);

    /**
     * @brief Добавить запись в историю операций.
     * @param kind Тип записи: request, response, error.
     * @param headline Основная строка записи.
     * @param detail Дополнительная строка (может быть пустой).
     * @param id Идентификатор запроса/ответа; -1, если его нет.
     * @param duration Время выполнения операции (может быть пустым).
     */
    void addHistoryEntry(const QString &kind, const QString &headline,
                         const QString &detail = QString(), int id = -1,
                         const QString &duration = QString());

    // Один фоновый поток для тяжёлых операций (факторизация и т.п.).
    Controller m_controller;

    int m_userDisplayWidth = DEFAULT_DISPLAY_WIDTH;

    /**
     * @brief История операций для QML.
     */
    HistoryModel m_history;

    QElapsedTimer mTimers[REQUEST_SLOTS];
};

