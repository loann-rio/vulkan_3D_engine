#pragma once

#include <array>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>
#include <unordered_map>
#include <string>

enum class TaskPriority : uint8_t {
    High = 0,
    Normal = 1,
    Low = 2
};

class ThreadPool {
public:
    explicit ThreadPool(size_t threadCount = std::max(1u, std::thread::hardware_concurrency() - 1)) {
        workers.reserve(threadCount);
        for (size_t i = 0; i < threadCount; ++i) {
            workers.emplace_back([this] { workerLoop(); });
        }
    }

    ~ThreadPool() {
        {
            std::lock_guard<std::mutex> lock(mtx);
            stopping = true;
        }
        cv.notify_all();
        for (auto& w : workers) {
            if (w.joinable()) {
                w.join();
            }
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template <typename F>
    void enqueue(F&& job, TaskPriority priority = TaskPriority::Normal, std::string tag = "default") {
        {
            std::lock_guard<std::mutex> lock(mtx);
            if (stopping) {
                return;
            }

            if (taggedJobs.find(tag) == taggedJobs.end()) {
                taggedJobs[tag] = std::array<std::queue<std::function<void()>>, 3>();
            }

            taggedJobs[tag][static_cast<size_t>(priority)].emplace(std::forward<F>(job));
            inFlight[tag]++;
        }
        cv.notify_one();
    }

    void join(std::string tag = "default") {
        std::unique_lock<std::mutex> lock(mtx);

        while (inFlight[tag] > 0) {
            std::function<void()> job;

            for (auto& q : taggedJobs[tag]) {
                if (!q.empty()) {
                    job = std::move(q.front());
                    q.pop();
                    break;
                }
            }

            if (!job) {
                doneCv.wait(lock);
                continue;
            }

            lock.unlock();
            job();
            lock.lock();

            if (--inFlight[tag] == 0) {
                doneCv.notify_all();
            }
        }
    }

    void clearLowPriority() {
        std::lock_guard<std::mutex> lock(mtx);
        for (auto& taggedQueue : taggedJobs) {
            std::queue<std::function<void()>> empty;
            std::swap(taggedQueue.second[static_cast<size_t>(TaskPriority::Low)], empty);
        }
    }

    size_t size() const { return workers.size(); }

private:
    bool hasPendingJobs() const {
        for (const auto& q : taggedJobs) {
            for (const auto& queue : q.second) {
                if (!queue.empty()) {
                    return true;
                }
            }
        }
        return false;
    }

    void workerLoop() {
        while (true) {
            std::function<void()> job;
            std::string jobTag;

            {
                std::unique_lock<std::mutex> lock(mtx);
                cv.wait(lock, [this] { return stopping || hasPendingJobs(); });

                if (stopping && !hasPendingJobs()) {
                    return;
                }
                
                for (uint8_t i = 0; i < 3 && !job; ++i) {
                    for (auto& [tag, queues] : taggedJobs) {
                        if (!queues[i].empty()) {
                            job = std::move(queues[i].front());
                            queues[i].pop();
                            jobTag = tag;
                            break;
                        }
                    }
                }
            }

            job();

            {
                std::lock_guard<std::mutex> lock(mtx);
                if (--inFlight[jobTag] == 0) {
                    doneCv.notify_all();
                }
            }
        }
    }

    std::vector<std::thread> workers;
    std::unordered_map<std::string, std::array<std::queue<std::function<void()>>, 3>> taggedJobs;
    std::mutex mtx;
    std::condition_variable cv;
    std::condition_variable doneCv;
    std::unordered_map<std::string, size_t> inFlight;
    bool stopping = false;
};