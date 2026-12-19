<div align="center">
  <h1>ruz-spbstu-tracker</h1>
  <p><em>Конструирование ПО 2026 · Курсовой проект</em></p>
</div>

---

## Содержание

- [Введение](#введение)
- [Проблема](#проблема)
- [Требования](#требования)
- [Архитектура](#архитектура)
- [Контракты API](#контракты-api)
  - [Доступные endpoints](#доступные-endpoints)
  - [Общие параметры и форматы](#общие-параметры-и-форматы)
  - [Коды HTTP-ответов](#коды-http-ответов)
  - [1. Аутентификация](#1-аутентификация)
  - [2. Справочная информация](#2-справочная-информация)
  - [3. Получение расписания](#3-получение-расписания)
  - [4. Избранное](#4-избранное)
  - [5. Отслеживание изменений расписания](#5-отслеживание-изменений-расписания)
- [Нефункциональные требования](#нефункциональные-требования)
- [Структура базы данных](#структура-базы-данных)
- [Масштабирование](#масштабирование)

---

## Введение

**Состав группы:**

1. Иванова Ксения Дмитриевна, 5140904/40105
2. Кижин Евгений Дмитриевич, 5140904/40105
3. Шабалин Дмитрий Данилович, 5140904/40105
4. Щадилов Арсений, 5140904/40105

**Тема проекта:** Сервис отслеживания изменений университетского расписания (`API ruz.spbstu.ru`) с возможностью добавления групп, преподавателей и занятий в избранное и получения уведомлений об изменениях.

**Технологический стек:** язык C++ (стандарт C++20), TUI-клиент, система автоматизации сборки CMake, база данных PostgreSQL, запуск посредством Docker Compose.

**Репозиторий:** [github.com/qhmsux6h4d/ruz-spbstu-tracker](https://github.com/qhmsux6h4d/ruz-spbstu-tracker)

---

## Проблема

Студентам и преподавателям сложно отслеживать изменения в электронном расписании `ruz.spbstu.ru` из-за отсутствия уведомлений о правках и функции избранного, позволяющей не вводить поисковый запрос каждый раз вручную. Пользователи вынуждены регулярно проверять расписание самостоятельно, что неудобно и увеличивает вероятность пропустить важные изменения.

---

## Требования

**Пользовательские сценарии:**

1. Выделять важные занятия, чтобы всегда быть в курсе актуальной информации и быстро находить нужные события в расписании.
2. Добавлять учебную группу в избранное, чтобы быстро получать её расписание.
3. Получать уведомления, когда в расписании избранной группы происходят изменения.

**Оценка числа пользователей:** 10 000 активных пользователей в сутки (нагрузка может быть неравномерной в зависимости от времени суток и других факторов).

**Период хранения информации:** 5 лет.

---

## Архитектура

**Диаграмма системного контекста (C4)**

<p align="center">
  <img src="docs/c4-1-context.png" alt="Диаграмма системного контекста (C4)" width="800" />
</p>

**Диаграмма контейнеров (C4)**

<p align="center">
  <img src="docs/c4-2-container.png" alt="Диаграмма контейнеров (C4)" width="800" />
</p>

**Характер нагрузки на сервис:**

- **R/W:** основная нагрузка приходится на чтение (просмотр сохранённых данных), запись происходит при обновлении расписания и изменении пользовательских данных — грубо **90% чтения и 10% записи**.
- **RPS:** при 10 000 DAU и 5 запросах от пользователя получается 50 000 запросов в сутки (**0.58 RPS** в среднем). При пиковом коэффициенте ×15 нагрузка достигает **8.7 RPS**.
- **Трафик:** при среднем размере запроса/ответа в 20 КБ суточный трафик между клиентом и сервером составит около **1 ГБ**, а на пике — **174 КБ/с**. Трафик между сервером и внешним API расписания зависит от числа отслеживаемых групп и частоты опроса монитора изменений.
- **Хранилище:** основной объём занимают расписания, история изменений, профили пользователей, избранное и уведомления. Архитектура БД должна предусматривать масштабирование дискового пространства без изменения схемы.

---

## Контракты API

Взаимодействие клиента с сервером осуществляется по протоколу HTTP. Данные передаются в формате JSON. Все запросы и ответы с телом используют `Content-Type: application/json`.

### Доступные endpoints

<table align="center">
  <thead>
    <tr>
      <th>Метод</th>
      <th>Endpoint</th>
      <th>Назначение</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>POST</code></td>
      <td><code>/api/v1/auth/token</code></td>
      <td>Получение токена аутентификации</td>
    </tr>
    <tr>
      <td><code>GET</code></td>
      <td><code>/api/v1/groups</code></td>
      <td>Получение списка учебных групп</td>
    </tr>
    <tr>
      <td><code>GET</code></td>
      <td><code>/api/v1/teachers</code></td>
      <td>Получение списка преподавателей</td>
    </tr>
    <tr>
      <td><code>GET</code></td>
      <td><code>/api/v1/groups/{id}/schedule</code></td>
      <td>Получение расписания учебной группы</td>
    </tr>
    <tr>
      <td><code>GET</code></td>
      <td><code>/api/v1/teachers/{id}/schedule</code></td>
      <td>Получение расписания преподавателя</td>
    </tr>
    <tr>
      <td><code>GET</code></td>
      <td><code>/api/v1/favorites</code></td>
      <td>Получение списка избранного</td>
    </tr>
    <tr>
      <td><code>POST</code></td>
      <td><code>/api/v1/favorites</code></td>
      <td>Добавление объекта в избранное</td>
    </tr>
    <tr>
      <td><code>DELETE</code></td>
      <td><code>/api/v1/favorites/{id}</code></td>
      <td>Удаление объекта из избранного</td>
    </tr>
    <tr>
      <td><code>GET</code></td>
      <td><code>/api/v1/changes</code></td>
      <td>Получение обнаруженных изменений расписания</td>
    </tr>
    <tr>
      <td><code>POST</code></td>
      <td><code>/api/v1/changes/{id}/read</code></td>
      <td>Отметка уведомления об изменении как прочитанного</td>
    </tr>
  </tbody>
</table>

### Общие параметры и форматы

Для запросов получения расписания предусмотрен необязательный query-параметр `date` в формате `YYYY-MM-DD`. Он указывает на произвольный день интересующей недели. Если параметр не передан, возвращается расписание за текущую неделю.

<table align="center">
  <thead>
    <tr>
      <th>Параметр</th>
      <th>Тип</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>id</code></td>
      <td>integer</td>
      <td>Идентификатор группы, преподавателя или записи избранного в зависимости от endpoint.</td>
    </tr>
    <tr>
      <td><code>date</code></td>
      <td>string</td>
      <td>Дата в формате <code>YYYY-MM-DD</code>.</td>
    </tr>
  </tbody>
</table>

### Коды HTTP-ответов

<table align="center">
  <thead>
    <tr>
      <th>Код</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>200 OK</code></td>
      <td>Запрос успешно выполнен.</td>
    </tr>
    <tr>
      <td><code>201 Created</code></td>
      <td>Ресурс успешно создан.</td>
    </tr>
    <tr>
      <td><code>204 No Content</code></td>
      <td>Запрос успешно выполнен, тело ответа отсутствует.</td>
    </tr>
    <tr>
      <td><code>400 Bad Request</code></td>
      <td>Некорректные параметры или тело запроса.</td>
    </tr>
    <tr>
      <td><code>404 Not Found</code></td>
      <td>Запрашиваемый объект не найден.</td>
    </tr>
    <tr>
      <td><code>500 Internal Server Error</code></td>
      <td>Внутренняя ошибка сервера.</td>
    </tr>
  </tbody>
</table>

При возникновении ошибки сервер возвращает JSON-объект со следующим форматом:

```json
{
  "error": "Описание ошибки"
}
```

### 1. Аутентификация

#### `POST /api/v1/auth/token`

Запрос токена аутентификации для указанного пользователя.

**Тело запроса:**

```json
{
  "username": "student"
}
```

**Параметры запроса:**

<table align="center">
  <thead>
    <tr>
      <th>Поле</th>
      <th>Тип</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>username</code></td>
      <td>string</td>
      <td>Имя пользователя.</td>
    </tr>
  </tbody>
</table>

**Успешный ответ:** `200 OK` или `201 Created`.

```json
{
  "token": "eyJhbGciOi..."
}
```

### 2. Справочная информация

#### `GET /api/v1/groups`

Получение списка учебных групп, сгруппированных по факультетам.

**Успешный ответ:** `200 OK`.

```json
[
  {
    "faculty": {
      "id": 125,
      "name": "Институт компьютерных наук и кибербезопасности",
      "abbr": "ИКНК"
    },
    "groups": [
      {
        "id": 40527,
        "name": "5132703/20101",
        "level": 3,
        "type": "common",
        "kind": 0,
        "spec": "...",
        "year": 2023
      }
    ]
  }
]
```

**Поля:**

<table align="center">
  <thead>
    <tr>
      <th>Поле</th>
      <th>Тип</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>faculty</code></td>
      <td>object</td>
      <td>Информация о факультете.</td>
    </tr>
    <tr>
      <td><code>faculty.id</code></td>
      <td>integer</td>
      <td>Идентификатор факультета.</td>
    </tr>
    <tr>
      <td><code>faculty.name</code></td>
      <td>string</td>
      <td>Полное название факультета.</td>
    </tr>
    <tr>
      <td><code>faculty.abbr</code></td>
      <td>string</td>
      <td>Сокращенное название факультета.</td>
    </tr>
    <tr>
      <td><code>groups</code></td>
      <td>array&lt;object&gt;</td>
      <td>Список учебных групп факультета.</td>
    </tr>
    <tr>
      <td><code>groups[].id</code></td>
      <td>integer</td>
      <td>Идентификатор группы.</td>
    </tr>
    <tr>
      <td><code>groups[].name</code></td>
      <td>string</td>
      <td>Название группы.</td>
    </tr>
    <tr>
      <td><code>groups[].level</code></td>
      <td>integer</td>
      <td>Курс обучения.</td>
    </tr>
    <tr>
      <td><code>groups[].type</code></td>
      <td>string</td>
      <td>Тип группы.</td>
    </tr>
    <tr>
      <td><code>groups[].kind</code></td>
      <td>integer</td>
      <td>Код вида группы.</td>
    </tr>
    <tr>
      <td><code>groups[].spec</code></td>
      <td>string</td>
      <td>Информация о специальности.</td>
    </tr>
    <tr>
      <td><code>groups[].year</code></td>
      <td>integer</td>
      <td>Год поступления.</td>
    </tr>
  </tbody>
</table>

#### `GET /api/v1/teachers`

Получение списка преподавателей.

**Успешный ответ:** `200 OK`.

```json
{
  "teachers": [
    {
      "id": 1234,
      "oid": 5678,
      "full_name": "Иванов Иван Иванович",
      "first_name": "Иван",
      "middle_name": "Иванович",
      "last_name": "Иванов",
      "grade": "...",
      "chair": "..."
    }
  ]
}
```

**Поля преподавателя:**

<table align="center">
  <thead>
    <tr>
      <th>Поле</th>
      <th>Тип</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>id</code></td>
      <td>integer</td>
      <td>Идентификатор преподавателя.</td>
    </tr>
    <tr>
      <td><code>oid</code></td>
      <td>integer</td>
      <td>Дополнительный идентификатор преподавателя.</td>
    </tr>
    <tr>
      <td><code>full_name</code></td>
      <td>string</td>
      <td>Полное имя преподавателя.</td>
    </tr>
    <tr>
      <td><code>first_name</code></td>
      <td>string</td>
      <td>Имя.</td>
    </tr>
    <tr>
      <td><code>middle_name</code></td>
      <td>string</td>
      <td>Отчество.</td>
    </tr>
    <tr>
      <td><code>last_name</code></td>
      <td>string</td>
      <td>Фамилия.</td>
    </tr>
    <tr>
      <td><code>grade</code></td>
      <td>string</td>
      <td>Дополнительная характеристика преподавателя.</td>
    </tr>
    <tr>
      <td><code>chair</code></td>
      <td>string</td>
      <td>Название кафедры.</td>
    </tr>
  </tbody>
</table>

### 3. Получение расписания

Формат ответа для обоих endpoint'ов расписания одинаков, за исключением объекта в корне JSON: `group` для расписания группы и `teacher` для расписания преподавателя.

#### `GET /api/v1/groups/{id}/schedule`

Получение расписания указанной учебной группы.

**Параметры:**

<table align="center">
  <thead>
    <tr>
      <th>Параметр</th>
      <th>Тип</th>
      <th>Обязательный</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>id</code></td>
      <td>integer</td>
      <td>Да</td>
      <td>Идентификатор учебной группы в пути запроса.</td>
    </tr>
    <tr>
      <td><code>date</code></td>
      <td>string</td>
      <td>Нет</td>
      <td>Дата, определяющая неделю расписания.</td>
    </tr>
  </tbody>
</table>

**Пример запроса:**

```http
GET /api/v1/groups/40527/schedule?date=2026-12-07
```

**Успешный ответ:** `200 OK`.

```json
{
  "week": {
    "date_start": "2026.12.07",
    "date_end": "2026.12.13",
    "is_odd": true
  },
  "days": [
    {
      "weekday": 1,
      "date": "2026-12-07",
      "lessons": [
        {
          "subject": "Математика",
          "subject_short": "Матан",
          "type": 2,
          "typeObj": {
            "id": 2,
            "name": "Лекции",
            "abbr": "лек"
          },
          "additional_info": "",
          "time_start": "09:00",
          "time_end": "10:20",
          "parity": 0,
          "groups": [
            {
              "id": 40527,
              "name": "5132703/20101"
            }
          ],
          "teachers": [
            {
              "id": 1234,
              "full_name": "Иванов Иван Иванович"
            }
          ],
          "auditories": [
            {
              "id": 1,
              "name": "123",
              "building": {
                "id": 1,
                "name": "Главный учебный корпус"
              }
            }
          ]
        }
      ]
    }
  ],
  "group": {
    "id": 40527,
    "name": "5132703/20101"
  }
}
```

#### `GET /api/v1/teachers/{id}/schedule`

Получение расписания указанного преподавателя.

**Параметры:** аналогичны запросу расписания группы. Параметр `id` содержит идентификатор преподавателя.

**Успешный ответ:** `200 OK`.

Структура ответа совпадает со структурой ответа `GET /api/v1/groups/{id}/schedule`. Отличия заключаются в следующем:

- В корне JSON вместо объекта `group` передается объект `teacher`.
- В поле `days[].lessons[].groups` перечисляются группы, для которых проводится занятие.

### 4. Избранное

Для операций с избранным используется единая модель записи, содержащая идентификатор записи, тип объекта и сведения о самом объекте.

#### `GET /api/v1/favorites`

Получение списка объектов, добавленных пользователем в избранное.

**Успешный ответ:** `200 OK`.

```json
{
  "favorites": [
    {
      "id": 1,
      "type": "group",
      "object": {
        "id": 40527,
        "name": "5132703/20101"
      }
    },
    {
      "id": 2,
      "type": "teacher",
      "object": {
        "id": 1234,
        "name": "Иванов Иван Иванович"
      }
    }
  ]
}
```

#### `POST /api/v1/favorites`

Добавление группы или преподавателя в избранное.

**Тело запроса:**

```json
{
  "type": "group",
  "object_id": 40527
}
```

<table align="center">
  <thead>
    <tr>
      <th>Поле</th>
      <th>Тип</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>type</code></td>
      <td>string</td>
      <td>Тип объекта: <code>group</code> или <code>teacher</code>.</td>
    </tr>
    <tr>
      <td><code>object_id</code></td>
      <td>integer</td>
      <td>Идентификатор добавляемой группы или преподавателя.</td>
    </tr>
  </tbody>
</table>

**Успешный ответ:** `201 Created`.

```json
{
  "id": 1,
  "type": "group",
  "object": {
    "id": 40527,
    "name": "5132703/20101"
  }
}
```

#### `DELETE /api/v1/favorites/{id}`

Удаление записи из избранного.

**Параметры:**

<table align="center">
  <thead>
    <tr>
      <th>Параметр</th>
      <th>Тип</th>
      <th>Описание</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>id</code></td>
      <td>integer</td>
      <td>Идентификатор записи в списке избранного.</td>
    </tr>
  </tbody>
</table>

**Успешный ответ:** `204 No Content`. Тело ответа отсутствует.

### 5. Отслеживание изменений расписания

#### `GET /api/v1/changes`

Получение списка обнаруженных изменений расписания.
Возвращает расписания, по которым зафиксированы изменения, в формате, совпадающем с
форматом ответов `GET /api/v1/groups/{id}/schedule` и `GET /api/v1/teachers/{id}/schedule`
из раздела 3.
В корень каждого элемента добавлено поле `change_id` — идентификатор записи уведомления об
изменении для текущего пользователя. Оно используется для отметки уведомления как прочитанного.
Сервер фиксирует факт изменения расписания по хешу содержимого и создаёт запись уведомления.
Успешный ответ может выглядеть так:

```json
[
  {
    "change_id": 123,
    "week": {
      "date_start": "2026.12.07",
      "date_end": "2026.12.13",
      "is_odd": true
    },
    "days": [
      {
        "weekday": 1,
        "date": "2026-12-07",
        "lessons": [...]
      }
    ],
    "group": {
      "id": 40527,
      "name": "5132703/20101"
    }
  }
]
```

#### `POST /api/v1/changes/{id}/read`

Отметка уведомления об изменении как прочитанного. На сервере устанавливает `notifications.read_at`
в текущее время для записи с `id`, равным `change_id`.

**Параметры:**

<div align="center">

| Параметр | Тип | Обязательный | Описание |
|---|---|---|---|
| `id` | integer | Да | Идентификатор уведомления (`change_id`) в пути запроса |

</div>

## Нефункциональные требования

<div align="center">
  <table align="center">
    <thead>
      <tr>
        <th>Операция</th>
        <th>Ожидаемое время отклика</th>
      </tr>
    </thead>
    <tbody>
      <tr>
        <td>Получение расписания из БД</td>
        <td>до 300 мс</td>
      </tr>
      <tr>
        <td>Получение списка избранного</td>
        <td>до 300 мс</td>
      </tr>
      <tr>
        <td>Получение истории изменений</td>
        <td>до 300 мс</td>
      </tr>
      <tr>
        <td>Добавление или удаление избранного</td>
        <td>до 300 мс</td>
      </tr>
      <tr>
        <td>Первичное получение расписания из внешнего API</td>
        <td>до 3 секунд</td>
      </tr>
    </tbody>
  </table>
</div>

---

## Структура базы данных

Сервер хранит у себя списки групп и преподавателей (`groups`, `professors`, `faculties`),
которые периодически обновляет монитор изменений. Благодаря этому списки отдаются из БД
без обращения к внешнему API `ruz.spbstu.ru` на каждый запрос. В таблице `schedule`
хранятся запрошенные расписания избранных групп и преподавателей: так как основная
нагрузка приходится именно на просмотр избранного, кэширование позволяет отдавать
расписание быстро и при этом отслеживать его изменения для формирования уведомлений.
Для быстрого нахождения изменений в БД хранятся хэши расписаний по неделям.
Токены аутентификации хранятся в хешированном виде из соображений безопасности.
Используется `jsonb` для хранения некоторых данных из внешнего API.
Таким образом данная схема БД должна полностью обеспечить все нефункциональные требования.
Ниже представлено описание каждой таблицы.

### `users`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Идентификатор пользователя |
| `name` | `text` | `not null`, `unique`, `check (length(trim(name)) > 0)` | Имя пользователя (в API — `username`) |
| `token` | `text` | `not null`, `unique`, `check (length(token) > 0)` | Токен аутентификации |

</div>

### `faculties`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Идентификатор факультета |
| `ruz_id` | `integer` | `unique`, `not null` | Идентификатор факультета во внешнем API |
| `name` | `text` |  | Полное название факультета |
| `abbr` | `text` |  | Сокращённое название факультета |

</div>

### `groups`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Внутренний идентификатор группы |
| `faculty_id` | `bigint` | `not null`, `references faculties(id)` | Факультет |
| `ruz_id` | `integer` | `unique`, `not null` | Идентификатор группы во внешнем API |
| `data` | `jsonb` | `not null` | Полезная нагрузка из внешнего API: `name`, `level`, `type`, `kind`, `spec`, `year` |

</div>

### `professors`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Внутренний идентификатор преподавателя |
| `ruz_id` | `integer` | `unique`, `not null` | Идентификатор преподавателя во внешнем API |
| `data` | `jsonb` | `not null` | Полезная нагрузка из внешнего API: `ruz_oid`, `full_name`, `first_name`, `middle_name`, `last_name`, `grade`, `chair` |

</div>

### `favourites`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Идентификатор записи избранного |
| `user_id` | `bigint` | `not null`, `references users(id)` | Пользователь |
| `group_id` | `bigint` | `references groups(id)` | Группа (nullable) |
| `professor_id` | `bigint` | `references professors(id)` | Преподаватель (nullable) |

</div>

Ограничения:

```sql
CHECK (num_nulls(group_id, professor_id) = 1);

CREATE UNIQUE INDEX favourites_user_group_uq
  ON favourites (user_id, group_id)
  WHERE group_id IS NOT NULL;

CREATE UNIQUE INDEX favourites_user_professor_uq
  ON favourites (user_id, professor_id)
  WHERE professor_id IS NOT NULL;
```

### `schedule`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Идентификатор снимка расписания |
| `group_id` | `bigint` | `references groups(id)` | Группа (nullable) |
| `professor_id` | `bigint` | `references professors(id)` | Преподаватель (nullable) |
| `date_start` | `timestamp` |  | Начало недели расписания |
| `date_end` | `timestamp` |  | Конец недели расписания |
| `is_odd` | `boolean` |  | Признак нечётной недели |
| `days` | `jsonb` |  | Содержимое расписания по дням и занятиям |
| `days_hash` | `text` |  | Хеш канонизированного `days` |
| `updated_at` | `timestamptz` |  | Время последнего обновления снимка |

</div>

Ограничения:

```sql
CHECK (num_nulls(group_id, professor_id) = 1);

CREATE UNIQUE INDEX schedule_group_date_uq
  ON schedule (group_id, date_start)
  WHERE group_id IS NOT NULL;

CREATE UNIQUE INDEX schedule_professor_date_uq
  ON schedule (professor_id, date_start)
  WHERE professor_id IS NOT NULL;
```

### `notifications`

<div align="center">

| Поле | Тип | Ограничения | Описание |
|---|---|---|---|
| `id` | `bigint` | `PK`, `generated always as identity` | Идентификатор уведомления |
| `user_id` | `bigint` | `not null`, `references users(id)` | Получатель |
| `schedule_id` | `bigint` | `not null`, `references schedule(id)` | Снимок расписания |
| `created_at` | `timestamptz` |  | Время создания уведомления |
| `read_at` | `timestamptz` |  | Время прочтения (`NULL`, если не прочитано) |

</div>

Ограничение:

```sql
CREATE UNIQUE INDEX notifications_user_schedule_uq
  ON notifications (user_id, schedule_id);
```

---

## Масштабирование

При росте нагрузки в 10 раз (около 100 000 DAU, ~6 RPS в среднем и до ~90 RPS в пике) архитектура позволяет масштабировать компоненты горизонтально.

**Слой API (Сервер).** Сервер не хранит состояние между запросами, поэтому запускается несколько экземпляров сервера за диспетчером, который распределяет запросы клиентов.

**База данных.** Так как нагрузка на чтение составляет ~90%, используется схема «primary + read-реплики»: запросы на чтение идут на реплики, а запись — на primary.

**Монитор изменений.** Это фоновый воркер, который опрашивает внешний API и отслеживает изменения. Поэтому масштабирование выполняется за счёт шардирования: несколько экземпляров делят между собой группы и преподавателей, чтобы не дублировать опрос и уведомления.

