#pragma once

#include <atomic>
#include <cstddef>

namespace streamer {

// A blunt, process-wide cap on how many connections one accept loop
// will hand off to a worker thread at once; anything past that gets
// closed immediately, without a thread ever being spawned for it.
// Deliberately not keyed by source IP: a NAT/VPN gateway can put many
// real, distinct users behind the one apparent address (see README's
// "Restricting which interface the server listens on"), so a per-IP
// limit would throttle all of them together rather than whichever one
// is actually misbehaving. This is a backstop against unbounded thread/
// memory growth from a raw connection flood, not a substitute for
// per-account throttling (see auth/login_throttle.hpp for that, keyed
// by username instead, which stays meaningful regardless of where a
// request came from).
class ConnectionLimiter {
public:
    explicit ConnectionLimiter(std::size_t maxConcurrent) : maxConcurrent_(maxConcurrent) {}

    // Returns true and reserves a slot if under the limit; false (no
    // slot reserved) if already at capacity. Every successful call must
    // be paired with exactly one release() -- see ConnectionSlot below
    // for an RAII guard that does this automatically regardless of how
    // the connection's handling ends.
    bool tryAcquire() {
        std::size_t current = active_.load(std::memory_order_relaxed);
        while (current < maxConcurrent_) {
            if (active_.compare_exchange_weak(current, current + 1, std::memory_order_acq_rel)) {
                return true;
            }
        }
        return false;
    }

    void release() { active_.fetch_sub(1, std::memory_order_acq_rel); }

    std::size_t maxConcurrent() const { return maxConcurrent_; }

    // How many slots are reserved right now. A plain snapshot (read
    // concurrently with other threads' own tryAcquire()/release() calls
    // mid-flight), fine for reporting purposes (e.g. a periodic
    // heartbeat log line); not meant to be acted on as if it were
    // exact.
    std::size_t activeCount() const { return active_.load(std::memory_order_relaxed); }

private:
    std::size_t maxConcurrent_;
    std::atomic<std::size_t> active_{0};
};

// Releases a ConnectionLimiter slot exactly once, on whatever exit path
// a connection's handling takes (normal return, an exception, or simply
// the detached thread ending) -- construct only right after
// tryAcquire() has returned true. Movable (the moved-from instance is
// left owning nothing, releasing nothing on its own destruction): a
// connection whose own handling is split across an initial async
// negotiation phase and a later dedicated thread for the rest of its
// work (see Receiver/src/main.cpp's handleIngestConnection/
// runIngestSession split) needs this same slot to survive that handoff
// intact, not be released the moment the first phase ends.
class ConnectionSlot {
public:
    explicit ConnectionSlot(ConnectionLimiter& limiter) : limiter_(&limiter) {}
    ~ConnectionSlot() {
        if (limiter_ != nullptr) {
            limiter_->release();
        }
    }

    ConnectionSlot(const ConnectionSlot&) = delete;
    ConnectionSlot& operator=(const ConnectionSlot&) = delete;

    ConnectionSlot(ConnectionSlot&& other) noexcept : limiter_(other.limiter_) { other.limiter_ = nullptr; }
    ConnectionSlot& operator=(ConnectionSlot&& other) noexcept {
        if (this != &other) {
            if (limiter_ != nullptr) {
                limiter_->release();
            }
            limiter_ = other.limiter_;
            other.limiter_ = nullptr;
        }
        return *this;
    }

private:
    ConnectionLimiter* limiter_;
};

} // namespace streamer
