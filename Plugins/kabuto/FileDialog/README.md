# FileDialog

Плагин нативного выбора файла. Регистрирует сервис `Kabuto::IFileDialog`
под `Kabuto::IID_FILE_DIALOG`; сам диалог при загрузке не открывает.

Диалоги реализованы через [nativefiledialog-extended](https://github.com/btzy/nativefiledialog-extended)
(лицензия Zlib), Linux-бэкенд — GTK3.

## Зависимости

- GTK3 development-пакеты (`libgtk-3-dev`);
- инициализированный submodule:

```bash
git submodule update --init Plugins/kabuto/FileDialog/libs/nativefiledialog-extended
```

## Сборка

```bash
make -C Plugins/kabuto/FileDialog
```

Результат — `libkabuto_FileDialog.so`.

## Использование

```cpp
#include "Core/ApplicationCore.hpp"
#include "kabuto/FileDialog/export/IFileDialog.hpp"

Kabuto::IFileDialog* dialog = nullptr;
if (ApplicationCore::instance().queryInterface(Kabuto::IID_FILE_DIALOG, reinterpret_cast<void**>(&dialog)) ==
        ApplicationCore::Error::SUCCESS &&
    dialog != nullptr)
{
    Kabuto::IFileDialog::Request request;
    request.title        = "Open document";
    request.default_path = "/home/user/Documents";
    request.filters      = {{"Shapes", "shapes"}};

    if (const std::optional<std::string> path = dialog->open(request))
    {
        // use *path
    }
}
```

`open()` и `save()` синхронные: вызывать их нужно из главного/UI-потока.
При отмене пользователем возвращается `std::nullopt`.
