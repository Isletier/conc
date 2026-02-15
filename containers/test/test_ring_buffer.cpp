#include <gtest/gtest.h>
#include "ring_buffer.hpp"

using namespace conc;

class RingBufferTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup code for each test
    }

    void TearDown() override {
        // Cleanup code for each test
    }
};

// Basic functionality tests
TEST_F(RingBufferTest, EmptyStackPopReturnsEmpty) {
    ring_buffer<int> s;
    s.put(4);
}

// Simpler test to isolate the exact issue
TEST_F(RingBufferTest, PutLoad) {
    ring_buffer<int> s;
    
    // Very rapid operations to trigger race condition
    std::vector<std::thread> threads;
    const int num_threads = 8;
    std::atomic<std::size_t> count;
    
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&s, i, &count]() {
            thread_local int put_times = 0;
            for (int j = 0; j < 1000; ++j) {
                int t = j;
                if(s.put(std::move(t))) {
                    put_times++;
                }
            }

            count.fetch_add(put_times);
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }

    std::cout << "Total Puts:" << count << std::endl;
}

TEST_F(RingBufferTest, HighContentionScenario) {
    auto q = new ring_buffer<int>();
    const int num_threads = 16;
    const int iterations = 10000;
    
    std::vector<std::thread> threads;
    std::atomic<int> successful_put{0};
    std::atomic<int> successful_pop{0};
    
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&q, &successful_put, &successful_pop, t, iterations]() {
            for (int i = 0; i < iterations; ++i) {
                // Alternate between push and pop to maximize contention
                if ((t + i) % 2 == 0) {
                    if(q->put(t * iterations + i)) {
                        successful_put.fetch_add(1);
                    }
                } else {
                    auto result = q->take();
                    if (result.has_value()) {
                        successful_pop.fetch_add(1);
                    }
                }
            }
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }

    q->print_buff();
    std::cout << "succesfull put:" << successful_put << std::endl;
    std::cout << "succesfull pop:" << successful_pop << std::endl;
}


