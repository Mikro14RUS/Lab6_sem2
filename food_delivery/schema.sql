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
