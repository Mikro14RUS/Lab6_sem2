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
