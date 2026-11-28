#pragma once

#include <condition_variable>
#include <concepts>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace tpool {

// Стандартный пул потоков.
//
// Пул создаёт фиксированное число рабочих потоков (ровно max_threads) и
// разбирает очередь задач по принципу FIFO: все задачи имеют одинаковый
// приоритет. Задача — произвольный вызываемый объект с аргументами;
// результат задачи возвращается через std::future.
class ThreadPool {
public:
    // Создаёт пул с указанным максимальным количеством рабочих потоков.
    // Бросает std::invalid_argument, если max_threads == 0.
    explicit ThreadPool(std::size_t max_threads);
    // Останавливает пул: рабочие потоки дорабатывают уже поставленные
    // задачи и завершаются до возврата деструктора.
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Помещает задачу в очередь. f — вызываемый объект, args — аргументы,
    // с которыми он будет вызван. Поддерживаются move-only вызываемые
    // объекты и аргументы. Возвращает future результата; исключение из
    // задачи будет переброшено при вызове future::get().
    // Бросает std::runtime_error, если пул уже остановлен.
    template <typename F, typename... Args>
        requires std::invocable<std::decay_t<F>, std::decay_t<Args>...>
    auto enqueue(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>;

    // Блокирует текущий поток, пока не завершатся все задачи, поставленные
    // в пул на момент вызова. Задачи, добавленные параллельно вызову
    // из других потоков, могут не быть учтены.
    void wait_all();

    // Максимальное количество рабочих потоков пула.
    std::size_t max_threads() const noexcept;

private:
    void worker_loop();  // Тело рабочего потока: разбор очереди задач.

    const std::size_t max_threads_;
    std::vector<std::thread> workers_;

    std::queue<std::function<void()>> tasks_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_ = false;

    std::size_t pending_ = 0;          // Задач в очереди плюс выполняющихся.
    std::condition_variable done_cv_;  // Сигналит, когда pending_ обнулился.
};

template <typename F, typename... Args>
    requires std::invocable<std::decay_t<F>, std::decay_t<Args>...>
auto ThreadPool::enqueue(F&& f, Args&&... args)
    -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
    using Return = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

    // packaged_task move-only, а std::function требует копируемости,
    // поэтому задачу держим в shared_ptr — lifetime привязан к операции.
    auto task = std::make_shared<std::packaged_task<Return()>>(
        [fn = std::decay_t<F>(std::forward<F>(f)),
         bound = std::make_tuple(std::forward<Args>(args)...)]() mutable {
            return std::apply(std::move(fn), std::move(bound));
        });

    std::future<Return> result = task->get_future();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stop_) {
            throw std::runtime_error("ThreadPool: нельзя добавить задачу в остановленный пул");
        }
        tasks_.emplace([task] { (*task)(); });
        ++pending_;
    }
    cv_.notify_one();
    return result;
}

}  // namespace tpool
