#include "pch.h"

#include "../src/assetManager/ThreadPool.h"

#include <atomic>
#include <future>


TEST(ThreadPool, CreatesRequestedThreads) {
    ThreadPool pool(3);

    EXPECT_EQ(pool.size(), 3u);
}

TEST(ThreadPool, JoinWaitsForAllJobs) {
    ThreadPool pool(4);
    std::atomic<int> counter{ 0 };

    for (int i = 0; i < 100; i++)
        pool.enqueue([&] { counter++; });

    pool.join();

    EXPECT_EQ(counter, 100);
}

TEST(ThreadPool, DestructorRunsPendingJobs) {
    std::atomic<int> counter{ 0 };

    {
        ThreadPool pool(2);
        for (int i = 0; i < 50; i++)
            pool.enqueue([&] { counter++; });
    }

    EXPECT_EQ(counter, 50);
}

TEST(ThreadPool, JoinOnlyWaitsForItsTag) {
    ThreadPool pool(1);
    std::promise<void> release;
    std::shared_future<void> released = release.get_future().share();
    std::atomic<int> counter{ 0 };

    pool.enqueue([released] { released.wait(); }, TaskPriority::Normal, "blocking");
    pool.enqueue([&] { counter++; }, TaskPriority::Normal, "work");

    pool.join("work");
    EXPECT_EQ(counter, 1);

    release.set_value();
    pool.join("blocking");
}

TEST(ThreadPool, RunsHigherPriorityFirst) {
    ThreadPool pool(1);
    std::promise<void> release;
    std::shared_future<void> released = release.get_future().share();
    std::vector<TaskPriority> order;

    std::promise<void> started;
    pool.enqueue([&started, released] { started.set_value(); released.wait(); }, TaskPriority::High, "blocking");
    started.get_future().wait();

    pool.enqueue([&] { order.push_back(TaskPriority::Low); }, TaskPriority::Low);
    pool.enqueue([&] { order.push_back(TaskPriority::Normal); }, TaskPriority::Normal);
    pool.enqueue([&] { order.push_back(TaskPriority::High); }, TaskPriority::High);

    pool.join();

    release.set_value();
    pool.join("blocking");

    std::vector<TaskPriority> expected = { TaskPriority::High, TaskPriority::Normal, TaskPriority::Low };
    EXPECT_EQ(order, expected);
}

TEST(ThreadPool, ClearLowPriorityDropsOnlyLowJobs) {
    ThreadPool pool(1);
    std::promise<void> release;
    std::shared_future<void> released = release.get_future().share();
    std::atomic<int> lowCounter{ 0 };
    std::atomic<int> normalCounter{ 0 };

    std::promise<void> started;
    pool.enqueue([&started, released] { started.set_value(); released.wait(); }, TaskPriority::High, "blocking");
    started.get_future().wait();

    for (int i = 0; i < 10; i++) {
        pool.enqueue([&] { lowCounter++; }, TaskPriority::Low, "low");
        pool.enqueue([&] { normalCounter++; }, TaskPriority::Normal);
    }

    pool.clearLowPriority();

    release.set_value();
    pool.join();
    pool.join("blocking");

    EXPECT_EQ(lowCounter, 0);
    EXPECT_EQ(normalCounter, 10);
}
