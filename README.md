# Диспетчер

Настольная программа учёта заявок жильцов для УК «Северный квартал».
Версия 1.0.0. Автор: Щипунов Дмитрий Владимирович, ИСТ04, студия «Точка сборки».

Программа регистрирует обращения, назначает мастеров, контролирует сроки,
сохраняет историю действий и формирует отчёт для Excel. Интерфейс — Qt 6;
консольные команды используют общую библиотеку C++20.

## Сборка и запуск

Требуются CMake 3.25+, компилятор C++20 и Qt 6 Widgets/Network.
Для переноса старых данных нужен Python 3.10+.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/dispatch-gui data/demo.csv
./build/dispatch --help
```

На Windows с MSYS2 MinGW сборку удобно размещать вне OneDrive:

```powershell
$env:Path = "C:\msys64\mingw64\bin;C:\msys64\usr\bin;" + $env:Path
$out = "$env:TEMP\dispatch-build"
cmake -S . -B $out -G Ninja -DCMAKE_BUILD_TYPE=Release -DSAN=OFF
cmake --build $out
& "$out\dispatch-gui.exe" data/demo.csv
```

Для работы с собственными данными выберите «Файл → Создать файл заявок».
При первом изменении программа предложит создать учётную запись диспетчера.
Через «Доступ и календарь» диспетчер добавляет пользователей и настраивает
календарь. Изменения выполняются после входа; мастеру доступен просмотр.

## Проверки

```bash
ctest --test-dir build --output-on-failure
bash checks/run.sh
```

В Windows для проверок курса при отсутствии libasan:
`$env:CMAKE_ARGS = "-DSAN=OFF"`. В GitHub Debug проверяется с санитайзерами.

## Документы

- [Техническое задание](docs/TZ.md).
- [Руководство оператора](docs/USER_GUIDE.md).
- [Описание программы](docs/DESCRIPTION.md).
- [Протокол приёмочных испытаний](docs/ACCEPTANCE.md).
- [Отчёт](docs/REPORT.md), [отчёт Word](docs/REPORT.docx).
- [Презентация](docs/SLIDES.md).
- [История версий](CHANGELOG.md).

## Структура

| Каталог | Назначение |
|---|---|
| `include/dispatch`, `src/core` | Библиотека предметных правил |
| `src/cli` | Консольные команды |
| `src/gui` | Окно, формы, модели, доступ и экспорт |
| `tests` | Модульные и приёмочные проверки |
| `data` | Демонстрационные данные |
| `tools` | Импорт, проверка Excel, подготовка отчёта |
| `docs` | Документация для эксплуатации и сдачи |
| `letters`, `tickets`, `checks` | Требования и проверки курса |
