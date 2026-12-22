# Описание проекта (REST-API C++ RBAC)

Проект собирается **без внешних зависимостей** (кроме SQLite) и работает
на Windows, Linux и macOS

[ТЗ для индивидуального выполнения](https://github.com/mal-corp/rest-c/blob/main/src/modules/individual/README.md)

---

## Возможности

- **Многопоточность** — `httplib` обрабатывает каждый запрос в отдельном
  потоке из пула.
- **Авторизация через Bearer-токены** — с ограниченным временем жизни
  (TTL Time to Live настраивается).
- **RBAC** — Role-Based Access Control, три роли: `user`, `admin`, `owner`. Доступ к защищённым
  эндпоинтам проверяется.
- **Безопасные пароли** — соль + Secure Hash Algorithm SHA-256. В БД пароли в открытом виде
  не хранятся.
- **SQL-защита** — Structured Query Language, все запросы параметризованы через `?` (нет
  SQL-инъекций).
- **JSON** — JavaScript Object Notation все ответы возвращаются в формате JSON.
- **Единый формат ошибок** — middleware перехватывает исключения и
  стандартизирует ответы.
- **CORS** — Cross-Origin Resource Sharing, браузерные клиенты (fetch/AJAX) работают из коробки.
- **Healthcheck** — `GET /health` для мониторинга.
- **Логирование** — каждый запрос пишется в консоль и в таблицу `logs`.

---

## Структура проекта

```
REST-API/
├── CMakeLists.txt                          Сборка
├── main.cpp                                Точка входа + middleware
├── README.md                               Этот файл
└── src/
    ├── json.hpp                            Сборка JSON-ответов
    ├── crypto.hpp                          SHA-256, пароли, токены
    ├── database.hpp                        Работа с SQLite + конфиг
    │
    ├── routes/
    │   ├── auth.hpp                        8 эндпоинтов авторизации
    │   └── public.hpp                      Счётчики, история, admin-эндпоинты
    │
    ├── modules/
    │   ├── example/
    │   │   └── stats.hpp                   Демо: статистика (как пример)
    │   └── individual/
    │       ├── task.hpp                    Каркас индивидуального задания (не трогать)
    │       ├── variant_roi.hpp             Пример: ROMI/ROAS
    │       └── README.md                   ТЗ-Инструкция к выполнению
    │
    └── lib/
        ├── httplib.h                       Сторонний HTTP-движок
        └── sqlite_loader.hpp               Загрузчик SQLite
```


---

## Быстрый старт

### Windows (w64devkit)

Проект протестирован с портативным GCC-дистрибутивом
[w64devkit](https://github.com/skeeto/w64devkit/releases).

```powershell
# 1. Убедитесь, что sqlite3.dll лежит рядом с .exe, ИЛИ
#    используется встроенный winsqlite3.dll (Windows 10+).

# 2. Сборка
cd C:\wp\cpp\REST-API
Remove-Item -Recurse -Force CMakeCache.txt, CMakeFiles, build.ninja, .ninja_deps, .ninja_log, cmake_install.cmake -ErrorAction SilentlyContinue
cmake .
cmake --build .

# 3. Запуск
.\rest_server.exe
```

### Linux (Ubuntu/Debian) 
[cmake](https://cmake.org/download/).

```bash
sudo apt update
sudo apt install -y build-essential cmake sqlite3 libsqlite3-dev

cd REST-API
cmake .
cmake --build .
./rest_server
```

### macOS

```bash
xcode-select --install
brew install cmake sqlite

cd REST-API
cmake .
cmake --build .
./rest_server
```

Успешный запуск:

```
=============================================
  Server running on http://localhost:8080
  Healthcheck: http://localhost:8080/health
=============================================
```

### Стартовые пользователи

При первом запуске создаются три аккаунта:

| Логин    | Пароль   | Роль    |
|----------|----------|---------|
| `owner1` | `owner1` | owner   |
| `admin1` | `admin1` | admin   |
| `user1`  | `user1`  | user    |


### Web-коллекция для тестирования и работы: `frontend\index.html`

---

## Безопасность

| Механизм | Реализация |
|----------|-----------|
| Хеширование паролей | Соль + SHA-256 (`<salt>$<hash>`) |
| Генерация токенов | `std::mt19937_64` + `std::random_device` |
| SQL-инъекции | Все запросы параметризованы через `?` |
| JSON-инъекции | Все строки проходят через `jesc()` |
| RBAC | Проверка роли в защищённых эндпоинтах |
| TTL токена | Сессии истекают через `TOKEN_TTL_SECONDS` |
| Многопоточность | Мьютекс `db_lock` на всех запросах к БД |
| Размер запроса | Ограничение 1 МБ в `main.cpp` |

**Для продакшена дополнительно:**
- Использовать PBKDF2/bcrypt/argon2 вместо SHA-256.
- Настроить HTTPS (TLS).
- Разрешить CORS не для `*`, а для конкретных доменов.
- Ограничить rate-limit по IP.

---


## Тестирование

### Проверка SQL-инъекций

```bash
curl -X POST http://localhost:8080/api/v1.1/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"'"'"' OR 1=1 --","password":"x"}'
# → 401 Invalid credentials (инъекция не проходит)
```

### Проверка RBAC

```bash
# Логин как обычный user
curl -X POST http://localhost:8080/api/v1.1/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"user1","password":"user1"}'

# Попытка получить список пользователей — 403
curl http://localhost:8080/api/v1.1/auth/users \
  -H "Authorization: Bearer <USER_TOKEN>"
```


## Решение проблем

### `sqlite3.dll not found`

**Причина:** Windows не нашла SQLite.
**Решение:**
- Скачайте `sqlite3.dll` с https://www.sqlite.org/download.html
  (раздел **Precompiled Binaries for Windows**).
- Положите рядом с `rest_server.exe`.
- **Или** запустите на Windows 10/11 — подхватится встроенный
  `winsqlite3.dll` из `C:\Windows\System32`.

### `[ERROR] bind: Address already in use`

**Причина:** порт 8080 занят другим процессом.
**Решение:**

```powershell
Get-Process | Where-Object { $_.ProcessName -match "rest_server" }
Stop-Process -Name rest_server -Force
```

Или измените порт в `main.cpp`:

```cpp
svr.listen("0.0.0.0", 8081);
```

### 401 Unauthorized после логина

**Причины:**
1. Токен просрочен (по умолчанию 5 минут).
2. Сервер был перезапущен — таблица `sessions` очищается при старте.
3. В заголовке пропущен `Bearer `.

**Решение:** залогиньтесь заново, скопируйте свежий токен.

### 403 Forbidden на `/auth/users`

**Причина:** у текущего пользователя роль `user`, а не `admin`/`owner`.
**Решение:** залогиньтесь как `admin1` / `admin1`.


### Очистить базу

```powershell
# Остановите сервер, удалите файл, перезапустите
Remove-Item data\rest.db
.\rest_server.exe
```

При следующем запуске схема пересоздастся, стартовые пользователи
появятся снова.

---

## Лицензия

Учебный проект. Сторонние библиотеки:
- [`cpp-httplib`](https://github.com/yhirose/cpp-httplib) — MIT.
- [`SQLite`](https://sqlite.org) — Public Domain.

---

## Индивидуальное задание: резерв под обесценение финансовых вложений

Хатунцев Н. А., группа УИБО-04-25. Модуль: `src/modules/individual/variant_mine.hpp`, подключён в `task.hpp`.

Модуль проверяет вложения без текущей рыночной стоимости (доли, займы, депозиты, долговые бумаги)
на устойчивое снижение стоимости по п. 37–40 ПБУ 19/02 и решает, создать, доначислить, уменьшить
или восстановить резерв (счёт 59, прочие расходы 91.02 и доходы 91.01).

### Запрос `POST /api/v1.1/works/calc-individual`

```json
{
  "mode": 1,
  "threshold": 10,
  "investments": [
    {"kind": 2, "book": 1000000, "reserve_old": 0, "est_now": 600000,
     "est_prev": 700000, "fall_all_year": true, "rise_signs": false},
    {"kind": 4, "book": 800000, "reserve_old": 350000, "est_now": 500000, "rise_signs": false}
  ]
}
```

| Поле | Что это | Допустимо |
|---|---|---|
| `mode` | 1 — проверка каждого вложения, 2 — итоги, 3 — проводки | 1–3 |
| `threshold` | порог существенности снижения, % | 1–50 |
| `investments` | вложения | от 1 до 20 |
| `kind` | 1 — доля, 2 — заём, 3 — депозит, 4 — облигации | 1–4 |
| `book` | учётная стоимость, руб. | 0.01–100 000 000 000 |
| `reserve_old` | резерв на начало года, руб. | 0 … `book` |
| `est_now` | расчётная стоимость на 31.12, руб. | 0–100 000 000 000 |
| `est_prev`, `fall_all_year` | расчётная стоимость на прошлую дату и «весь год снижалась» | только при `reserve_old` = 0, тогда обязательны |
| `rise_signs` | есть признаки роста стоимости | `true` / `false` |

Суммы — не больше двух знаков после точки. Неизвестные поля не принимаются. Ошибка данных — ответ
`400` и `{"error": "<причина>"}`.

### Проверка

- `tests/test_variant_mine.cpp` — 54 проверки; запускаются сами после сборки цели `test_variant_mine`
  и командой `ctest --test-dir build -C Release`.
- `tests/try_reserve.cpp` — консоль без сервера: вставьте JSON (можно в несколько строк), затем пустую строку.

**Visual Studio:** «Клонировать репозиторий» → `https://github.com/WEEZZY22/rest-v` → «Сборка» → «Собрать все»
(в окне вывода `Total: 54, passed: 54, failed: 0`) → элемент запуска `rest_server.exe` или `try_reserve.exe`.

**Linux:** `sudo apt install cmake g++ libsqlite3-dev`, затем `cmake -S . -B build && cmake --build build -j2`.
