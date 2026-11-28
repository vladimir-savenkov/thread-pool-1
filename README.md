# thread-pool-1

Стандартный пул потоков на C++20: фиксированное число рабочих потоков,
очередь задач FIFO (все задачи имеют одинаковый приоритет), результат
каждой задачи возвращается через `std::future`.

## Возможности

- Задание максимального количества потоков при создании пула.
- Задача — произвольный вызываемый объект с произвольными аргументами.
- Поддержка move-only вызываемых объектов и аргументов.
- Проверка совместимости функции и аргументов через concept `std::invocable`.
- Результат задачи и исключения из неё — через `std::future`.
- `wait_all()` — ожидание завершения всех поставленных задач.
- Корректное завершение: деструктор дожидается завершения очереди задач.

## Требования

- Компилятор GCC или Clang с поддержкой C++20.
- CMake ≥ 3.16 (сборка Ninja или Make).
- pthread (на Linux входит в состав системы).

## Сборка и тесты

Тип сборки задаётся стандартной переменной CMake `CMAKE_BUILD_TYPE`.
Каждый тип собирается в собственный подкаталог `build/`, чтобы сборки
не перезаписывали друг друга.

Debug (отладочная информация, без оптимизации) — в `build/debug`:

```bash
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug --parallel
ctest --test-dir build/debug --output-on-failure
```

Release (оптимизация `-O3`, макрос `NDEBUG`) — в `build/release`:

```bash
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
```

Доступны также `RelWithDebInfo` (оптимизация с отладочной информацией)
и `MinSizeRel` (оптимизация по размеру) — указываются так же, в свой
подкаталог `build/`.

## Примеры использования

```bash
./build/debug/example_basic          # задачи с аргументами и future
./build/debug/example_parallel_sum   # параллельное суммирование диапазона
```

## Использование в своём коде

```cpp
#include "thread_pool.h"

tpool::ThreadPool pool(4);                       // не больше 4 потоков
auto future = pool.enqueue([](int a, int b) {   // задача с аргументами
    return a + b;
}, 19, 23);
int sum = future.get();                          // 42

pool.wait_all();                                 // дождаться всех задач
// pool разрушается сам: потоки доработают очередь и завершатся
```

Заголовочный файл — `include/thread_pool.h`, реализация — библиотека
`thread_pool` из `src/thread_pool.cpp`. Добавьте их в свой CMake-проект
через `add_subdirectory` или скопируйте в свой исходник.
При подключении через CMake требование C++20 передаётся потребителям
библиотеки автоматически.

## Структура проекта

- `include/thread_pool.h` — класс `tpool::ThreadPool` (шаблон `enqueue`).
- `src/thread_pool.cpp` — реализация (рабочие потоки, очередь, `wait_all`).
- `tests/test_thread_pool.cpp` — тесты без фреймворка (CTest).
- `examples/` — примеры использования.
- `.vscode/` — настройки для открытия проекта в Visual Studio Code.

## Работа в Visual Studio Code

Откройте папку проекта в VS Code — расширения CMake Tools и C/C++
(рекомендованы в `.vscode/extensions.json`) предложат себя к установке.
Конфигурация CMake запустится автоматически (`cmake.configureOnOpen`),
сборка и запуск тестов доступны через палитру команд (Ctrl+Shift+P):
«CMake: Build», «CTest: Run tests» либо задачи `build`/`test` (Ctrl+Shift+B).
CMake Tools в этом проекте настроен на каталог `build/debug`
(`.vscode/settings.json`); тип сборки (Debug, Release, RelWithDebInfo,
MinSizeRel) переключается в строке состояния в разделе CMake Tools
или настройкой `cmake.buildType`. Учтите, что переключение перенастроит
текущий каталог — для параллельного хранения Debug и Release собирайте
руками в `build/debug` и `build/release`, как показано выше.

## Проверки качества

Настройки clang-format, clang-tidy, покрытия и санитайзеров перенесены
из `tls-echo-server` и адаптированы к пулу потоков. Инструменты нужны
только для разработки; обычная сборка дополнительных зависимостей не требует.

Инструменты для Ubuntu 24.04:

```bash
sudo apt-get install clang-18 clang-format-18 clang-tidy-18 cmake ninja-build g++ python3
```

Форматирование закреплено за LLVM 18. Все команды запускаются из корня
репозитория; скрипты также умеют находить корень независимо от текущего каталога.

```bash
bash scripts/format.sh          # проверить стиль
bash scripts/format.sh --fix    # применить форматирование
bash scripts/clang_tidy.sh      # анализ src/, tests/, examples/ и заголовков include/
```

clang-tidy использует `build/debug/tidy/compile_commands.json` и считает
предупреждения ошибками. Пути к утилитам можно переопределить переменными
`CLANG_FORMAT` и `CLANG_TIDY` (требуется версия 18), компилятор — `CXX`.
Число параллельных заданий сборки задаётся `BUILD_JOBS` (по умолчанию 2).
Те же проверки доступны среди задач VS Code.

### Покрытие тестами

```bash
bash scripts/coverage.sh
```

Скрипт собирает GCC с `ENABLE_COVERAGE=ON`, запускает CTest и формирует
`build/debug/coverage/coverage-report/coverage.txt` и `coverage.md`.
Отчёт учитывает строки в `src/` и `include/`, объединяя экземпляры
шаблонов из разных единиц трансляции. Тесты, примеры и системные заголовки
в процент покрытия не входят. Сами примеры запускаются как smoke-тесты
через CTest вместе с `thread_pool_tests`.

Перед каждым прогоном старые счётчики `.gcda` удаляются. Используйте
соответствующие друг другу версии GCC и gcov: при необходимости задайте
`CXX=g++-13 GCOV=gcov-13 bash scripts/coverage.sh` в свежем каталоге сборки.

### ASan и TSan

```bash
bash scripts/sanitizers.sh address    # ошибки памяти и утечки
bash scripts/sanitizers.sh thread     # гонки данных
```

Сборки независимы: `build/debug/asan` и `build/debug/tsan`. Обе запускают
все тесты и оба примера, завершаясь с ошибкой при отчёте санитайзера.
ASan включает проверку утечек. CMake-опция `THREAD_POOL_SANITIZER`
принимает ровно одно значение: `address`, `thread` или `memory`.
Санитайзеры и покрытие включаются в отдельных каталогах сборки.

### MSan

MemorySanitizer проверяет использование неинициализированной памяти.
Для достоверного результата нужны также инструментированные libc++ и
libc++abi; системная libstdc++ для этой проверки не подходит.
Подготовка закреплена за LLVM 18.1.8 и Clang 18:

```bash
bash scripts/build_msan_libcxx.sh    # скачать и собрать стандартную библиотеку
bash scripts/sanitizers.sh memory   # тесты и примеры в build/debug/msan
```

Первая команда требует Git, доступа к GitHub и времени на сборку LLVM runtimes.
Результат сохраняется в `build/debug/msan-libcxx`. Можно повторно использовать
совместимую библиотеку, уже собранную с MSan, указав её префикс:

```bash
bash scripts/sanitizers.sh memory /path/to/instrumented-libcxx
```

MSan запускается с отслеживанием происхождения неинициализированных значений.
Ошибка инициализации runtime санитайзера также считается провалом: скрипты
не скрывают такие сбои и не повторяют тесты до случайного успеха.

### CI

`.github/workflows/ci.yml` запускается при push и pull request в `master`,
а также вручную. Он проверяет GCC и Clang в Debug/Release с `-Werror`,
стиль clang-format-18, анализ clang-tidy-18, ASan, TSan, MSan и покрытие.
Инструментированная libc++ для MSan кешируется. Отчёт покрытия публикуется
в summary и артефактах GitHub Actions; при падении санитайзеров сохраняются
логи CTest.
