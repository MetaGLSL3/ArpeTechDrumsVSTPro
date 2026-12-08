#pragma once

#include <atomic>
#include <memory>

namespace ATD
{
template <typename Content>
class Mailbox
{
public:
    Mailbox() = default;
    Mailbox(const Mailbox&) = delete;
    Mailbox& operator=(const Mailbox&) = delete;

    ~Mailbox()
    {
        delete pending.load();
        delete retired.load();
    }

    void publish(std::unique_ptr<Content> content) noexcept
    {
        collect();
        delete pending.exchange(content.release());
    }

    void collect() noexcept { delete retired.exchange(nullptr); }

    std::unique_ptr<Content> receive() noexcept { return std::unique_ptr<Content>{pending.exchange(nullptr)}; }

    bool retire(std::unique_ptr<Content>& content) noexcept
    {
        Content* expected = nullptr;
        if (!retired.compare_exchange_strong(expected, content.get()))
            return false;
        static_cast<void>(content.release());
        return true;
    }

    bool hasPending() const noexcept { return pending.load() != nullptr; }

private:
    std::atomic<Content*> pending{nullptr};
    std::atomic<Content*> retired{nullptr};
};
}
