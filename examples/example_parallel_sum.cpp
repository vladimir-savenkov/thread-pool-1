// Пример: параллельное суммирование чисел от 1 до N.
// Диапазон режется на блоки по числу рабочих потоков, каждый блок
// суммируется отдельной задачей в пуле, частичные суммы собираются
// из future. Рядом измеряется последовательное время для сравнения.
#include "thread_pool.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <thread>
#include <vector>

namespace {

std::uint64_t sum_range(std::uint64_t begin, std::uint64_t end) {
    std::uint64_t total = 0;
    for (std::uint64_t i = begin; i <= end; ++i) {
        total += i;
    }
    return total;
}

}  // namespace

int main() try {
    constexpr std::uint64_t kCount = 100000000;  // Суммируем 1..100000000.

    const unsigned int hw = std::thread::hardware_concurrency();
    tpool::ThreadPool pool(hw == 0 ? 4 : static_cast<std::size_t>(hw));

    const auto parallel_start = std::chrono::steady_clock::now();
    std::vector<std::future<std::uint64_t>> parts;
    const std::uint64_t block = (kCount + pool.max_threads() - 1) / pool.max_threads();
    for (std::uint64_t begin = 1; begin <= kCount; begin += block) {
        const std::uint64_t end = std::min(begin + block - 1, kCount);
        parts.push_back(pool.enqueue(sum_range, begin, end));
    }
    std::uint64_t parallel_total = 0;
    for (std::future<std::uint64_t>& part : parts) {
        parallel_total += part.get();
    }
    const auto parallel_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - parallel_start);

    const auto sequential_start = std::chrono::steady_clock::now();
    const std::uint64_t sequential_total = sum_range(1, kCount);
    const auto sequential_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - sequential_start);

    const std::uint64_t expected = kCount * (kCount + 1) / 2;
    std::cout << "Потоков в пуле:  " << pool.max_threads() << '\n';
    std::cout << "Параллельная сумма:   " << parallel_total << " (" << parallel_time.count()
              << " мс)\n";
    std::cout << "Последовательная сумма: " << sequential_total << " (" << sequential_time.count()
              << " мс)\n";
    std::cout << "Ожидаемое значение:   " << expected << '\n';

    if (parallel_total != expected || sequential_total != expected) {
        std::cerr << "Ошибка: сумма не сошлась с ожидаемой\n";
        return 1;
    }
    std::cout << "Суммы сошлись.\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << "Ошибка: " << error.what() << '\n';
    return 1;
} catch (...) {
    std::cerr << "Неизвестная ошибка\n";
    return 1;
}
