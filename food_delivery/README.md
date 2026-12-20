# Лабораторная работа №6. Базы данных — «Сервис доставки еды» (C++)

Проект выполнен по ТЗ из `../LR6 2025.pdf`:

- СУБД — **PostgreSQL**.
- Язык программы — **C++17**, библиотека **libpq** (официальный C-API PostgreSQL).
- В БД **7 связанных таблиц** (требуется минимум 5).
- В приложении реализованы **10 различных запросов** (требуется 10; JOIN, WHERE/HAVING, агрегаты, подзапрос, UNION, поиск дубликатов).
- БД интегрирована в программу: подключение через `PQconnectdb`, параметризованные запросы `PQexecParams` с плейсхолдерами `$1, $2, ...`, транзакции `BEGIN/COMMIT/ROLLBACK`, CRUD-операции.
- Дополнительно показаны безопасный параметризованный поиск и учебная демонстрация SQL-инъекции.

## Состав проекта

| Файл | Назначение |
|---|---|
| `schema.sql` | Создание таблиц, связей, ограничений, индексов, триггера и заполнение тестовыми данными |
| `queries.sql` | 10 запросов из ТЗ (можно выполнить напрямую в `psql`) |
| `main.cpp` | Консольная программа на C++17: запросы, просмотр таблиц, добавление/изменение/удаление данных, отзывы, демонстрация SQL-инъекции |
| `Makefile` | Сборка программы (`g++ -std=c++17`, подключение `libpq`) |
| `REPORT.md` | Полный отчёт по ТЗ: титульный лист, цель, тема, схема БД, листинги, результаты |
| `THEORY.md` | Ответы на 18 теоретических вопросов к защите |

## Быстрый запуск

### 1. Подготовить PostgreSQL и libpq

Пример для Ubuntu/Debian:

```bash
sudo apt install postgresql postgresql-contrib libpq-dev
sudo systemctl start postgresql
```

Задать пароль роли `postgres` (или создать отдельную роль/БД):

```bash
sudo -u postgres psql -c "ALTER USER postgres PASSWORD 'postgres';"
```

Создать БД и накатить схему:

```bash
createdb -U postgres -h localhost food_delivery
psql -U postgres -h localhost -d food_delivery -f schema.sql
```

Если используется peer-аутентификация без пароля:

```bash
sudo -u postgres createdb food_delivery
sudo -u postgres psql -d food_delivery -f schema.sql
```

### 2. Проверить запросы напрямую в psql (необязательно)

```bash
psql -U postgres -h localhost -d food_delivery -f queries.sql
```

### 3. Собрать и запустить программу

```bash
cd food_delivery
make
./food_delivery -dsn "postgres://postgres:postgres@localhost:5432/food_delivery?sslmode=disable"
```

Строку подключения можно задать через переменную окружения `DATABASE_URL`:

```bash
export DATABASE_URL="postgres://postgres:postgres@localhost:5432/food_delivery?sslmode=disable"
./food_delivery
```

Для локального подключения через Unix-socket:

```bash
./food_delivery -dsn "host=/var/run/postgresql port=5432 user=postgres dbname=food_delivery sslmode=disable"
```

Если `pkg-config` не находит `libpq`, Makefile использует стандартный путь Debian/Ubuntu `-I/usr/include/postgresql -lpq`. При необходимости параметры можно переопределить:

```bash
make LIBPQ_CFLAGS="-I/usr/include/postgresql" LIBPQ_LIBS="-lpq"
```

### Режимы без интерактива

```bash
# выполнить все 10 запросов и вывести результаты
./food_delivery -dsn "..." --all

# выполнить один запрос по номеру (1-10)
./food_delivery -dsn "..." --query 5

# показать все таблицы (первые 10 строк каждой)
./food_delivery -dsn "..." --tables

# справка
./food_delivery --help
```

## Пункты интерактивного меню

1. Выполнить все 10 запросов.
2. Выполнить один запрос по номеру.
3. Показать содержимое таблиц.
4. Добавить заказ (транзакция: выбор клиента, ресторана, курьера, блюд).
5. Изменить статус заказа (с автоматическим заполнением `delivered_at`).
6. Удалить заказ (позиции и отзыв удаляются каскадно).
7. Добавить отзыв к доставленному заказу без отзыва.
8. Найти ресторан по части названия (безопасный параметризованный запрос `$1`).
9. Учебная демонстрация SQL-инъекции (уязвимая конкатенация строк; выполняется в транзакции с откатом).
0. Выход.

## Тема БД

«Сервис доставки еды»: клиенты оформляют заказы в ресторанах, заказы содержат блюда из меню, доставку выполняют курьеры, к доставленным заказам можно оставить отзыв.

Таблицы: `customers`, `restaurants`, `couriers`, `menu_items`, `orders`, `order_items`, `reviews`.
