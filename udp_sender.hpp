#pragma once

#include <netinet/in.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

class UdpSenderException : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class UdpSenderSocketCreateException : public UdpSenderException {
public:
    using UdpSenderException::UdpSenderException;
};

class UdpSenderInvalidIpException : public UdpSenderException {
public:
    using UdpSenderException::UdpSenderException;
};

// UDP sender supporting immediate, queued and recurring sending
// of a packet to some destination.
//
// Uses dedicated worker thread pulling jobs from a min-heap.
class UdpSender {
public:
    // Throws UdpSenderSocketCreateException if socket creation fails.
    UdpSender();
    ~UdpSender();

    UdpSender(const UdpSender&) = delete;
    UdpSender& operator=(const UdpSender&) = delete;

    UdpSender(UdpSender&& other) = delete;
    UdpSender& operator=(UdpSender&& other) = delete;

    // Enqueues one UDP packet for immediate sending by the worker thread.
    // Throws:
    // - UdpSenderException if size > 0 and data == nullptr.
    // - UdpSenderInvalidIpException for invalid destination IPv4 addresses.
    // - UdpSenderException for other destination-IP parsing errors.
    // - UdpSenderException if the sender is shutting down.
    //
    // Errors about sending the packet are only logged by the worker thread.
    void send_packet(
        const std::string& dst_ip,
        uint16_t dst_port,
        const void* data,
        std::size_t size);

    // Enqueues one UDP packet to be sent once after delay_seconds (1..255).
    void schedule_once(
        const std::string& dst_ip,
        uint16_t dst_port,
        const void* data,
        std::size_t size,
        std::uint8_t delay_seconds);

    // Enqueues one UDP packet to be sent repeatedly every interval_seconds (1..255).
    void schedule_recurring(
        const std::string& dst_ip,
        uint16_t dst_port,
        const void* data,
        std::size_t size,
        std::uint8_t interval_seconds);


private:
    using Clock = std::chrono::steady_clock;

    struct ScheduledJob {
        Clock::time_point due_time {};
        std::chrono::seconds recurring_interval {0};
        sockaddr_in remote_addr {};
        std::vector<std::uint8_t> payload;
        std::uint64_t order {0};

        bool is_later_than(const ScheduledJob& other) const noexcept;
    };

    struct WorkerState {
        std::thread m_thread {};
        std::mutex m_mutex {};
        std::condition_variable m_cv {};
        bool m_stopping {false};
        std::vector<ScheduledJob> m_jobs;
        std::uint64_t m_next_order {0};

        void push_job_locked(ScheduledJob&& job);
        ScheduledJob pop_job_locked();
    };

    int m_sockfd{-1};
    WorkerState m_worker_state {};

    void enqueue_job(
        const std::string& dst_ip,
        uint16_t dst_port,
        const void* data,
        std::size_t size,
        std::chrono::seconds initial_delay,
        std::chrono::seconds recurring_interval);

    void send_job(const ScheduledJob& job) noexcept;
    void worker_loop() noexcept;
    void stop_worker() noexcept;
    void close_socket() noexcept;
    void parse_ipv4(const std::string& ip, void* out_addr, const char* context);
};
