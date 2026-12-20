# МИНОБРНАУКИ РОССИИ

**Новосибирский государственный технический университет**

Кафедра ________________________________

---

# ОТЧЁТ

по лабораторной работе №6

по дисциплине «Программирование»

## «Базы данных»

### Тема базы данных: «Сервис доставки еды»

Выполнил: студент группы __________ ____________________ / ____________ /

Проверил: ____________________ / ____________ /

Новосибирск — 2026

---

## 1. Цель работы

Изучение СУБД PostgreSQL и практическое использование PostgreSQL для хранения и обработки данных.

Задание по ТЗ:

1. Создать базу данных и таблицы в СУБД PostgreSQL.
2. Интегрировать базу данных в программу на C++, Go или Rust.
3. Написать запросы к базе данных.
4. Подготовить отчёт и ответы на теоретические вопросы.

Выбранный язык программирования — **C++ (стандарт C++17)**, библиотека подключения к PostgreSQL — **libpq** (официальный C-API PostgreSQL). Выбранная СУБД — **PostgreSQL 16**.

---

## 2. Тема БД и содержимое таблиц

### 2.1. Описание предметной области

Разработана база данных **«Сервис доставки еды»**. В сервисе:

- **клиенты** (`customers`) заказывают еду;
- **рестораны** (`restaurants`) предлагают меню из **блюд** (`menu_items`);
- заказ (`orders`) оформляется клиентом в одном ресторане, заказ доставляет **курьер** (`couriers`);
- состав заказа хранится в **позициях** (`order_items`) с фиксацией количества и цены на момент заказа;
- к доставленному заказу клиент может оставить **отзыв** (`reviews`) с оценкой 1–5 и комментарием.

В базе **7 таблиц** (требование ТЗ — минимум 5). Все таблицы связаны внешними ключами.

### 2.2. Таблицы и их поля

#### Таблица `customers` — клиенты

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Идентификатор клиента |
| `full_name` | `VARCHAR(100)` | `NOT NULL` | ФИО клиента |
| `phone` | `VARCHAR(20)` | `NOT NULL`, `UNIQUE` | Телефон |
| `email` | `VARCHAR(100)` | `NOT NULL`, `UNIQUE` | Электронная почта |
| `address` | `VARCHAR(200)` | `NOT NULL` | Адрес доставки |
| `created_at` | `TIMESTAMP` | `NOT NULL DEFAULT CURRENT_TIMESTAMP` | Дата регистрации |

#### Таблица `restaurants` — рестораны

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Идентификатор ресторана |
| `name` | `VARCHAR(100)` | `NOT NULL`, `UNIQUE` | Название ресторана |
| `cuisine` | `VARCHAR(50)` | `NOT NULL` | Тип кухни |
| `address` | `VARCHAR(200)` | `NOT NULL` | Адрес ресторана |
| `rating` | `NUMERIC(2,1)` | `NOT NULL`, `CHECK (rating BETWEEN 0 AND 5)` | Рейтинг ресторана |
| `delivery_fee` | `NUMERIC(10,2)` | `NOT NULL DEFAULT 0`, `CHECK (delivery_fee >= 0)` | Плата за доставку |

#### Таблица `couriers` — курьеры

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Идентификатор курьера |
| `full_name` | `VARCHAR(100)` | `NOT NULL` | ФИО курьера |
| `phone` | `VARCHAR(20)` | `NOT NULL`, `UNIQUE` | Телефон |
| `transport` | `VARCHAR(30)` | `NOT NULL`, `CHECK (transport IN (...))` | Транспорт: велосипед, скутер, автомобиль, пешком |
| `rating` | `NUMERIC(2,1)` | `NOT NULL DEFAULT 5.0`, `CHECK` | Рейтинг курьера |
| `hired_at` | `DATE` | `NOT NULL` | Дата приёма на работу |

#### Таблица `menu_items` — блюда меню

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Идентификатор блюда |
| `restaurant_id` | `INTEGER` | `NOT NULL REFERENCES restaurants(id) ON DELETE CASCADE` | Ресторан, которому принадлежит блюдо |
| `name` | `VARCHAR(100)` | `NOT NULL`, `UNIQUE (restaurant_id, name)` | Название блюда |
| `category` | `VARCHAR(50)` | `NOT NULL` | Категория (суп, пицца, напиток и т.д.) |
| `price` | `NUMERIC(10,2)` | `NOT NULL CHECK (price > 0)` | Текущая цена |
| `available` | `BOOLEAN` | `NOT NULL DEFAULT TRUE` | Доступность для заказа |

#### Таблица `orders` — заказы

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Номер заказа |
| `customer_id` | `INTEGER` | `NOT NULL REFERENCES customers(id) ON DELETE RESTRICT` | Клиент |
| `restaurant_id` | `INTEGER` | `NOT NULL REFERENCES restaurants(id) ON DELETE RESTRICT` | Ресторан |
| `courier_id` | `INTEGER` | `REFERENCES couriers(id) ON DELETE SET NULL` | Курьер (может быть не назначен) |
| `status` | `VARCHAR(20)` | `NOT NULL DEFAULT 'новый'`, `CHECK` по списку статусов | Статус заказа |
| `order_date` | `TIMESTAMP` | `NOT NULL DEFAULT CURRENT_TIMESTAMP` | Время оформления |
| `delivered_at` | `TIMESTAMP` | `CHECK (delivered_at IS NULL OR delivered_at >= order_date)` | Время доставки |
| `total_amount` | `NUMERIC(10,2)` | `NOT NULL DEFAULT 0 CHECK (total_amount >= 0)` | Сумма заказа (поддерживается триггером) |

Допустимые статусы: `новый`, `готовится`, `в пути`, `доставлен`, `отменён`.

#### Таблица `order_items` — позиции заказа

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Идентификатор позиции |
| `order_id` | `INTEGER` | `NOT NULL REFERENCES orders(id) ON DELETE CASCADE` | Заказ |
| `menu_item_id` | `INTEGER` | `NOT NULL REFERENCES menu_items(id) ON DELETE RESTRICT` | Блюдо |
| `quantity` | `INTEGER` | `NOT NULL CHECK (quantity > 0)` | Количество порций |
| `price_at_order` | `NUMERIC(10,2)` | `NOT NULL CHECK (price_at_order > 0)` | Цена на момент оформления |

Ограничение `UNIQUE (order_id, menu_item_id)` не позволяет дважды хранить одно и то же блюдо в одном заказе (при повторном добавлении количество суммируется).

#### Таблица `reviews` — отзывы

| Поле | Тип | Ограничения | Назначение |
|---|---|---|---|
| `id` | `SERIAL` | `PRIMARY KEY` | Идентификатор отзыва |
| `order_id` | `INTEGER` | `NOT NULL UNIQUE REFERENCES orders(id) ON DELETE CASCADE` | Заказ (не более одного отзыва на заказ) |
| `rating` | `INTEGER` | `NOT NULL CHECK (rating BETWEEN 1 AND 5)` | Оценка |
| `comment` | `TEXT` | — | Комментарий |
| `created_at` | `TIMESTAMP` | `NOT NULL DEFAULT CURRENT_TIMESTAMP` | Время создания |

### 2.3. Тестовые данные

В `schema.sql` загружены:

- 8 клиентов (клиенты 7 и 8 не имеют заказов; клиенты 1 и 4 имеют одинаковый адрес для проверки запроса поиска дубликатов);
- 5 ресторанов;
- 4 курьера;
- 20 блюд (5 блюд никогда не заказывались);
- 14 заказов в разных статусах (`доставлен`, `отменён`, `в пути`, `новый`);
- 27 позиций заказа;
- 10 отзывов к доставленным заказам (один доставленный заказ намеренно оставлен без отзыва, чтобы в программе можно было добавить отзыв).

---

## 3. Схема БД

### 3.1. ER-диаграмма

```mermaid
erDiagram
    customers ||--o{ orders : "оформляет"
    restaurants ||--o{ orders : "принимает"
    couriers |o--o{ orders : "доставляет"
    restaurants ||--o{ menu_items : "содержит"
    orders ||--o{ order_items : "включает"
    menu_items ||--o{ order_items : "входит в"
    orders ||--o| reviews : "получает"

    customers {
        int id PK
        varchar full_name
        varchar phone UK
        varchar email UK
        varchar address
        timestamp created_at
    }
    restaurants {
        int id PK
        varchar name UK
        varchar cuisine
        varchar address
        numeric rating
        numeric delivery_fee
    }
    couriers {
        int id PK
        varchar full_name
        varchar phone UK
        varchar transport
        numeric rating
        date hired_at
    }
    menu_items {
        int id PK
        int restaurant_id FK
        varchar name
        varchar category
        numeric price
        boolean available
    }
    orders {
        int id PK
        int customer_id FK
        int restaurant_id FK
        int courier_id FK
        varchar status
        timestamp order_date
        timestamp delivered_at
        numeric total_amount
    }
    order_items {
        int id PK
        int order_id FK
        int menu_item_id FK
        int quantity
        numeric price_at_order
    }
    reviews {
        int id PK
        int order_id FK "UK"
        int rating
        text comment
        timestamp created_at
    }
```

### 3.2. Текстовое описание связей

- `customers (1) ──< orders (N)` по `orders.customer_id → customers.id`;
- `restaurants (1) ──< orders (N)` по `orders.restaurant_id → restaurants.id`;
- `couriers (1) ──< orders (N)` по `orders.courier_id → couriers.id` (`NULL` допустим);
- `restaurants (1) ──< menu_items (N)` по `menu_items.restaurant_id → restaurants.id`;
- `orders (1) ──< order_items (N)` по `order_items.order_id → orders.id`;
- `menu_items (1) ──< order_items (N)` по `order_items.menu_item_id → menu_items.id`;
- `orders (1) ── 0..1 reviews` по `reviews.order_id → orders.id` (`UNIQUE`).

### 3.3. Индексы

Для ускорения соединений и фильтрации созданы индексы:

- `idx_menu_items_restaurant` по `menu_items(restaurant_id)`;
- `idx_orders_customer`, `idx_orders_restaurant`, `idx_orders_courier`, `idx_orders_status`;
- `idx_order_items_order`, `idx_order_items_menu_item`.

### 3.4. Триггер пересчёта суммы заказа

Функция `recalc_order_total()` и триггер `trg_order_items_total` (`AFTER INSERT OR UPDATE OR DELETE ON order_items`) автоматически пересчитывают `orders.total_amount = SUM(quantity * price_at_order)` при любом изменении позиций заказа. Это демонстрирует серверную бизнес-логику и избавляет приложение от ручной синхронизации суммы.

Полный листинг схемы приведён в **Приложении А**.

---

## 4. Алгоритм и работа программы

### 4.1. Алгоритм выполнения работы

1. Проанализирована предметная область «доставка еды», выделены сущности и связи.
2. Создана БД `food_delivery` и 7 таблиц в PostgreSQL (`schema.sql`), заданы PK/FK, `CHECK`, `UNIQUE`, индексы, триггер.
3. БД заполнена тестовыми данными, проверены запросы в `psql` (`queries.sql`).
4. На языке **C++17** написана консольная программа `main.cpp`, подключающаяся к PostgreSQL через библиотеку **libpq** (`#include <libpq-fe.h>`, `PQconnectdb`, `PQexec`, `PQexecParams`).
5. Реализованы 10 различных запросов (проверка требований ТЗ: `JOIN`, `WHERE`, `HAVING`, агрегаты, подзапрос, `UNION`, поиск дубликатов).
6. Реализованы операции изменения данных: добавление заказа в транзакции, изменение статуса, удаление заказа, добавление отзыва.
7. Добавлены безопасный параметризованный поиск и учебная демонстрация SQL-инъекции.
8. Проведено тестирование на исходных данных и после изменения данных, результаты зафиксированы в отчёте.

### 4.2. Структура программы и назначение функций

| Функция / элемент | Назначение |
|---|---|
| `struct Query`, `queries` | Массив из 10 запросов: заголовок, описание, SQL-текст (raw string literals `R"SQL(...)SQL"`) |
| `main()` | Разбор аргументов (`-dsn`, `--all`, `--query`, `--tables`, `--help`), подключение через `PQconnectdb`, проверка `PQstatus` |
| `execSql` / `execParams` | Обёртки для `PQexec` и `PQexecParams` с проверкой статуса `PGresult` и RAII (`std::unique_ptr<PGresult, PQclear>`) |
| `printTable` | Универсальный вывод результата `SELECT` в виде выровненной таблицы (ширина считается в UTF-8 символах) |
| `runQuery(conn, i)` / `runAllQueries(conn)` | Выполнение одного или всех запросов, вывод результата |
| `showTables(conn)` | Вывод количества строк и первых 10 строк каждой из 7 таблиц |
| `interactive(conn)` | Главное меню программы |
| `interactiveQuery(conn)` | Выбор запроса по номеру в меню |
| `listCustomers`, `listRestaurants`, `listCouriers`, `listOrders` | Вспомогательный вывод справочников для операций |
| `addOrder` | Добавление заказа в транзакции с позициями (`INSERT ... RETURNING`, `ON CONFLICT`) |
| `updateOrderStatus` | Изменение статуса заказа, автозаполнение `delivered_at` при статусе «доставлен» |
| `deleteOrder` | Удаление заказа с подтверждением (каскадное удаление позиций и отзыва) |
| `addReview` | Добавление отзыва только к доставленному заказу без отзыва |
| `searchRestaurantsSafe` | Безопасный поиск по названию с параметром `$1` через `PQexecParams` |
| `vulnerableSearchDemo` | Учебная демонстрация SQL-инъекции через конкатенацию строк (в транзакции с откатом) |
| `readLine`, `readInt`, `parseIntStrict` | Ввод строки/целого числа с валидацией |
| `existsRow(conn, table, id)` | Проверка существования записи по `id` параметризованным запросом |

### 4.3. Подключение к БД

```cpp
PGconn* conn = PQconnectdb(dsn.c_str());
if (PQstatus(conn) != CONNECTION_OK) {
    std::cerr << "Ошибка: нет связи с PostgreSQL: " << PQerrorMessage(conn) << "\n";
    PQfinish(conn);
    return 1;
}
```

Строка подключения задаётся аргументом `-dsn` или переменной окружения `DATABASE_URL`. Пример:

```
postgres://postgres:postgres@localhost:5432/food_delivery?sslmode=disable
```

Программа проверяет соединение через `PQstatus()` и выводит понятное сообщение при ошибке. По завершении вызывается `PQfinish(conn)`.

### 4.4. Параметризованные запросы

Все операции изменения данных и безопасный поиск выполняются через `PQexecParams`, который передаёт значения отдельно от текста SQL:

```cpp
const char* values[1] = { fragment.c_str() };
PGresult* res = PQexecParams(
    conn,
    "SELECT id, name, cuisine, rating, delivery_fee "
    "FROM restaurants WHERE name ILIKE '%' || $1 || '%' ORDER BY name",
    1, nullptr, values, nullptr, nullptr, 0
);
```

Для `NULL`-параметров (например, отсутствующий курьер или пустой комментарий) в массив `paramValues` передаётся `nullptr`. Для получения результата используется RAII-обёртка `ResultPtr`, автоматически вызывающая `PQclear`.

### 4.5. Работа с транзакцией в `addOrder`

1. Выводятся списки клиентов, ресторанов, курьеров; вводятся их ID и проверяется существование записей (`existsRow`).
2. Выводится меню выбранного ресторана (доступные блюда).
3. Открывается транзакция: `execSql(conn, "BEGIN", ...)`.
4. Вставляется заказ параметризованным запросом:
   ```sql
   INSERT INTO orders (customer_id, restaurant_id, courier_id, status)
   VALUES ($1, $2, $3, 'новый') RETURNING id;
   ```
5. В цикле вводятся ID блюд и количество. Проверяется, что блюдо принадлежит выбранному ресторану и доступно; цена берётся из БД. Позиция добавляется:
   ```sql
   INSERT INTO order_items (order_id, menu_item_id, quantity, price_at_order)
   VALUES ($1, $2, $3, $4)
   ON CONFLICT (order_id, menu_item_id)
   DO UPDATE SET quantity = order_items.quantity + EXCLUDED.quantity;
   ```
   Триггер автоматически пересчитывает `orders.total_amount`.
6. Если не добавлено ни одной позиции — выбрасывается ошибка, в блоке `catch` выполняется `ROLLBACK`, заказ не создаётся.
7. При успехе выполняется `COMMIT`, программа читает итоговую сумму и выводит сообщение.

### 4.6. Обновление статуса и удаление

- `updateOrderStatus`: параметризованный `UPDATE orders SET status = $1, delivered_at = CASE WHEN $2 = 'доставлен' THEN COALESCE(delivered_at, CURRENT_TIMESTAMP) ELSE NULL END WHERE id = $3`. По `PQcmdTuples(result)` проверяется число обновлённых строк — если 0, выводится «заказ не найден».
- `deleteOrder`: запрашивается подтверждение (`y/N`), затем `DELETE FROM orders WHERE id = $1`. Позиции и отзыв удаляются благодаря `ON DELETE CASCADE`.

### 4.7. Добавление отзыва

- Выводятся доставленные заказы без отзыва (`LEFT JOIN reviews ... WHERE rv.id IS NULL`).
- Проверяется, что заказ существует, имеет статус `доставлен` и ещё не имеет отзыва.
- Оценка проверяется на диапазон 1–5.
- Вставка выполняется параметризованно: `INSERT INTO reviews (order_id, rating, comment) VALUES ($1, $2, $3)`.

### 4.8. Безопасность: параметризация и SQL-инъекция

- Все операции изменения данных и безопасный поиск используют `PQexecParams` с плейсхолдерами `$1, $2, ...` — libpq передаёт значения отдельно от текста SQL, что исключает SQL-инъекции.
- Пункт меню 8 (`searchRestaurantsSafe`) выполняет:
  ```sql
  SELECT id, name, cuisine, rating, delivery_fee
  FROM restaurants
  WHERE name ILIKE '%' || $1 || '%'
  ORDER BY name;
  ```
  При вводе `x' OR '1'='1` возвращается 0 строк, так как это просто подстрока названия.
- Пункт меню 9 (`vulnerableSearchDemo`) намеренно строит уязвимый запрос конкатенацией:
  ```cpp
  std::string sqlText =
      "SELECT id, name, cuisine, rating, delivery_fee FROM restaurants WHERE name = '" +
      input + "' ORDER BY id";
  PGresult* raw = PQexec(conn, sqlText.c_str());
  ```
  При вводе `x' OR '1'='1` возвращаются все 5 ресторанов. Демонстрация выполняется внутри транзакции с последующим `ROLLBACK` и запретом символа `;`, чтобы не нанести вред БД. В реальных программах так делать нельзя — используется только параметризация.

### 4.9. Сборка и запуск программы

```bash
# зависимости (Ubuntu/Debian)
sudo apt install postgresql postgresql-contrib libpq-dev

# создание БД
createdb food_delivery
psql -d food_delivery -f schema.sql

# сборка (Makefile использует g++ -std=c++17 и libpq)
make

# запуск
./food_delivery -dsn "postgres://postgres:postgres@localhost:5432/food_delivery?sslmode=disable"
```

Режимы без меню:

```bash
./food_delivery -dsn "..." --all       # все 10 запросов
./food_delivery -dsn "..." --query 5   # один запрос
./food_delivery -dsn "..." --tables    # содержимое таблиц
```

Makefile автоматически получает флаги `libpq` через `pkg-config`, а при его отсутствии использует стандартные пути Debian/Ubuntu (`-I/usr/include/postgresql -lpq`).

---

## 5. Запросы к БД

Всего написано **10 различных по цели запросов** (требование ТЗ). Полные тексты — в **Приложении Б** (`queries.sql`) и в массиве `queries` файла `main.cpp`.

| № | Назначение запроса | Использованные конструкции | Покрытие требований ТЗ |
|---|---|---|---|
| 1 | Выручка, число заказов, средний чек и средняя оценка по отзывам для каждого ресторана | `LEFT JOIN` (orders, reviews), `GROUP BY`, `COUNT`, `SUM`, `AVG`, `COALESCE`, `ROUND`, `ORDER BY` | JOIN, агрегаты |
| 2 | Рестораны со средним чеком доставленных заказов выше 1100 | `JOIN`, `WHERE`, `GROUP BY`, `HAVING`, `AVG` | JOIN, WHERE, HAVING, агрегат |
| 3 | Топ-5 самых продаваемых блюд | 4 `JOIN`, `WHERE`, `GROUP BY`, `SUM`, `ORDER BY`, `LIMIT` | JOIN, WHERE, агрегат, сложный запрос |
| 4 | Клиенты, не сделавшие ни одного заказа | `LEFT JOIN`, `WHERE ... IS NULL` | JOIN, WHERE |
| 5 | Клиенты с двумя и более заказами и их суммарные траты | `JOIN`, `GROUP BY`, `HAVING COUNT >= 2`, `SUM` | JOIN, HAVING, агрегаты |
| 6 | Доставленные заказы дороже среднего чека | `JOIN`, `WHERE`, подзапрос со скалярным `AVG`, `ORDER BY` | JOIN, WHERE, подзапрос, агрегат |
| 7 | Среднее время доставки по курьерам (в минутах) | `JOIN`, `WHERE`, `GROUP BY`, `AVG`, `EXTRACT(EPOCH ...)`, `ROUND` | JOIN, WHERE, агрегат |
| 8 | Блюда, которые ни разу не заказывали | `JOIN`, `LEFT JOIN`, `WHERE ... IS NULL` | JOIN, WHERE |
| 9 | Поиск дубликатов: клиенты с одинаковым адресом | `GROUP BY`, `HAVING COUNT(*) > 1`, `STRING_AGG` | HAVING, агрегат, поиск дубликатов |
| 10 | Рестораны с рейтингом ≥ 4.5 и курьеры с рейтингом ≥ 4.8 | `UNION ALL`, `WHERE`, `ORDER BY` | UNION, WHERE, разнообразие команд |

Требования ТЗ к запросам выполнены:

- 10 запросов, различающихся по цели — да;
- `JOIN` и вариации (`INNER JOIN`, `LEFT JOIN`) — да (запросы 1–8);
- `WHERE`/`HAVING` — да (запросы 2, 3, 4, 5, 6, 7, 8, 10);
- агрегатные функции — да (`COUNT`, `SUM`, `AVG`, `STRING_AGG`);
- разнообразие и сложные запросы — да (подзапрос, `UNION ALL`, `EXTRACT`, `STRING_AGG`, `LIMIT`, `CASE` в коде).

---

## 6. Результаты работы программы

### 6.1. Выполнение всех 10 запросов (`--all`)

Команда:

```bash
./food_delivery -dsn "..." --all
```

Фактический вывод программы:

```
=== Запрос 1. Выручка, средний чек и отзывы по ресторанам ===
LEFT JOIN (orders, reviews), GROUP BY, агрегаты COUNT/SUM/AVG, ORDER BY.

Ресторан       Заказов  Выручка  Средний чек  Отзывов  Средняя оценка
-------------  -------  -------  -----------  -------  --------------
Пицца Мия      5        6850.00  1370.00      4        4.75
Суши Токио     2        2180.00  1090.00      2        4.50
Вкусный дом    2        2040.00  1020.00      2        4.00
Бургер Лэнд    1        1270.00  1270.00      1        3.00
Здоровое меню  1        810.00   810.00       1        5.00
(5 rows)

=== Запрос 2. Рестораны со средним чеком выше 1100 ===
JOIN, WHERE, GROUP BY, HAVING, агрегат AVG.

Ресторан     Доставлено заказов  Средний чек
-----------  ------------------  -----------
Пицца Мия    5                   1370.00
Бургер Лэнд  1                   1270.00
(2 rows)

=== Запрос 3. Топ-5 самых продаваемых блюд ===
Несколько JOIN, WHERE, GROUP BY, SUM, ORDER BY, LIMIT.

Блюдо      Ресторан     Продано штук  Сумма
---------  -----------  ------------  -------
Маргарита  Пицца Мия    5             3250.00
Карбонара  Пицца Мия    3             2100.00
Борщ       Вкусный дом  3             1050.00
Пепперони  Пицца Мия    2             1500.00
Пельмени   Вкусный дом  2             840.00
(5 rows)

=== Запрос 4. Клиенты без заказов ===
LEFT JOIN и поиск отсутствующих связей через WHERE ... IS NULL.

ID  Клиент          Телефон           Email
--  --------------  ----------------  ------------------
7   Жанна Лебедева  +7-913-100-07-07  zhanna@example.com
8   Захар Морозов   +7-913-100-08-08  zakhar@example.com
(2 rows)

=== Запрос 5. Клиенты с двумя и более заказами ===
JOIN, GROUP BY, HAVING COUNT >= 2, SUM.

Клиент             Заказов  Общая сумма
-----------------  -------  -----------
Дарья Попова       3        3660.00
Виктория Смирнова  2        3190.00
Анна Иванова       3        3170.00
Борис Петров       3        2310.00
Григорий Кузнецов  2        2260.00
(5 rows)

=== Запрос 6. Доставленные заказы дороже среднего чека ===
JOIN, WHERE, подзапрос с агрегатом AVG, ORDER BY.

Заказ  Клиент             Ресторан     Сумма
-----  -----------------  -----------  -------
8      Виктория Смирнова  Пицца Мия    2000.00
13     Дарья Попова       Пицца Мия    1450.00
6      Дарья Попова       Пицца Мия    1400.00
1      Анна Иванова       Пицца Мия    1350.00
4      Григорий Кузнецов  Бургер Лэнд  1270.00
(5 rows)

=== Запрос 7. Среднее время доставки по курьерам ===
JOIN, WHERE, GROUP BY, AVG, функции EXTRACT/EPOCH.

Курьер         Транспорт   Доставок  Среднее время, мин
-------------  ----------  --------  ------------------
Иван Смирнов   велосипед   4         38.3
Ольга Зайцева  пешком      2         42.5
Мария Волкова  скутер      4         43.8
Пётр Орлов     автомобиль  1         55.0
(4 rows)

=== Запрос 8. Блюда, которые ни разу не заказывали ===
JOIN, LEFT JOIN, WHERE ... IS NULL.

ID  Ресторан       Блюдо              Цена
--  -------------  -----------------  ------
4   Вкусный дом    Морс клюквенный    150.00
20  Здоровое меню  Овсяная каша       260.00
18  Здоровое меню  Тофу-боул          560.00
8   Пицца Мия      Итальянский салат  450.00
12  Суши Токио     Зелёный чай        120.00
(5 rows)

=== Запрос 9. Поиск дубликатов: одинаковые адреса клиентов ===
GROUP BY, HAVING COUNT(*) > 1, строковая агрегатная функция STRING_AGG.

Адрес           Клиентов  Клиенты
--------------  --------  -------------------------------
ул. Ленина, 10  2         Анна Иванова, Григорий Кузнецов
(1 rows)

=== Запрос 10. Рестораны и курьеры с высоким рейтингом ===
Объединение результатов двух запросов через UNION ALL и WHERE.

Тип       Название       Рейтинг
--------  -------------  -------
Курьер    Иван Смирнов   4.9
Курьер    Мария Волкова  4.8
Ресторан  Пицца Мия      4.8
Ресторан  Здоровое меню  4.7
Ресторан  Вкусный дом    4.6
(5 rows)
```

### 6.2. Проверка операций изменения данных и демонстрации инъекции

Ниже приведены ключевые сообщения из интерактивного теста (пункты меню 4 → 5 → 7 → 8 → 9 → 6 → 0):

```text
=== Добавление заказа ===
... выбор клиента 1 (Анна Иванова), ресторана 2 (Пицца Мия), курьера 1,
    блюдо 5 «Маргарита» — 2 шт., блюдо 7 «Карбонара» — 1 шт. ...
Заказ №15 успешно создан. Итоговая сумма: 2000.00 руб.

=== Изменение статуса заказа ===
Статус заказа №15 изменён на «доставлен».

=== Добавление отзыва ===
Отзыв к заказу №15 добавлен.

=== Безопасный параметризованный поиск ===
Введите часть названия ресторана: Пицца
2   Пицца Мия  итальянская  4.8  99.00
(1 rows)

=== УЧЕБНАЯ ДЕМОНСТРАЦИЯ SQL-ИНЪЕКЦИИ ===
Введите название (пример инъекции: x' OR '1'='1): x' OR '1'='1

Сформированный SQL:
SELECT id, name, cuisine, rating, delivery_fee FROM restaurants WHERE name = 'x' OR '1'='1' ORDER BY id

Результат:
1   Вкусный дом    русская         4.6     150.00
2   Пицца Мия      итальянская     4.8     99.00
3   Суши Токио     японская        4.3     199.00
4   Бургер Лэнд    американская    4.1     120.00
5   Здоровое меню  вегетарианская  4.7     170.00
(5 rows)

=== Удаление заказа ===
Удалить заказ и связанные позиции/отзыв? (y/N): y
Заказ №15 удалён (позиции и отзыв удалены каскадно).
```

После удаления заказа №15 количество строк в таблицах вернулось к исходному: `orders` — 14, `order_items` — 27, `reviews` — 10.

### 6.3. Просмотр таблиц (`--tables`)

Программа выводит количество строк и первые 10 строк каждой таблицы:

```text
--- Таблица customers (строк: 8) ---
--- Таблица restaurants (строк: 5) ---
--- Таблица couriers (строк: 4) ---
--- Таблица menu_items (строк: 20) ---
--- Таблица orders (строк: 14) ---
--- Таблица order_items (строк: 27) ---
--- Таблица reviews (строк: 10) ---
```

### 6.4. Тестирование на различных исходных данных

Проверено:

1. **Свежая БД.** `schema.sql` пересоздаёт таблицы и загружает тестовые данные; все 10 запросов выполняются без ошибок, результаты соответствуют данным.
2. **Создание заказа.** Добавлен заказ №15 из двух наименований (2 × 650 + 1 × 700); триггер автоматически установил `total_amount = 2000.00`.
3. **Изменение статуса.** Заказ №15 переведён в статус «доставлен», `delivered_at` заполнен текущим временем.
4. **Добавление отзыва.** Отзыв к заказу №15 успешно добавлен; повторный отзыв к тому же заказу отклоняется проверкой (`eligible = false`) и ограничением `UNIQUE`.
5. **Некорректный ввод.** При неверном ID клиента/ресторана/курьера программа выводит сообщение «не найден»; при неверном номере статуса — «неверный номер статуса»; при отказе от подтверждения удаления — «Удаление отменено».
6. **Удаление.** Заказ №15 удалён, связанные позиции и отзыв удалены каскадно (`ON DELETE CASCADE`).
7. **Безопасность.** Параметризованный поиск по строке `x' OR '1'='1` возвращает 0 строк, а уязвимый демо-запрос возвращает все 5 строк — наглядно показана разница. Ввод с символом `;` в учебной демонстрации блокируется.

---

## 7. Вывод

В ходе лабораторной работы:

- изучена СУБД PostgreSQL и её основные возможности: типы данных, ограничения целостности, внешние ключи, индексы, транзакции, триггеры;
- спроектирована и создана реляционная БД «Сервис доставки еды» из 7 связанных таблиц в третьей нормальной форме;
- написана программа на **C++17**, интегрированная с PostgreSQL через **libpq** (`PQconnectdb`, `PQexec`, `PQexecParams`);
- реализованы 10 различных запросов с `JOIN`, `WHERE`, `HAVING`, агрегатными функциями, подзапросом, `UNION ALL` и поиском дубликатов;
- реализованы транзакционные операции добавления заказа, изменения статуса, удаления и добавления отзыва;
- показаны параметризованные запросы как защита от SQL-инъекций и учебная демонстрация уязвимости.

Цель работы достигнута.

---

## Приложение А. Листинг `schema.sql`

```sql
-- ============================================================================
-- Лабораторная работа №6. Базы данных (PostgreSQL)
-- Тема БД: «Сервис доставки еды»
-- Файл: schema.sql
-- Назначение: создание таблиц, связей, ограничений, индексов, триггера
--             и заполнение базы тестовыми данными.
--
-- Запуск:
--   createdb food_delivery
--   psql -d food_delivery -f schema.sql
-- ============================================================================

BEGIN;

-- Удаляем старые объекты, чтобы скрипт можно было запускать повторно.
DROP TABLE IF EXISTS reviews CASCADE;
DROP TABLE IF EXISTS order_items CASCADE;
DROP TABLE IF EXISTS orders CASCADE;
DROP TABLE IF EXISTS menu_items CASCADE;
DROP TABLE IF EXISTS couriers CASCADE;
DROP TABLE IF EXISTS restaurants CASCADE;
DROP TABLE IF EXISTS customers CASCADE;
DROP FUNCTION IF EXISTS recalc_order_total() CASCADE;

-- ----------------------------------------------------------------------------
-- 1. Клиенты
-- ----------------------------------------------------------------------------
CREATE TABLE customers (
    id          SERIAL PRIMARY KEY,
    full_name   VARCHAR(100) NOT NULL,
    phone       VARCHAR(20)  NOT NULL UNIQUE,
    email       VARCHAR(100) NOT NULL UNIQUE,
    address     VARCHAR(200) NOT NULL,
    created_at  TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP
);

-- ----------------------------------------------------------------------------
-- 2. Рестораны
-- ----------------------------------------------------------------------------
CREATE TABLE restaurants (
    id            SERIAL PRIMARY KEY,
    name          VARCHAR(100) NOT NULL UNIQUE,
    cuisine       VARCHAR(50)  NOT NULL,
    address       VARCHAR(200) NOT NULL,
    rating        NUMERIC(2, 1) NOT NULL CHECK (rating BETWEEN 0 AND 5),
    delivery_fee  NUMERIC(10, 2) NOT NULL DEFAULT 0 CHECK (delivery_fee >= 0)
);

-- ----------------------------------------------------------------------------
-- 3. Курьеры
-- ----------------------------------------------------------------------------
CREATE TABLE couriers (
    id         SERIAL PRIMARY KEY,
    full_name  VARCHAR(100) NOT NULL,
    phone      VARCHAR(20)  NOT NULL UNIQUE,
    transport  VARCHAR(30)  NOT NULL
               CHECK (transport IN ('велосипед', 'скутер', 'автомобиль', 'пешком')),
    rating     NUMERIC(2, 1) NOT NULL DEFAULT 5.0 CHECK (rating BETWEEN 0 AND 5),
    hired_at   DATE NOT NULL
);

-- ----------------------------------------------------------------------------
-- 4. Меню ресторанов (блюда)
-- ----------------------------------------------------------------------------
CREATE TABLE menu_items (
    id             SERIAL PRIMARY KEY,
    restaurant_id  INTEGER NOT NULL REFERENCES restaurants(id) ON DELETE CASCADE,
    name           VARCHAR(100) NOT NULL,
    category       VARCHAR(50)  NOT NULL,
    price          NUMERIC(10, 2) NOT NULL CHECK (price > 0),
    available      BOOLEAN NOT NULL DEFAULT TRUE,
    UNIQUE (restaurant_id, name)
);

-- ----------------------------------------------------------------------------
-- 5. Заказы
-- ----------------------------------------------------------------------------
CREATE TABLE orders (
    id            SERIAL PRIMARY KEY,
    customer_id   INTEGER NOT NULL REFERENCES customers(id) ON DELETE RESTRICT,
    restaurant_id INTEGER NOT NULL REFERENCES restaurants(id) ON DELETE RESTRICT,
    courier_id    INTEGER REFERENCES couriers(id) ON DELETE SET NULL,
    status        VARCHAR(20) NOT NULL DEFAULT 'новый'
                  CHECK (status IN ('новый', 'готовится', 'в пути', 'доставлен', 'отменён')),
    order_date    TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    delivered_at  TIMESTAMP,
    total_amount  NUMERIC(10, 2) NOT NULL DEFAULT 0 CHECK (total_amount >= 0),
    CHECK (delivered_at IS NULL OR delivered_at >= order_date)
);

-- ----------------------------------------------------------------------------
-- 6. Позиции заказа
-- ----------------------------------------------------------------------------
CREATE TABLE order_items (
    id              SERIAL PRIMARY KEY,
    order_id        INTEGER NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    menu_item_id    INTEGER NOT NULL REFERENCES menu_items(id) ON DELETE RESTRICT,
    quantity        INTEGER NOT NULL CHECK (quantity > 0),
    price_at_order  NUMERIC(10, 2) NOT NULL CHECK (price_at_order > 0),
    UNIQUE (order_id, menu_item_id)
);

-- ----------------------------------------------------------------------------
-- 7. Отзывы о заказах
-- ----------------------------------------------------------------------------
CREATE TABLE reviews (
    id          SERIAL PRIMARY KEY,
    order_id    INTEGER NOT NULL UNIQUE REFERENCES orders(id) ON DELETE CASCADE,
    rating      INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 5),
    comment     TEXT,
    created_at  TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
);

-- ----------------------------------------------------------------------------
-- Индексы для ускорения соединений и фильтрации
-- ----------------------------------------------------------------------------
CREATE INDEX idx_menu_items_restaurant ON menu_items(restaurant_id);
CREATE INDEX idx_orders_customer         ON orders(customer_id);
CREATE INDEX idx_orders_restaurant       ON orders(restaurant_id);
CREATE INDEX idx_orders_courier          ON orders(courier_id);
CREATE INDEX idx_orders_status           ON orders(status);
CREATE INDEX idx_order_items_order       ON order_items(order_id);
CREATE INDEX idx_order_items_menu_item   ON order_items(menu_item_id);

-- ----------------------------------------------------------------------------
-- Триггер автоматического пересчёта суммы заказа при изменении позиций.
-- Это избавляет программу от ручной синхронизации поля orders.total_amount.
-- ----------------------------------------------------------------------------
CREATE OR REPLACE FUNCTION recalc_order_total() RETURNS TRIGGER AS $$
BEGIN
    IF TG_OP IN ('UPDATE', 'DELETE') THEN
        UPDATE orders
        SET total_amount = COALESCE((
            SELECT SUM(quantity * price_at_order)
            FROM order_items
            WHERE order_id = OLD.order_id
        ), 0)
        WHERE id = OLD.order_id;
    END IF;

    IF TG_OP IN ('INSERT', 'UPDATE') THEN
        UPDATE orders
        SET total_amount = COALESCE((
            SELECT SUM(quantity * price_at_order)
            FROM order_items
            WHERE order_id = NEW.order_id
        ), 0)
        WHERE id = NEW.order_id;
    END IF;

    RETURN NULL;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_order_items_total
AFTER INSERT OR UPDATE OR DELETE ON order_items
FOR EACH ROW EXECUTE FUNCTION recalc_order_total();

-- ============================================================================
-- ТЕСТОВЫЕ ДАННЫЕ
-- ============================================================================

-- Клиенты (ID 1..8). Клиенты 7 и 8 не имеют заказов.
-- Клиенты 1 и 4 живут по одному адресу — пример дубликата для запроса №9.
INSERT INTO customers (full_name, phone, email, address) VALUES
('Анна Иванова',      '+7-913-100-01-01', 'anna@example.com',     'ул. Ленина, 10'),
('Борис Петров',      '+7-913-100-02-02', 'boris@example.com',    'ул. Мира, 5'),
('Виктория Смирнова', '+7-913-100-03-03', 'victoria@example.com', 'ул. Советская, 7'),
('Григорий Кузнецов', '+7-913-100-04-04', 'grigory@example.com',  'ул. Ленина, 10'),
('Дарья Попова',      '+7-913-100-05-05', 'darya@example.com',    'ул. Гагарина, 3'),
('Евгений Соколов',   '+7-913-100-06-06', 'evgeny@example.com',   'ул. Победы, 12'),
('Жанна Лебедева',    '+7-913-100-07-07', 'zhanna@example.com',   'ул. Садовая, 8'),
('Захар Морозов',     '+7-913-100-08-08', 'zakhar@example.com',   'ул. Северная, 4');

-- Рестораны (ID 1..5)
INSERT INTO restaurants (name, cuisine, address, rating, delivery_fee) VALUES
('Вкусный дом',     'русская',        'ул. Центральная, 1', 4.6, 150.00),
('Пицца Мия',       'итальянская',    'пр. Мира, 20',       4.8,  99.00),
('Суши Токио',      'японская',       'ул. Восточная, 9',   4.3, 199.00),
('Бургер Лэнд',     'американская',   'ул. Западная, 14',   4.1, 120.00),
('Здоровое меню',   'вегетарианская', 'ул. Парковая, 6',    4.7, 170.00);

-- Курьеры (ID 1..4)
INSERT INTO couriers (full_name, phone, transport, rating, hired_at) VALUES
('Иван Смирнов',  '+7-913-200-01-01', 'велосипед',  4.9, '2024-03-15'),
('Мария Волкова', '+7-913-200-02-02', 'скутер',     4.8, '2024-06-01'),
('Пётр Орлов',    '+7-913-200-03-03', 'автомобиль', 4.6, '2023-11-20'),
('Ольга Зайцева', '+7-913-200-04-04', 'пешком',     4.7, '2025-02-10');

-- Блюда (ID 1..20). Позиции 4, 8, 12, 18, 20 никогда не заказывались.
INSERT INTO menu_items (restaurant_id, name, category, price, available) VALUES
(1, 'Борщ',                  'суп',        350.00, TRUE),
(1, 'Пельмени',              'горячее',    420.00, TRUE),
(1, 'Блины с творогом',      'десерт',     250.00, TRUE),
(1, 'Морс клюквенный',       'напиток',    150.00, TRUE),

(2, 'Маргарита',             'пицца',      650.00, TRUE),
(2, 'Пепперони',             'пицца',      750.00, TRUE),
(2, 'Карбонара',             'паста',      700.00, TRUE),
(2, 'Итальянский салат',     'салат',      450.00, TRUE),

(3, 'Филадельфия',           'роллы',      890.00, TRUE),
(3, 'Калифорния',            'роллы',      690.00, TRUE),
(3, 'Мисо-суп',              'суп',        300.00, TRUE),
(3, 'Зелёный чай',           'напиток',    120.00, TRUE),

(4, 'Классический бургер',   'бургер',     550.00, TRUE),
(4, 'Чизбургер',             'бургер',     620.00, TRUE),
(4, 'Картофель фри',         'гарнир',     220.00, TRUE),
(4, 'Молочный коктейль',     'напиток',    280.00, TRUE),

(5, 'Салат с киноа',         'салат',      490.00, TRUE),
(5, 'Тофу-боул',             'горячее',    560.00, TRUE),
(5, 'Смузи зелёный',         'напиток',    320.00, TRUE),
(5, 'Овсяная каша',          'завтрак',    260.00, TRUE);

-- Заказы (ID 1..14).
-- Статусы: доставлен, отменён, в пути, новый — для проверки разных запросов.
INSERT INTO orders (customer_id, restaurant_id, courier_id, status, order_date, delivered_at) VALUES
(1, 2, 1, 'доставлен', '2026-11-02 12:10:00', '2026-11-02 12:48:00'),
(2, 1, 2, 'доставлен', '2026-11-03 18:20:00', '2026-11-03 19:05:00'),
(3, 3, 3, 'доставлен', '2026-11-05 13:00:00', '2026-11-05 13:55:00'),
(4, 4, 1, 'доставлен', '2026-11-07 20:00:00', '2026-11-07 20:35:00'),
(1, 1, 4, 'доставлен', '2026-11-10 11:30:00', '2026-11-10 12:10:00'),
(5, 2, 2, 'доставлен', '2026-11-12 19:15:00', '2026-11-12 19:50:00'),
(2, 4, 3, 'отменён',   '2026-11-13 14:00:00', NULL),
(3, 2, 1, 'доставлен', '2026-11-15 12:40:00', '2026-11-15 13:25:00'),
(5, 5, 4, 'доставлен', '2026-11-18 09:10:00', '2026-11-18 09:55:00'),
(4, 3, 2, 'доставлен', '2026-11-20 20:30:00', '2026-11-20 21:25:00'),
(1, 4, 3, 'в пути',    '2026-12-17 19:00:00', NULL),
(2, 1, 1, 'новый',     '2026-12-18 12:00:00', NULL),
(5, 2, 2, 'доставлен', '2026-12-10 13:00:00', '2026-12-10 13:40:00'),
(6, 2, 1, 'доставлен', '2026-12-11 15:30:00', '2026-12-11 16:05:00');

-- Позиции заказов (ID заказов соответствуют порядку вставки выше).
-- Сумма заказов пересчитается автоматически триггером trg_order_items_total.
INSERT INTO order_items (order_id, menu_item_id, quantity, price_at_order) VALUES
(1, 5, 1, 650.00), (1, 7, 1, 700.00),
(2, 1, 2, 350.00), (2, 2, 1, 420.00),
(3, 9, 1, 890.00), (3, 11, 1, 300.00),
(4, 13, 1, 550.00), (4, 15, 2, 220.00), (4, 16, 1, 280.00),
(5, 2, 1, 420.00), (5, 3, 2, 250.00),
(6, 6, 1, 750.00), (6, 5, 1, 650.00),
(7, 14, 1, 620.00), (7, 15, 1, 220.00),
(8, 5, 2, 650.00), (8, 7, 1, 700.00),
(9, 17, 1, 490.00), (9, 19, 1, 320.00),
(10, 10, 1, 690.00), (10, 11, 1, 300.00),
(11, 14, 1, 620.00), (11, 16, 1, 280.00),
(12, 1, 1, 350.00),
(13, 6, 1, 750.00), (13, 7, 1, 700.00),
(14, 5, 1, 650.00);

-- Отзывы только к доставленным заказам.
INSERT INTO reviews (order_id, rating, comment) VALUES
(1, 5, 'Пицца горячая, доставка быстрая'),
(2, 4, 'Вкусно, но долго ждали'),
(3, 5, 'Отличные роллы'),
(4, 3, 'Бургер остыл'),
(5, 4, 'Хороший обед'),
(6, 5, 'Лучшая пицца в городе'),
(8, 4, 'Вкусно и быстро'),
(9, 5, 'Полезно и вкусно'),
(10, 4, 'Суши свежие'),
(13, 5, 'Вкусно и быстро');
-- Заказ №14 доставлен, но отзыва пока нет — он доступен для добавления отзыва в программе.

COMMIT;
```

---

## Приложение Б. Листинг `queries.sql`

```sql
-- ============================================================================
-- Лабораторная работа №6. Базы данных (PostgreSQL)
-- Тема БД: «Сервис доставки еды»
-- Файл: queries.sql
-- Содержит 10 различных по цели запросов к БД (требование ТЗ).
--
-- Запуск:
--   psql -d food_delivery -f queries.sql
-- ============================================================================

-- ----------------------------------------------------------------------------
-- Запрос 1. Выручка, количество и средний чек доставленных заказов,
-- а также средняя оценка по отзывам для каждого ресторана.
-- Используются: LEFT JOIN (orders, reviews), GROUP BY,
-- агрегаты COUNT / SUM / AVG, ORDER BY.
-- ----------------------------------------------------------------------------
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
ORDER BY "Выручка" DESC, r.name;

-- ----------------------------------------------------------------------------
-- Запрос 2. Рестораны, у которых средний чек доставленных заказов выше 1100.
-- Используются: JOIN, WHERE, GROUP BY, HAVING, агрегат AVG.
-- ----------------------------------------------------------------------------
SELECT
    r.name                AS "Ресторан",
    COUNT(o.id)           AS "Доставлено заказов",
    ROUND(AVG(o.total_amount), 2) AS "Средний чек"
FROM restaurants r
JOIN orders o ON o.restaurant_id = r.id
WHERE o.status = 'доставлен'
GROUP BY r.id, r.name
HAVING AVG(o.total_amount) > 1100
ORDER BY "Средний чек" DESC;

-- ----------------------------------------------------------------------------
-- Запрос 3. Топ-5 самых продаваемых блюд (по количеству проданных порций).
-- Используются: несколько JOIN, WHERE, GROUP BY, SUM, ORDER BY, LIMIT.
-- ----------------------------------------------------------------------------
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
LIMIT 5;

-- ----------------------------------------------------------------------------
-- Запрос 4. Клиенты, которые ещё не сделали ни одного заказа.
-- Используются: LEFT JOIN, WHERE ... IS NULL.
-- ----------------------------------------------------------------------------
SELECT
    c.id        AS "ID",
    c.full_name AS "Клиент",
    c.phone     AS "Телефон",
    c.email     AS "Email"
FROM customers c
LEFT JOIN orders o ON o.customer_id = c.id
WHERE o.id IS NULL
ORDER BY c.id;

-- ----------------------------------------------------------------------------
-- Запрос 5. Клиенты с двумя и более заказами и их суммарные траты.
-- Используются: JOIN, GROUP BY, HAVING, агрегаты COUNT и SUM.
-- ----------------------------------------------------------------------------
SELECT
    c.full_name                  AS "Клиент",
    COUNT(o.id)                  AS "Заказов",
    COALESCE(SUM(o.total_amount), 0) AS "Общая сумма"
FROM customers c
JOIN orders o ON o.customer_id = c.id
GROUP BY c.id, c.full_name
HAVING COUNT(o.id) >= 2
ORDER BY "Общая сумма" DESC;

-- ----------------------------------------------------------------------------
-- Запрос 6. Доставленные заказы, сумма которых выше среднего чека
-- по всем доставленным заказам (подзапрос с агрегатом AVG).
-- Используются: JOIN, WHERE, подзапрос, ORDER BY.
-- ----------------------------------------------------------------------------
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
ORDER BY o.total_amount DESC;

-- ----------------------------------------------------------------------------
-- Запрос 7. Среднее время доставки по каждому курьеру (в минутах).
-- Используются: JOIN, WHERE, GROUP BY, агрегат AVG, функции даты/времени
-- EXTRACT / EPOCH.
-- ----------------------------------------------------------------------------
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
ORDER BY "Среднее время, мин";

-- ----------------------------------------------------------------------------
-- Запрос 8. Блюда, которые ни разу не заказывали (но они доступны в меню).
-- Используются: JOIN, LEFT JOIN, WHERE ... IS NULL.
-- ----------------------------------------------------------------------------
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
ORDER BY r.name, m.name;

-- ----------------------------------------------------------------------------
-- Запрос 9. Поиск дубликатов в таблице customers: одинаковые адреса
-- у разных клиентов.
-- Используются: GROUP BY, HAVING COUNT(*) > 1, строковая агрегатная функция
-- STRING_AGG.
-- ----------------------------------------------------------------------------
SELECT
    c.address                       AS "Адрес",
    COUNT(*)                        AS "Клиентов",
    STRING_AGG(c.full_name, ', ' ORDER BY c.full_name) AS "Клиенты"
FROM customers c
GROUP BY c.address
HAVING COUNT(*) > 1
ORDER BY "Клиентов" DESC, c.address;

-- ----------------------------------------------------------------------------
-- Запрос 10. Объединение результатов двух таблиц: рестораны с высоким
-- рейтингом и курьеры с высоким рейтингом.
-- Используются: UNION ALL, WHERE, ORDER BY.
-- ----------------------------------------------------------------------------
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
ORDER BY "Рейтинг" DESC, "Название";
```

---

## Приложение В. Листинг программы `main.cpp`

```cpp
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
```
