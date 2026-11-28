// Пример базового использования пула потоков: задачи с аргументами,
// получение результатов через std::future.
#include "thread_pool.h"

#include <exception>
#include <iostream>
#include <string>

int main() try {
    tpool::ThreadPool pool(4);

    // Задача с двумя аргументами и числовым результатом.
    std::future<int> sum = pool.enqueue([](int a, int b) { return a + b; }, 19, 23);

    // Задача со строковым аргументом и результатом.
    std::future<std::string> greeting = pool.enqueue(
        [](const std::string& name, int times) {
            std::string result;
            for (int i = 0; i < times; ++i) {
                result += "привет, " + name + "!\n";
            }
            return result;
        },
        std::string("пул"), 2);

    // Задача без аргументов.
    std::future<int> answer = pool.enqueue([] { return 42; });

    std::cout << "19 + 23 = " << sum.get() << '\n';
    std::cout << greeting.get();
    std::cout << "Ответ на главный вопрос: " << answer.get() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << "Ошибка: " << error.what() << '\n';
    return 1;
} catch (...) {
    std::cerr << "Неизвестная ошибка\n";
    return 1;
}
