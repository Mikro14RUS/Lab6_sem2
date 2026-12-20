// ============================================================================
// Лабораторная работа №6. Базы данных (PostgreSQL)
// Тема БД: «Сервис доставки еды»
// Файл: main.cpp
// Язык: C++17, библиотека libpq (PostgreSQL C API)
//
// Программа интегрирует PostgreSQL в консольное приложение:
//   - выполняет 10 аналитических запросов из ТЗ;
//   - показывает содержимое таблиц;
//   - добавляет заказ (транзакция, параметризованные запросы);
//   - меняет статус и удаляет заказ;
//   - добавляет отзыв;
//   - демонстрирует безопасный и уязвимый поиск (SQL-инъекция).
// ============================================================================

#include <libpq-fe.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// ----------------------------------------------------------------------------
// Описание запросов
// ----------------------------------------------------------------------------

struct Query {
    const char* title;
    const char* description;
    const char* sql;
};

static const std::vector<Query> queries = {
    {
        "Выручка, средний чек и отзывы по ресторанам",
        "LEFT JOIN (orders, reviews), GROUP BY, агрегаты COUNT/SUM/AVG, ORDER BY.",
        R"SQL(
SELECT
    r.name                                AS "Ресторан",
    COUNT(o.id)                           AS "Заказов",
    COALESCE(SUM(o.total_amount), 0)      AS "Выручка",
    ROUND(COALESCE(AVG(o.total_amount), 0), 2) AS "Средний чек",
    COUNT(rv.id)                          AS "Отзывов",
    ROUND(AVG(rv.rating), 2)              AS "Средняя оценка"
FROM restaurants r
LEFT JOIN orders o
       ON o.restaurant_id = r.id
      AND o.status = 'доставлен'
LEFT JOIN reviews rv
       ON rv.order_id = o.id
GROUP BY r.id, r.name
ORDER BY "Выручка" DESC, r.name;)SQL"
    },
    {
        "Рестораны со средним чеком выше 1100",
        "JOIN, WHERE, GROUP BY, HAVING, агрегат AVG.",
        R"SQL(
SELECT
    r.name                AS "Ресторан",
    COUNT(o.id)           AS "Доставлено заказов",
    ROUND(AVG(o.total_amount), 2) AS "Средний чек"
FROM restaurants r
JOIN orders o ON o.restaurant_id = r.id
WHERE o.status = 'доставлен'
GROUP BY r.id, r.name
HAVING AVG(o.total_amount) > 1100
ORDER BY "Средний чек" DESC;)SQL"
    },
    {
        "Топ-5 самых продаваемых блюд",
        "Несколько JOIN, WHERE, GROUP BY, SUM, ORDER BY, LIMIT.",
        R"SQL(
SELECT
    m.name                      AS "Блюдо",
    r.name                      AS "Ресторан",
    SUM(oi.quantity)            AS "Продано штук",
    SUM(oi.quantity * oi.price_at_order) AS "Сумма"
FROM order_items oi
JOIN menu_items m ON m.id = oi.menu_item_id
JOIN restaurants r ON r.id = m.restaurant_id
JOIN orders o ON o.id = oi.order_id
WHERE o.status <> 'отменён'
GROUP BY m.id, m.name, r.name
ORDER BY "Продано штук" DESC, "Сумма" DESC
LIMIT 5;)SQL"
    },
    {
        "Клиенты без заказов",
        "LEFT JOIN и поиск отсутствующих связей через WHERE ... IS NULL.",
        R"SQL(
SELECT
    c.id        AS "ID",
    c.full_name AS "Клиент",
    c.phone     AS "Телефон",
    c.email     AS "Email"
FROM customers c
LEFT JOIN orders o ON o.customer_id = c.id
WHERE o.id IS NULL
ORDER BY c.id;)SQL"
    },
    {
        "Клиенты с двумя и более заказами",
        "JOIN, GROUP BY, HAVING COUNT >= 2, SUM.",
        R"SQL(
SELECT
    c.full_name                  AS "Клиент",
    COUNT(o.id)                  AS "Заказов",
    COALESCE(SUM(o.total_amount), 0) AS "Общая сумма"
FROM customers c
JOIN orders o ON o.customer_id = c.id
GROUP BY c.id, c.full_name
HAVING COUNT(o.id) >= 2
ORDER BY "Общая сумма" DESC;)SQL"
    },
    {
        "Доставленные заказы дороже среднего чека",
        "JOIN, WHERE, подзапрос с агрегатом AVG, ORDER BY.",
        R"SQL(
SELECT
    o.id           AS "Заказ",
    c.full_name    AS "Клиент",
    r.name         AS "Ресторан",
    o.total_amount AS "Сумма"
FROM orders o
JOIN customers c ON c.id = o.customer_id
JOIN restaurants r ON r.id = o.restaurant_id
WHERE o.status = 'доставлен'
  AND o.total_amount > (
      SELECT AVG(total_amount)
      FROM orders
      WHERE status = 'доставлен'
  )
ORDER BY o.total_amount DESC;)SQL"
    },
    {
        "Среднее время доставки по курьерам",
        "JOIN, WHERE, GROUP BY, AVG, функции EXTRACT/EPOCH.",
        R"SQL(
SELECT
    co.full_name AS "Курьер",
    co.transport AS "Транспорт",
    COUNT(o.id)  AS "Доставок",
    ROUND(
        AVG(EXTRACT(EPOCH FROM (o.delivered_at - o.order_date)) / 60),
        1
    ) AS "Среднее время, мин"
FROM couriers co
JOIN orders o ON o.courier_id = co.id
WHERE o.status = 'доставлен'
  AND o.delivered_at IS NOT NULL
GROUP BY co.id, co.full_name, co.transport
ORDER BY "Среднее время, мин";)SQL"
    },
    {
        "Блюда, которые ни разу не заказывали",
        "JOIN, LEFT JOIN, WHERE ... IS NULL.",
        R"SQL(
SELECT
    m.id    AS "ID",
    r.name  AS "Ресторан",
    m.name  AS "Блюдо",
    m.price AS "Цена"
FROM menu_items m
JOIN restaurants r ON r.id = m.restaurant_id
LEFT JOIN order_items oi ON oi.menu_item_id = m.id
WHERE oi.id IS NULL
  AND m.available = TRUE
ORDER BY r.name, m.name;)SQL"
    },
    {
        "Поиск дубликатов: одинаковые адреса клиентов",
        "GROUP BY, HAVING COUNT(*) > 1, строковая агрегатная функция STRING_AGG.",
        R"SQL(
SELECT
    c.address                       AS "Адрес",
    COUNT(*)                        AS "Клиентов",
    STRING_AGG(c.full_name, ', ' ORDER BY c.full_name) AS "Клиенты"
FROM customers c
GROUP BY c.address
HAVING COUNT(*) > 1
ORDER BY "Клиентов" DESC, c.address;)SQL"
    },
    {
        "Рестораны и курьеры с высоким рейтингом",
        "Объединение результатов двух запросов через UNION ALL и WHERE.",
        R"SQL(
SELECT
    'Ресторан' AS "Тип",
    name       AS "Название",
    rating     AS "Рейтинг"
FROM restaurants
WHERE rating >= 4.5
UNION ALL
SELECT
    'Курьер'   AS "Тип",
    full_name  AS "Название",
    rating     AS "Рейтинг"
FROM couriers
WHERE rating >= 4.8
ORDER BY "Рейтинг" DESC, "Название";)SQL"
    }
};

// Таблицы перечислены в порядке, удобном для просмотра (с учётом внешних ключей).
static const std::vector<std::string> tableNames = {
    "customers",
    "restaurants",
    "couriers",
    "menu_items",
    "orders",
    "order_items",
    "reviews"
};

// RAII-обёртка для PGresult: автоматически вызывает PQclear.
using ResultPtr = std::unique_ptr<PGresult, decltype(&PQclear)>;

// ----------------------------------------------------------------------------
// Вспомогательные функции libpq и вывода
// ----------------------------------------------------------------------------

static std::string serverError(PGconn* conn, PGresult* res) {
    if (res != nullptr) {
        const char* msg = PQresultErrorMessage(res);
        if (msg != nullptr && msg[0] != '\0') {
            return msg;
        }
    }
    const char* msg = PQerrorMessage(conn);
    return msg != nullptr ? msg : "неизвестная ошибка PostgreSQL";
}

static ResultPtr execSql(PGconn* conn, const std::string& sql,
                         const std::string& context = "запрос") {
    PGresult* raw = PQexec(conn, sql.c_str());
    ExecStatusType status = raw != nullptr ? PQresultStatus(raw) : PGRES_FATAL_ERROR;
    if (raw == nullptr || (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK)) {
        std::string message = serverError(conn, raw);
        if (raw != nullptr) {
            PQclear(raw);
        }
        throw std::runtime_error(context + ": " + message);
    }
    return ResultPtr(raw, PQclear);
}

// Параметризованный запрос: значения передаются отдельно от текста SQL ($1, $2, ...).
static ResultPtr execParams(PGconn* conn, const std::string& sql,
                            const std::vector<std::string>& params,
                            const std::vector<bool>& isNull = {},
                            const std::string& context = "запрос") {
    std::vector<const char*> values(params.size(), nullptr);
    for (size_t i = 0; i < params.size(); ++i) {
        bool nullValue = i < isNull.size() && isNull[i];
        values[i] = nullValue ? nullptr : params[i].c_str();
    }

    PGresult* raw = PQexecParams(
        conn,
        sql.c_str(),
        static_cast<int>(params.size()),
        nullptr,
        values.empty() ? nullptr : values.data(),
        nullptr,
        nullptr,
        0
    );

    ExecStatusType status = raw != nullptr ? PQresultStatus(raw) : PGRES_FATAL_ERROR;
    if (raw == nullptr || (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK)) {
        std::string message = serverError(conn, raw);
        if (raw != nullptr) {
            PQclear(raw);
        }
        throw std::runtime_error(context + ": " + message);
    }
    return ResultPtr(raw, PQclear);
}

static size_t utf8Length(const std::string& s) {
    size_t count = 0;
    for (unsigned char ch : s) {
        if ((ch & 0xC0) != 0x80) {
            ++count;
        }
    }
    return count;
}

static std::string repeatChar(char ch, size_t count) {
    return std::string(count, ch);
}

static std::string cellValue(PGresult* res, int row, int col) {
    if (PQgetisnull(res, row, col)) {
        return "NULL";
    }
    return std::string(PQgetvalue(res, row, col),
                       static_cast<size_t>(PQgetlength(res, row, col)));
}

static void printTable(PGresult* res) {
    int rows = PQntuples(res);
    int cols = PQnfields(res);

    std::vector<std::string> headers(static_cast<size_t>(cols));
    std::vector<size_t> widths(static_cast<size_t>(cols), 0);
    for (int c = 0; c < cols; ++c) {
        headers[static_cast<size_t>(c)] = PQfname(res, c);
        widths[static_cast<size_t>(c)] = utf8Length(headers[static_cast<size_t>(c)]);
    }

    std::vector<std::vector<std::string>> records;
    records.reserve(static_cast<size_t>(rows));
    for (int r = 0; r < rows; ++r) {
        std::vector<std::string> record(static_cast<size_t>(cols));
        for (int c = 0; c < cols; ++c) {
            record[static_cast<size_t>(c)] = cellValue(res, r, c);
            widths[static_cast<size_t>(c)] = std::max(
                widths[static_cast<size_t>(c)],
                utf8Length(record[static_cast<size_t>(c)])
            );
        }
        records.push_back(std::move(record));
    }

    auto printRow = [&](const std::vector<std::string>& row) {
        for (int c = 0; c < cols; ++c) {
            size_t index = static_cast<size_t>(c);
            std::cout << row[index];
            if (c + 1 < cols) {
                std::cout << repeatChar(' ', widths[index] - utf8Length(row[index]) + 2);
            }
        }
        std::cout << '\n';
    };

    printRow(headers);
    std::vector<std::string> separator(static_cast<size_t>(cols));
    for (int c = 0; c < cols; ++c) {
        separator[static_cast<size_t>(c)] = repeatChar('-', widths[static_cast<size_t>(c)]);
    }
    printRow(separator);

    for (const auto& record : records) {
        printRow(record);
    }
    std::cout << "(" << rows << " rows)\n";
}

static std::string trim(const std::string& text) {
    size_t start = 0;
    while (start < text.size() &&
           std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    size_t end = text.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(start, end - start);
}

static bool readLine(const std::string& prompt, std::string& out) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        out.clear();
        return false;
    }
    out = trim(line);
    return true;
}

static int parseIntStrict(const std::string& text, const std::string& errorPrefix) {
    if (text.empty()) {
        throw std::runtime_error(errorPrefix + ": пустой ввод");
    }
    size_t pos = 0;
    int value = 0;
    try {
        value = std::stoi(text, &pos);
    } catch (const std::exception&) {
        throw std::runtime_error(errorPrefix + ": ожидалось целое число, получено \"" + text + "\"");
    }
    if (pos != text.size()) {
        throw std::runtime_error(errorPrefix + ": ожидалось целое число, получено \"" + text + "\"");
    }
    return value;
}

static int readInt(const std::string& prompt) {
    std::string line;
    if (!readLine(prompt, line)) {
        throw std::runtime_error("неожиданный конец ввода");
    }
    return parseIntStrict(line, "ошибка ввода");
}

// ----------------------------------------------------------------------------
// Выполнение запросов и просмотр таблиц
// ----------------------------------------------------------------------------

static void runQuery(PGconn* conn, int index) {
    const Query& query = queries.at(static_cast<size_t>(index));
    std::cout << "\n=== Запрос " << (index + 1) << ". " << query.title << " ===\n"
              << query.description << "\n\n";
    ResultPtr result = execSql(conn, query.sql, "запрос " + std::to_string(index + 1));
    printTable(result.get());
}

static void runAllQueries(PGconn* conn) {
    for (int i = 0; i < static_cast<int>(queries.size()); ++i) {
        runQuery(conn, i);
    }
}

static void showTables(PGconn* conn) {
    for (const std::string& table : tableNames) {
        ResultPtr countRes = execSql(
            conn,
            "SELECT COUNT(*) FROM " + table,
            "подсчёт строк таблицы " + table
        );
        std::string count = PQgetvalue(countRes.get(), 0, 0);
        std::cout << "\n--- Таблица " << table << " (строк: " << count << ") ---\n";

        ResultPtr rowsRes = execSql(
            conn,
            "SELECT * FROM " + table + " ORDER BY id LIMIT 10",
            "просмотр таблицы " + table
        );
        printTable(rowsRes.get());
    }
}

// ----------------------------------------------------------------------------
// Вспомогательные функции для работы с данными
// ----------------------------------------------------------------------------

static bool existsRow(PGconn* conn, const std::string& table, int id) {
    ResultPtr result = execParams(
        conn,
        "SELECT EXISTS(SELECT 1 FROM " + table + " WHERE id = $1)",
        {std::to_string(id)},
        {},
        "проверка существования записи"
    );
    return std::string(PQgetvalue(result.get(), 0, 0)) == "t";
}

static void listCustomers(PGconn* conn) {
    ResultPtr result = execSql(
        conn,
        "SELECT id, full_name, phone, address FROM customers ORDER BY id",
        "список клиентов"
    );
    std::cout << "\nКлиенты:\n";
    printTable(result.get());
}

static void listRestaurants(PGconn* conn) {
    ResultPtr result = execSql(
        conn,
        "SELECT id, name, cuisine, rating, delivery_fee FROM restaurants ORDER BY id",
        "список ресторанов"
    );
    std::cout << "\nРестораны:\n";
    printTable(result.get());
}

static void listCouriers(PGconn* conn) {
    ResultPtr result = execSql(
        conn,
        "SELECT id, full_name, transport, rating FROM couriers ORDER BY id",
        "список курьеров"
    );
    std::cout << "\nКурьеры:\n";
    printTable(result.get());
}

static void listOrders(PGconn* conn) {
    ResultPtr result = execSql(
        conn,
        R"SQL(
SELECT o.id, c.full_name AS "Клиент", r.name AS "Ресторан",
       o.status AS "Статус", o.total_amount AS "Сумма"
FROM orders o
JOIN customers c ON c.id = o.customer_id
JOIN restaurants r ON r.id = o.restaurant_id
ORDER BY o.id)SQL",
        "список заказов"
    );
    std::cout << "\nЗаказы:\n";
    printTable(result.get());
}

static void addOrder(PGconn* conn) {
    std::cout << "\n=== Добавление заказа ===\n";
    listCustomers(conn);
    listRestaurants(conn);
    listCouriers(conn);

    int customerId = readInt("ID клиента: ");
    if (!existsRow(conn, "customers", customerId)) {
        throw std::runtime_error("клиент с ID " + std::to_string(customerId) + " не найден");
    }

    int restaurantId = readInt("ID ресторана: ");
    if (!existsRow(conn, "restaurants", restaurantId)) {
        throw std::runtime_error("ресторан с ID " + std::to_string(restaurantId) + " не найден");
    }

    std::string courierText;
    if (!readLine("ID курьера (Enter - без курьера): ", courierText)) {
        throw std::runtime_error("неожиданный конец ввода");
    }
    bool hasCourier = !courierText.empty();
    int courierId = 0;
    if (hasCourier) {
        courierId = parseIntStrict(courierText, "некорректный ID курьера");
        if (!existsRow(conn, "couriers", courierId)) {
            throw std::runtime_error("курьер с ID " + std::to_string(courierId) + " не найден");
        }
    }

    ResultPtr menuRes = execParams(
        conn,
        R"SQL(SELECT id, name, category, price
FROM menu_items
WHERE restaurant_id = $1 AND available = TRUE
ORDER BY id)SQL",
        {std::to_string(restaurantId)},
        {},
        "меню ресторана"
    );
    std::cout << "\nМеню выбранного ресторана:\n";
    printTable(menuRes.get());

    execSql(conn, "BEGIN", "начало транзакции");
    try {
        std::vector<std::string> orderParams = {
            std::to_string(customerId),
            std::to_string(restaurantId),
            hasCourier ? std::to_string(courierId) : ""
        };
        std::vector<bool> orderNulls = {false, false, !hasCourier};

        ResultPtr insertOrder = execParams(
            conn,
            R"SQL(INSERT INTO orders (customer_id, restaurant_id, courier_id, status)
VALUES ($1, $2, $3, 'новый')
RETURNING id)SQL",
            orderParams,
            orderNulls,
            "создание заказа"
        );
        int orderId = parseIntStrict(PQgetvalue(insertOrder.get(), 0, 0), "не удалось получить ID заказа");

        int added = 0;
        while (true) {
            std::string itemText;
            if (!readLine("ID блюда (Enter - завершить заказ): ", itemText)) {
                throw std::runtime_error("неожиданный конец ввода");
            }
            if (itemText.empty()) {
                break;
            }

            int itemId = 0;
            try {
                itemId = parseIntStrict(itemText, "некорректный ID блюда");
            } catch (const std::exception&) {
                std::cout << "Некорректный ID блюда, попробуйте снова.\n";
                continue;
            }

            int quantity = readInt("Количество: ");
            if (quantity <= 0) {
                std::cout << "Количество должно быть больше нуля.\n";
                continue;
            }

            ResultPtr priceRes = execParams(
                conn,
                R"SQL(SELECT price
FROM menu_items
WHERE id = $1 AND restaurant_id = $2 AND available = TRUE)SQL",
                {std::to_string(itemId), std::to_string(restaurantId)},
                {},
                "проверка блюда в меню"
            );
            if (PQntuples(priceRes.get()) == 0) {
                std::cout << "Блюдо не найдено в меню этого ресторана или недоступно.\n";
                continue;
            }
            std::string price = PQgetvalue(priceRes.get(), 0, 0);

            execParams(
                conn,
                R"SQL(INSERT INTO order_items (order_id, menu_item_id, quantity, price_at_order)
VALUES ($1, $2, $3, $4)
ON CONFLICT (order_id, menu_item_id)
DO UPDATE SET quantity = order_items.quantity + EXCLUDED.quantity)SQL",
                {
                    std::to_string(orderId),
                    std::to_string(itemId),
                    std::to_string(quantity),
                    price
                },
                {},
                "добавление позиции заказа"
            );
            ++added;
        }

        if (added == 0) {
            throw std::runtime_error("заказ не создан: не добавлено ни одной позиции");
        }

        execSql(conn, "COMMIT", "фиксация транзакции");

        ResultPtr totalRes = execParams(
            conn,
            "SELECT total_amount FROM orders WHERE id = $1",
            {std::to_string(orderId)},
            {},
            "получение суммы заказа"
        );
        std::string total = PQgetvalue(totalRes.get(), 0, 0);
        std::cout << "Заказ №" << orderId
                  << " успешно создан. Итоговая сумма: " << total << " руб.\n";
    } catch (...) {
        try {
            execSql(conn, "ROLLBACK", "откат транзакции");
        } catch (const std::exception&) {
            // Транзакция могла уже завершиться; не маскируем исходную ошибку.
        }
        throw;
    }
}

static void updateOrderStatus(PGconn* conn) {
    std::cout << "\n=== Изменение статуса заказа ===\n";
    listOrders(conn);

    int orderId = readInt("ID заказа: ");
    std::cout << "Статусы: 1 - новый, 2 - готовится, 3 - в пути, 4 - доставлен, 5 - отменён\n";
    int choice = readInt("Новый статус (1-5): ");

    std::string status;
    switch (choice) {
        case 1: status = "новый"; break;
        case 2: status = "готовится"; break;
        case 3: status = "в пути"; break;
        case 4: status = "доставлен"; break;
        case 5: status = "отменён"; break;
        default: throw std::runtime_error("неверный номер статуса");
    }

    ResultPtr result = execParams(
        conn,
        R"SQL(UPDATE orders
SET status = $1,
    delivered_at = CASE
        WHEN $2 = 'доставлен' THEN COALESCE(delivered_at, CURRENT_TIMESTAMP)
        ELSE NULL
    END
WHERE id = $3)SQL",
        {status, status, std::to_string(orderId)},
        {},
        "изменение статуса заказа"
    );

    std::string affected = PQcmdTuples(result.get());
    if (affected.empty() || affected == "0") {
        throw std::runtime_error("заказ с ID " + std::to_string(orderId) + " не найден");
    }
    std::cout << "Статус заказа №" << orderId << " изменён на «" << status << "».\n";
}

static void deleteOrder(PGconn* conn) {
    std::cout << "\n=== Удаление заказа ===\n";
    listOrders(conn);

    int orderId = readInt("ID заказа для удаления: ");
    std::string answer;
    if (!readLine("Удалить заказ и связанные позиции/отзыв? (y/N): ", answer)) {
        throw std::runtime_error("неожиданный конец ввода");
    }
    if (answer != "y" && answer != "Y" && answer != "д" && answer != "Д" &&
        answer != "да" && answer != "Да" && answer != "ДА") {
        std::cout << "Удаление отменено.\n";
        return;
    }

    ResultPtr result = execParams(
        conn,
        "DELETE FROM orders WHERE id = $1",
        {std::to_string(orderId)},
        {},
        "удаление заказа"
    );
    std::string affected = PQcmdTuples(result.get());
    if (affected.empty() || affected == "0") {
        throw std::runtime_error("заказ с ID " + std::to_string(orderId) + " не найден");
    }
    std::cout << "Заказ №" << orderId
              << " удалён (позиции и отзыв удалены каскадно).\n";
}

static void addReview(PGconn* conn) {
    std::cout << "\n=== Добавление отзыва ===\n";
    ResultPtr ordersRes = execSql(
        conn,
        R"SQL(
SELECT o.id, c.full_name AS "Клиент", r.name AS "Ресторан",
       o.order_date::date AS "Дата", o.total_amount AS "Сумма"
FROM orders o
JOIN customers c ON c.id = o.customer_id
JOIN restaurants r ON r.id = o.restaurant_id
LEFT JOIN reviews rv ON rv.order_id = o.id
WHERE o.status = 'доставлен' AND rv.id IS NULL
ORDER BY o.id)SQL",
        "поиск заказов без отзыва"
    );
    std::cout << "\nДоставленные заказы без отзыва:\n";
    printTable(ordersRes.get());

    int orderId = readInt("ID заказа: ");

    ResultPtr eligibleRes = execParams(
        conn,
        R"SQL(SELECT EXISTS(
    SELECT 1
    FROM orders o
    LEFT JOIN reviews rv ON rv.order_id = o.id
    WHERE o.id = $1 AND o.status = 'доставлен' AND rv.id IS NULL
))SQL",
        {std::to_string(orderId)},
        {},
        "проверка заказа для отзыва"
    );
    if (std::string(PQgetvalue(eligibleRes.get(), 0, 0)) != "t") {
        throw std::runtime_error(
            "заказ №" + std::to_string(orderId) +
            " не подходит: он не доставлен, не существует или уже имеет отзыв"
        );
    }

    int rating = readInt("Оценка (1-5): ");
    if (rating < 1 || rating > 5) {
        throw std::runtime_error("оценка должна быть от 1 до 5");
    }

    std::string comment;
    if (!readLine("Комментарий: ", comment)) {
        throw std::runtime_error("неожиданный конец ввода");
    }
    bool hasComment = !comment.empty();

    execParams(
        conn,
        "INSERT INTO reviews (order_id, rating, comment) VALUES ($1, $2, $3)",
        {std::to_string(orderId), std::to_string(rating), hasComment ? comment : ""},
        {false, false, !hasComment},
        "добавление отзыва"
    );
    std::cout << "Отзыв к заказу №" << orderId << " добавлен.\n";
}

// ----------------------------------------------------------------------------
// Безопасный поиск и учебная демонстрация SQL-инъекции
// ----------------------------------------------------------------------------

static void searchRestaurantsSafe(PGconn* conn) {
    std::string fragment;
    if (!readLine("\nВведите часть названия ресторана: ", fragment)) {
        throw std::runtime_error("неожиданный конец ввода");
    }
    ResultPtr result = execParams(
        conn,
        R"SQL(
SELECT id, name, cuisine, rating, delivery_fee
FROM restaurants
WHERE name ILIKE '%' || $1 || '%'
ORDER BY name)SQL",
        {fragment},
        {},
        "поиск ресторана"
    );
    std::cout << "\nРезультат параметризованного запроса (плейсхолдер $1):\n";
    printTable(result.get());
}

static void vulnerableSearchDemo(PGconn* conn) {
    std::cout << "\n=== УЧЕБНАЯ ДЕМОНСТРАЦИЯ SQL-ИНЪЕКЦИИ ===\n";
    std::cout << "В реальных программах так делать нельзя: пользовательский ввод\n";
    std::cout << "подставляется в SQL строковой конкатенацией.\n";

    std::string input;
    if (!readLine("Введите название (пример инъекции: x' OR '1'='1): ", input)) {
        throw std::runtime_error("неожиданный конец ввода");
    }
    if (input.find(';') != std::string::npos) {
        std::cout << "Для безопасности демонстрации символ ';' запрещён (защита от stacked queries).\n";
        return;
    }

    std::string sqlText =
        "SELECT id, name, cuisine, rating, delivery_fee FROM restaurants WHERE name = '" +
        input + "' ORDER BY id";
    std::cout << "\nСформированный SQL:\n" << sqlText << "\n";

    execSql(conn, "BEGIN", "начало транзакции демонстрации");
    try {
        PGresult* raw = PQexec(conn, sqlText.c_str());
        ExecStatusType status = raw != nullptr ? PQresultStatus(raw) : PGRES_FATAL_ERROR;
        if (raw == nullptr || status != PGRES_TUPLES_OK) {
            std::cout << "Ошибка выполнения запроса: " << serverError(conn, raw) << "\n";
            if (raw != nullptr) {
                PQclear(raw);
            }
        } else {
            std::cout << "\nРезультат:\n";
            printTable(raw);
            PQclear(raw);
        }
        execSql(conn, "ROLLBACK", "откат демонстрации");
    } catch (...) {
        try {
            execSql(conn, "ROLLBACK", "откат демонстрации");
        } catch (const std::exception&) {
        }
        throw;
    }

    std::cout << "\nЕсли ввести x' OR '1'='1, условие WHERE становится истинным для всех строк —\n";
    std::cout << "это и есть SQL-инъекция. Параметризованный запрос из пункта 8 безопасен:\n";
    std::cout << "введённая строка воспринимается как данные, а не как часть SQL-кода.\n";
}

// ----------------------------------------------------------------------------
// Интерактивный режим
// ----------------------------------------------------------------------------

static void interactiveQuery(PGconn* conn) {
    for (size_t i = 0; i < queries.size(); ++i) {
        std::cout << (i + 1) << " - " << queries[i].title << "\n";
    }
    int number = readInt("Номер запроса: ");
    if (number < 1 || number > static_cast<int>(queries.size())) {
        throw std::runtime_error(
            "номер запроса должен быть от 1 до " + std::to_string(queries.size())
        );
    }
    runQuery(conn, number - 1);
}

static void interactive(PGconn* conn) {
    std::cout << "=== Сервис доставки еды: работа с PostgreSQL ===\n";

    while (true) {
        std::cout << "\n";
        std::cout << "1  - выполнить все 10 запросов\n";
        std::cout << "2  - выполнить один запрос по номеру\n";
        std::cout << "3  - показать содержимое таблиц\n";
        std::cout << "4  - добавить заказ\n";
        std::cout << "5  - изменить статус заказа\n";
        std::cout << "6  - удалить заказ\n";
        std::cout << "7  - добавить отзыв\n";
        std::cout << "8  - найти ресторан (безопасный параметризованный запрос)\n";
        std::cout << "9  - демонстрация SQL-инъекции (учебный стенд)\n";
        std::cout << "0  - выход\n";

        std::string choice;
        if (!readLine("Выбор: ", choice)) {
            std::cout << "\n";
            return;
        }

        try {
            if (choice == "1") {
                runAllQueries(conn);
            } else if (choice == "2") {
                interactiveQuery(conn);
            } else if (choice == "3") {
                showTables(conn);
            } else if (choice == "4") {
                addOrder(conn);
            } else if (choice == "5") {
                updateOrderStatus(conn);
            } else if (choice == "6") {
                deleteOrder(conn);
            } else if (choice == "7") {
                addReview(conn);
            } else if (choice == "8") {
                searchRestaurantsSafe(conn);
            } else if (choice == "9") {
                vulnerableSearchDemo(conn);
            } else if (choice == "0" || choice == "q" || choice == "exit") {
                std::cout << "До свидания!\n";
                return;
            } else {
                std::cout << "Неизвестный пункт меню, повторите ввод.\n";
            }
        } catch (const std::exception& ex) {
            std::cout << "Ошибка: " << ex.what() << "\n";
        }
    }
}

// ----------------------------------------------------------------------------
// Точка входа
// ----------------------------------------------------------------------------

static void printUsage(const char* program) {
    std::cout
        << "Использование: " << program << " [опции]\n"
        << "  -dsn <строка>   строка подключения к PostgreSQL (или DATABASE_URL)\n"
        << "  --all           выполнить все 10 запросов и выйти\n"
        << "  --query N       выполнить запрос с номером N (1-10) и выйти\n"
        << "  --tables        показать содержимое таблиц и выйти\n"
        << "  --help          показать эту справку\n";
}

int main(int argc, char* argv[]) {
    std::string dsn;
    const char* envDsn = std::getenv("DATABASE_URL");
    if (envDsn != nullptr) {
        dsn = envDsn;
    }
    if (dsn.empty()) {
        dsn = "postgres://postgres:postgres@localhost:5432/food_delivery?sslmode=disable";
    }

    bool runAllFlag = false;
    bool tablesFlag = false;
    int queryNumber = 0;

    try {
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if ((arg == "-dsn" || arg == "--dsn") && i + 1 < argc) {
                dsn = argv[++i];
            } else if (arg == "--all") {
                runAllFlag = true;
            } else if (arg == "--query" && i + 1 < argc) {
                queryNumber = parseIntStrict(argv[++i], "некорректный номер запроса");
            } else if (arg == "--tables") {
                tablesFlag = true;
            } else if (arg == "--help" || arg == "-h") {
                printUsage(argv[0]);
                return 0;
            } else {
                std::cerr << "Ошибка: неизвестный или неполный аргумент: " << arg << "\n";
                printUsage(argv[0]);
                return 1;
            }
        }
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << "\n";
        return 1;
    }

    PGconn* conn = PQconnectdb(dsn.c_str());
    if (PQstatus(conn) != CONNECTION_OK) {
        std::cerr << "Ошибка: нет связи с PostgreSQL: " << PQerrorMessage(conn)
                  << "\nПроверьте, что сервер запущен, БД food_delivery создана, "
                  << "а DSN указан верно (флаг -dsn или DATABASE_URL).\n";
        PQfinish(conn);
        return 1;
    }

    int exitCode = 0;
    try {
        if (runAllFlag) {
            runAllQueries(conn);
        } else if (queryNumber != 0) {
            if (queryNumber < 1 || queryNumber > static_cast<int>(queries.size())) {
                throw std::runtime_error(
                    "номер запроса должен быть от 1 до " + std::to_string(queries.size())
                );
            }
            runQuery(conn, queryNumber - 1);
        } else if (tablesFlag) {
            showTables(conn);
        } else {
            interactive(conn);
        }
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << "\n";
        exitCode = 1;
    }

    PQfinish(conn);
    return exitCode;
}
