#pragma once

#include <cstddef>
#include <atomic>
#include <cstdint>
#include <optional>
#include <iostream>

namespace conc {

template<typename T, std::size_t buff_size = 1024>
class ring_buffer {
    static_assert(buff_size >= 16);

    static consteval int log(std::size_t const& s) {
        auto num = s;
        int result = 0;
        while(num >>= 1) {
            result++;
        }
        return result;
    }

    static consteval std::uint64_t generate_bit_map(int const& s) {
        std::uint64_t result = 0x00000000;
        int size = s;
        while(size--) {
            result |= 0x00000001;
            result <<= 1;
        }

        return result;
    }

    static constexpr int STATUS_AND_PADDING_BIT_SIZE = log(buff_size);
    static_assert(STATUS_AND_PADDING_BIT_SIZE <= 62 && STATUS_AND_PADDING_BIT_SIZE >= 2);
    static constexpr int EPOCH_BIT_SIZE = 64 - STATUS_AND_PADDING_BIT_SIZE;
    static_assert(EPOCH_BIT_SIZE <= 62 && EPOCH_BIT_SIZE >= 2);

    static constexpr std::uint64_t STATUS_BIT_MAP = generate_bit_map(STATUS_AND_PADDING_BIT_SIZE);
    static constexpr std::uint64_t EPOCH_BIT_MAP  = generate_bit_map(EPOCH_BIT_SIZE) << STATUS_AND_PADDING_BIT_SIZE;

    struct status {
        enum state {
            used,
            consuming,
            unused,
            producing
        };

        std::uint64_t   m_epoch   : EPOCH_BIT_SIZE;
        state           m_state      : STATUS_AND_PADDING_BIT_SIZE;

        //operator std::uint64_t() {
        //    return std::bit_cast<std::uint64_t>(*this);
        //}
    };

    static_assert(sizeof(status) == 8);

    static std::uint64_t extract_epoch(std::size_t index) {
        return index &= EPOCH_BIT_MAP >> STATUS_AND_PADDING_BIT_SIZE;
    }

    static std::uint64_t extract_status(std::size_t index) {
        return index &= STATUS_BIT_MAP;
    }


    struct cell {
        int item;
        std::atomic<status> m_status = status{0, status::unused};
    };

   public:
    ring_buffer() {
        m_head.store(0, std::memory_order_relaxed);
        m_tail.store(0, std::memory_order_relaxed);
    }
                                                      //head epoch
    // unused 1 consuming 0 used 0 producing 0 unused 0

    bool put(int&& element) {
        std::size_t head;
        do {
            head = m_head.load();
            status st = m_buff[head % buff_size].m_status.load();
            auto expected_epoch = extract_epoch(head);


            if(st.m_state == status::used || st.m_state == status::consuming) {
                
                return false;
            }

            auto desired_capture = status{extract_epoch(head), status::producing};
            if(st == desired_capture) {
                m_head.compare_exchange_weak(head, head + 1);
                continue;
            }

            //if(status == status::unused) {
                if(m_buff[head % buff_size].m_status.compare_exchange_strong(status, status::producing)) {
                    break;
                }
            //}

        } while(true);

        m_buff[head % buff_size].item = std::move(element);
        m_buff[head % buff_size].m_status.store(status::used);
        m_head.compare_exchange_strong(head, head + 1);

        return true;
    }

    std::optional<int> take() {
        std::size_t tail;
        do {
            tail = m_tail.load();
            auto status = m_buff[tail % buff_size].m_status.load(std::memory_order_relaxed);

            if(status == status::unused || status == status::producing) {
                return {};
            }

            if(status == status::consuming) {
                m_tail.compare_exchange_weak(tail, tail + 1);
                continue;
            }

            //if(status == status::used) {
                if(m_buff[tail % buff_size].m_status.compare_exchange_strong(status, status::consuming)) {
                    break;
                }
            //}

        } while(true);

        auto result = std::move(m_buff[tail % buff_size].item);
        m_buff[tail % buff_size].m_status.store(status::unused);
        m_tail.compare_exchange_strong(tail, tail + 1);

        return result;
    }

   public:
    void print_buff() {
        for(std::size_t i = 0; i < buff_size; ++i) {
            std::cout << m_buff[i].item << ":" << (int)(m_buff[i].m_status.load()) << " | ";
        }

        std::cout << '\n' << "head: " << m_head << '\n' << "tail: " << m_tail << std::endl;
    }

   private:
    cell m_buff[buff_size];

    std::atomic<std::size_t> m_head;
    std::atomic<std::size_t> m_tail;
};

}

