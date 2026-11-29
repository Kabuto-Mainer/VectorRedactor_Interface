# JSON

Плагин для разбора JSON-файлов. Предоставляет интерфейс `IJSON` с единственным методом
`parse`, а вся работа со значением (навигация, извлечение) выполняется header-only типами,
вложенными в `IJSON`.

## Зависимости

- **jsoncpp** (`libjsoncpp`, заголовок `<json/json.h>`) — разбор файла.
- **libdl** (`-ldl`) — загрузка плагина ядром.
- `SDK/` — интерфейсы ядра (`IID.hpp`, `Package.hpp`, `ApplicationCore.hpp`).

## Сборка

```bash
make            # собирает libkabuto_JSON.so
make clean      # удаляет .so
```

## Использование

Плагин регистрирует интерфейс `IJSON` под `IID_JSON` через `initPackage`. Получить его можно
так:

```cpp
#include "kabuto/JSON/export/IJSON.hpp"

Kabuto::IJSON* json = nullptr;
ApplicationCore::instance().queryInterface(Kabuto::IID_JSON, reinterpret_cast<void**>(&json));
```

### parse

```cpp
auto doc = json->parse("example.json");        // std::optional<IJSON::Value>
if (doc.has_value()) { /* ... */ }
```

Файл не найден или JSON невалиден → `std::nullopt` и запись в лог (`LogLevel::WARNING`).

### get

```cpp
using Type = Kabuto::IJSON::TypeValue;

auto b = doc->get<Type::FLOAT>("AAA", "BBB");  // std::optional<TypedValue<FLOAT>>
if (b.has_value())
{
    float value = b->getValue();
}
```

Путь — вариадик: строки — ключи объекта, целые числа — индексы массива.

```cpp
auto i = doc->get<Type::INT>("arr", 0, "field");
```

Если путь не разрешается или тип значения не совпадает с запрошенным — `std::nullopt`.

### Массивы и объекты

```cpp
auto arr = doc->get<Type::ARRAY>("arr");
if (arr.has_value())
{
    IJSON::Value node = arr->getValue();   // IJSON::Value
    size_t       n    = node.size();       // длина массива
    auto         el   = node[0];           // std::optional<IJSON::Value>
}
```

## Тэги типов

`getValue()` возвращает C++-тип, соответствующий тэгу:

| `TypeValue`  | `getValue()`      |
|--------------|-------------------|
| `BOOL`  | `bool`            |
| `INT`   | `int`             |
| `FLOAT` | `float`           |
| `DOUBLE`| `double`          |
| `STRING`| `std::string`     |
| `OBJECT`| `IJSON::Value`    |
| `ARRAY` | `IJSON::Value`    |
