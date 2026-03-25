
#include "udp_sender.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

// === entry point ===

int main()
{
    try {
        UdpSender sender;
        constexpr const char* kIp = "127.0.0.1";
        constexpr uint16_t kPort = 1234;

        const char immediate_data[] = "immediate packet";
        const char delayed_data[] = "delayed packet (2s)";
        const char recurring_data[] = "recurring packet (1s)";

        std::cout << "queueing send jobs to " << kIp << ':' << kPort << '\n';
        sender.send_packet(kIp, kPort, immediate_data, sizeof(immediate_data));
        sender.schedule_once(kIp, kPort, delayed_data, sizeof(delayed_data), 2);
        sender.schedule_recurring(kIp, kPort, recurring_data, sizeof(recurring_data), 1);

        std::cout << "keeping main thread alive for 5s" << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(5));
        std::cout << "destroying UdpSender..." << std::endl;
    } catch (const UdpSenderException& e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }

    return 0;
}

// === helper functions ===

namespace {

std::string make_errno_message(const char* context, int code)
{
    std::ostringstream stream;
    stream << "UdpSender error";
    if (context != nullptr && context[0] != '\0') {
        stream << " (" << context << ")";
    }
    stream << ": " << std::strerror(code);
    return stream.str();
}

std::string make_message(const char* context, const char* message)
{
    std::ostringstream stream;
    stream << "UdpSender error";
    if (context != nullptr && context[0] != '\0') {
        stream << " (" << context << ")";
    }
    stream << ": " << message;
    return stream.str();
}

void log_errno(const char* context, int code)
{
    std::cerr << make_errno_message(context, code) << '\n';
}

} // namespace

// === class implementation ===

UdpSender::UdpSender()
{
    m_sockfd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (m_sockfd < 0) {
        throw UdpSenderSocketCreateException(make_errno_message("socket", errno));
    }

    try {
        m_worker_state.m_thread = std::thread(&UdpSender::worker_loop, this);
    } catch (...) {
        close_socket();
        throw;
    }
}

UdpSender::~UdpSender()
{
    stop_worker();
    close_socket();
}

void UdpSender::send_packet(
    const std::string& dst_ip,
    uint16_t dst_port,
    const void* data,
    std::size_t size)
{
    enqueue_job(
        dst_ip,
        dst_port,
        data,
        size,
        std::chrono::seconds(0),
        std::chrono::seconds(0));
}

void UdpSender::schedule_once(
    const std::string& dst_ip,
    uint16_t dst_port,
    const void* data,
    std::size_t size,
    std::uint8_t delay_seconds)
{
    if (delay_seconds == 0) {
        throw UdpSenderException(make_message("schedule once", "delay_seconds must be in range 1..255"));
    }

    enqueue_job(
        dst_ip,
        dst_port,
        data,
        size,
        std::chrono::seconds(delay_seconds),
        std::chrono::seconds(0));
}


void UdpSender::schedule_recurring(
    const std::string& dst_ip,
    uint16_t dst_port,
    const void* data,
    std::size_t size,
    std::uint8_t interval_seconds)
{
    if (interval_seconds == 0) {
        throw UdpSenderException(make_message("schedule recurring", "interval_seconds must be in range 1..255"));
    }

    const auto interval = std::chrono::seconds(interval_seconds);
    enqueue_job(dst_ip, dst_port, data, size, interval, interval);
}

void UdpSender::enqueue_job(
    const std::string& dst_ip,
    uint16_t dst_port,
    const void* data,
    std::size_t size,
    std::chrono::seconds initial_delay,
    std::chrono::seconds recurring_interval)
{
    if (size > 0 && data == nullptr) {
        throw UdpSenderException(make_errno_message("send payload pointer", EINVAL));
    }

    sockaddr_in remote_addr {};
    remote_addr.sin_family = AF_INET;
    remote_addr.sin_port = htons(dst_port);

    parse_ipv4(dst_ip, &remote_addr.sin_addr, "destination ip parse");

    ScheduledJob job {};
    job.due_time = Clock::now() + initial_delay;
    job.recurring_interval = recurring_interval;
    job.remote_addr = remote_addr;

    if (size > 0) {
        const auto* payload_begin = reinterpret_cast<const std::uint8_t*>(data);
        job.payload.assign(payload_begin, payload_begin + size);
    }

    {
        std::lock_guard<std::mutex> lock(m_worker_state.m_mutex);
        if (m_worker_state.m_stopping) {
            throw UdpSenderException(make_message("enqueue packet", "sender is shutting down"));
        }

        job.order = m_worker_state.m_next_order++;
        m_worker_state.push_job_locked(std::move(job));
    }

    m_worker_state.m_cv.notify_one();
}

bool UdpSender::ScheduledJob::is_later_than(const ScheduledJob& other) const noexcept
{
    if (due_time != other.due_time) {
        return due_time > other.due_time;
    }

    return order > other.order;
}

void UdpSender::WorkerState::push_job_locked(ScheduledJob&& job)
{
    m_jobs.push_back(std::move(job));
    std::push_heap(m_jobs.begin(), m_jobs.end(), [](const ScheduledJob& lhs, const ScheduledJob& rhs) {
        return lhs.is_later_than(rhs);
    });
}

UdpSender::ScheduledJob UdpSender::WorkerState::pop_job_locked()
{
    std::pop_heap(m_jobs.begin(), m_jobs.end(), [](const ScheduledJob& lhs, const ScheduledJob& rhs) {
        return lhs.is_later_than(rhs);
    });
    ScheduledJob job = std::move(m_jobs.back());
    m_jobs.pop_back();
    return job;
}

void UdpSender::send_job(const ScheduledJob& job) noexcept
{
    char ip_buffer[INET_ADDRSTRLEN] {};
    ::inet_ntop(AF_INET, &job.remote_addr.sin_addr, ip_buffer, sizeof(ip_buffer));

    const void* payload_ptr = job.payload.empty() ? nullptr : job.payload.data();
    const ssize_t bytes_sent = ::sendto(
        m_sockfd,
        payload_ptr,
        job.payload.size(),
        0,
        reinterpret_cast<const sockaddr*>(&job.remote_addr),
        static_cast<socklen_t>(sizeof(job.remote_addr)));
    if (bytes_sent < 0) {
        log_errno("sendto", errno);
    }

    std::cout << "[send job] "
              << ip_buffer << ':' << ntohs(job.remote_addr.sin_port)
              << " bytes=" << job.payload.size()
              << " status=" << (bytes_sent >= 0 ? "ok" : "error")
              << std::endl;
}

void UdpSender::worker_loop() noexcept
{
    for (;;) {
        std::vector<ScheduledJob> ready_jobs;
        bool should_stop = false;

        {
            std::unique_lock<std::mutex> lock(m_worker_state.m_mutex);

            while (ready_jobs.empty()) {
                const auto now = Clock::now();
                while (!m_worker_state.m_jobs.empty() && m_worker_state.m_jobs.front().due_time <= now) {
                    ready_jobs.push_back(m_worker_state.pop_job_locked());
                }

                if (!ready_jobs.empty()) {
                    break;
                }

                if (m_worker_state.m_stopping) {
                    m_worker_state.m_jobs.clear();
                    should_stop = true;
                    break;
                }

                if (m_worker_state.m_jobs.empty()) {
                    m_worker_state.m_cv.wait(lock, [this] {
                        return m_worker_state.m_stopping || !m_worker_state.m_jobs.empty();
                    });
                    continue;
                }

                const auto wake_time = m_worker_state.m_jobs.front().due_time;
                m_worker_state.m_cv.wait_until(lock, wake_time, [this, wake_time] {
                    return m_worker_state.m_stopping || m_worker_state.m_jobs.empty() ||
                           m_worker_state.m_jobs.front().due_time < wake_time;
                });
            }
        }

        for (auto& job : ready_jobs) {
            send_job(job);

            if (job.recurring_interval > std::chrono::seconds(0)) {
                std::lock_guard<std::mutex> lock(m_worker_state.m_mutex);
                if (!m_worker_state.m_stopping) {
                    job.due_time = Clock::now() + job.recurring_interval;
                    job.order = m_worker_state.m_next_order++;
                    m_worker_state.push_job_locked(std::move(job));
                    m_worker_state.m_cv.notify_one();
                }
            }
        }

        if (should_stop) {
            return;
        }
    }
}

void UdpSender::stop_worker() noexcept
{
    {
        std::lock_guard<std::mutex> lock(m_worker_state.m_mutex);
        m_worker_state.m_stopping = true;
    }
    m_worker_state.m_cv.notify_one();

    if (m_worker_state.m_thread.joinable()) {
        m_worker_state.m_thread.join();
    }
}

void UdpSender::close_socket() noexcept
{
    if (m_sockfd >= 0) {
        ::close(m_sockfd);
        m_sockfd = -1;
    }
}

void UdpSender::parse_ipv4(const std::string& ip, void* out_addr, const char* context)
{
    const int rc = ::inet_pton(AF_INET, ip.c_str(), out_addr);
    if (rc == 1) {
        return;
    }

    if (rc == 0) {
        throw UdpSenderInvalidIpException(make_message(context, "invalid IPv4 address"));
    } else {
        throw UdpSenderException(make_errno_message(context, errno));
    }
}
