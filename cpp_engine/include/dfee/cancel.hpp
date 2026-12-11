#pragma once

// Cancels a long engine operation (a RAW open) from another thread. The worker
// checks cancelled() between its own steps and, for the span of a library call
// that can stop itself (LibRaw::setCancelFlag), attaches a canceller that cancel()
// invokes. A cancel that lands before the attach still reaches the library: attach
// calls the canceller at once. Reset before each operation that reuses the token.

#include <atomic>
#include <functional>
#include <mutex>
#include <utility>

namespace dfee {

class CancelToken {
public:
    // Detaches on destruction, so the canceller (which may hold a pointer to the
    // library object) is never called after the library call has returned.
    class Attachment {
    public:
        Attachment(const Attachment&) = delete;
        Attachment& operator=(const Attachment&) = delete;
        ~Attachment() {
            if (!token_) return;
            const std::lock_guard lock(token_->mutex_);
            token_->canceller_ = nullptr;
        }

    private:
        friend class CancelToken;
        explicit Attachment(const CancelToken* token) : token_(token) {}
        const CancelToken* token_;
    };

    void cancel() noexcept {
        cancelled_.store(true, std::memory_order_release);
        const std::lock_guard lock(mutex_);
        if (canceller_) canceller_();
    }

    void reset() noexcept { cancelled_.store(false, std::memory_order_release); }

    [[nodiscard]] bool cancelled() const noexcept { return cancelled_.load(std::memory_order_acquire); }

    [[nodiscard]] Attachment attach(std::function<void()> canceller) const {
        const std::lock_guard lock(mutex_);
        canceller_ = std::move(canceller);
        if (cancelled_.load(std::memory_order_acquire) && canceller_) canceller_();
        return Attachment(this);
    }

private:
    std::atomic<bool> cancelled_{false};
    mutable std::mutex mutex_;
    mutable std::function<void()> canceller_;
};

}  // namespace dfee
