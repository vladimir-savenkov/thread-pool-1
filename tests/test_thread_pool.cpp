#include "thread_pool.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <future>
#include <iostream>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
template <typename F, typename... Args>
concept CanEnqueue = requires(tpool::ThreadPool& pool, F&& f, Args&&... args) {
    pool.enqueue(std::forward<F>(f), std::forward<Args>(args)...);
};

using UnaryTask = int (*)(int);
static_assert(CanEnqueue<UnaryTask, int>);
static_assert(!CanEnqueue<UnaryTask, const char*>);
static_assert(!CanEnqueue<UnaryTask>);
static_assert(!CanEnqueue<int>);

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

template <typename Exception, typename Function>
void check_throws(Function function, const char* message) {
    try {
        function();
        check(false, message);
    } catch (const Exception&) {
        return;
    } catch (...) {
        check(false, message);
    }
}

void test_future_result() {
    tpool::ThreadPool pool(4);
    std::future<int> f = pool.enqueue([](int a, int b) { return a + b; }, 2, 3);
    check(f.get() == 5, "task result is returned through future");
}

void test_void_task() {
    tpool::ThreadPool pool(2);
    std::atomic<bool> done{false};
    std::future<void> f = pool.enqueue([&done] { done.store(true); });
    f.get();
    check(done.load(), "void task executes");
}

void test_multiple_arguments() {
    tpool::ThreadPool pool(2);
    std::future<std::string> f =
        pool.enqueue([](std::string a, const std::string& b) { return std::move(a) + b; },
                     std::string("foo"), std::string("bar"));
    check(f.get() == "foobar", "multiple arguments are forwarded");
}

void test_lvalue_arguments_are_copied() {
    tpool::ThreadPool pool(1);
    std::string original = "before";
    std::future<std::string> f = pool.enqueue([](std::string value) { return value; }, original);
    original = "after";
    check(f.get() == "before", "lvalue argument is stored by value");
    check(original == "after", "task does not modify the original argument");
}

void test_reference_arguments() {
    tpool::ThreadPool pool(1);
    int value = 10;
    std::future<void> f = pool.enqueue([](int& argument) { argument += 5; }, std::ref(value));
    f.get();
    check(value == 15, "reference argument modifies the original object");

    std::future<bool> unwrapped =
        pool.enqueue([](auto&& argument) -> bool { return std::same_as<decltype(argument), int&>; },
                     std::ref(value));
    check(unwrapped.get(), "reference wrapper is unwrapped for generic callables");
}

void test_exception_propagates() {
    tpool::ThreadPool pool(2);
    std::future<int> f = pool.enqueue([]() -> int { throw std::runtime_error("boom"); });
    check_throws<std::runtime_error>([&f] { static_cast<void>(f.get()); },
                                     "task exception propagates through future");
}

void test_many_tasks() {
    constexpr int kTasks = 1000;
    tpool::ThreadPool pool(8);
    std::atomic<int> counter{0};
    for (int i = 0; i < kTasks; ++i) {
        pool.enqueue([&counter] { ++counter; });
    }
    pool.wait_all();
    check(counter.load() == kTasks, "all queued tasks are executed");
}

void test_parallel_execution() {
    tpool::ThreadPool pool(4);
    const auto start = std::chrono::steady_clock::now();
    std::vector<std::future<void>> futures;
    futures.reserve(4);
    for (int i = 0; i < 4; ++i) {
        futures.push_back(
            pool.enqueue([] { std::this_thread::sleep_for(std::chrono::milliseconds(200)); }));
    }
    for (std::future<void>& f : futures) {
        f.get();
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    // Последовательное выполнение заняло бы 800 мс, параллельное — около 200 мс.
    check(elapsed < std::chrono::milliseconds(550), "independent tasks run in parallel");
}

void test_concurrent_producers() {
    constexpr int kProducers = 4;
    constexpr int kTasksPerProducer = 250;
    tpool::ThreadPool pool(4);
    std::atomic<int> counter{0};
    std::latch ready(kProducers);
    std::vector<std::thread> producers;
    producers.reserve(kProducers);
    for (int i = 0; i < kProducers; ++i) {
        producers.emplace_back([&] {
            ready.arrive_and_wait();
            for (int task = 0; task < kTasksPerProducer; ++task) {
                pool.enqueue([&counter] { ++counter; });
            }
        });
    }
    for (std::thread& producer : producers) {
        producer.join();
    }
    pool.wait_all();
    check(counter.load() == kProducers * kTasksPerProducer,
          "concurrent producers enqueue all tasks without loss");
}

void test_fifo_order_single_worker() {
    tpool::ThreadPool pool(1);
    std::vector<int> order;
    std::vector<std::future<void>> futures;
    order.reserve(50);
    futures.reserve(50);
    for (int i = 0; i < 50; ++i) {
        futures.push_back(pool.enqueue([&order, i] { order.push_back(i); }));
    }
    for (std::future<void>& f : futures) {
        f.get();
    }
    check(order.size() == 50, "all ordered tasks completed");
    bool fifo = true;
    for (std::size_t i = 0; i < order.size(); ++i) {
        if (order[i] != static_cast<int>(i)) {
            fifo = false;
            break;
        }
    }
    check(fifo, "single worker processes tasks in FIFO order");
}

void test_wait_all() {
    tpool::ThreadPool pool(4);
    std::atomic<int> counter{0};
    for (int i = 0; i < 100; ++i) {
        pool.enqueue([&counter] { ++counter; });
    }
    pool.wait_all();
    check(counter.load() == 100, "wait_all waits for all pending tasks");
}

void test_move_only_arguments_and_callables() {
    tpool::ThreadPool pool(2);
    std::unique_ptr<int> ptr(new int(42));
    std::future<int> f1 = pool.enqueue([](std::unique_ptr<int> p) { return *p; }, std::move(ptr));
    check(f1.get() == 42, "move-only argument is supported");

    std::unique_ptr<int> captured(new int(7));
    std::future<int> f2 = pool.enqueue([p = std::move(captured)] { return *p; });
    check(f2.get() == 7, "move-only callable is supported");
}

void test_max_threads() {
    tpool::ThreadPool pool(3);
    check(pool.max_threads() == 3, "max_threads returns configured value");
}

void test_zero_threads_rejected() {
    check_throws<std::invalid_argument>([] { tpool::ThreadPool pool(0); },
                                        "zero threads is rejected");
}

void test_destructor_waits_pending_tasks() {
    const std::shared_ptr<std::atomic<bool>> ran(new std::atomic<bool>(false));
    {
        tpool::ThreadPool pool(2);
        pool.enqueue([ran] { ran->store(true); });
    }  // Деструктор обязан дождаться завершения поставленной задачи.
    check(ran->load(), "destructor waits for queued tasks");
}

}  // namespace

int main() try {
    test_future_result();
    test_void_task();
    test_multiple_arguments();
    test_lvalue_arguments_are_copied();
    test_reference_arguments();
    test_exception_propagates();
    test_many_tasks();
    test_concurrent_producers();
    test_parallel_execution();
    test_fifo_order_single_worker();
    test_wait_all();
    test_move_only_arguments_and_callables();
    test_max_threads();
    test_zero_threads_rejected();
    test_destructor_waits_pending_tasks();

    if (failures == 0) {
        std::cout << "Все тесты пула потоков пройдены\n";
    }
    return failures == 0 ? 0 : 1;
} catch (const std::exception& error) {
    std::cerr << "Неожиданное исключение в тестах: " << error.what() << '\n';
    return 1;
} catch (...) {
    std::cerr << "Неизвестное исключение в тестах\n";
    return 1;
}
