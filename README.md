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
