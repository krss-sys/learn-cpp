#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>

template <typename T>
class ThreadSafeQueue {
   private:
    std::deque<T> queue_;
    mutable std::mutex mtx_;
    std::condition_variable cv_;
    size_t capacity_ = 0;
    bool closed_ = false;

   public:
    explicit ThreadSafeQueue(size_t capacity = 0) : capacity_(capacity) {}

    void push(T item) {
        std::lock_guard<std::mutex> lock(mtx_);
        queue_.push_back(std::move(item));
        cv_.notify_one();
    }

    bool try_push(T& item) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (closed_) return false;
        if (capacity_ > 0 && queue_.size() >= capacity_) return false;
        queue_.push_back(std::move(item));
        cv_.notify_one();
        return true;
    }

    std::optional<T> pop() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return closed_ || !queue_.empty(); });
        if (queue_.empty()) return std::nullopt;
        T item = std::move(queue_.front());
        queue_.pop_front();
        return item;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return queue_.size();
    }

    void close() {
        std::lock_guard<std::mutex> lock(mtx_);
        closed_ = true;
        cv_.notify_all();
    }
};