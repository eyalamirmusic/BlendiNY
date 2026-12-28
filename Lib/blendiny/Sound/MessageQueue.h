#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <atomic>
#include <bit>
#include <cstdint>
#include <optional>

namespace blendiny::Sound
{
// Delivers every message in order from one thread to one other, without locks or
// allocation.
template <typename Message, int capacity>
class MessageQueue
{
public:
    static_assert(std::has_single_bit((unsigned) capacity));

    // Sending thread only. False, and nothing sent, if fewer than placesToKeepFree
    // places would be left.
    bool tryPush(const Message& message, int placesToKeepFree = 0) noexcept
    {
        auto end = numPushed.load(std::memory_order_relaxed);
        auto numWaiting = (int) (end - numPopped.load(std::memory_order_acquire));

        if (numWaiting + placesToKeepFree >= capacity)
            return false;

        messages[placeOf(end)] = message;
        numPushed.store(end + 1, std::memory_order_release);
        return true;
    }

    // Receiving thread only.
    std::optional<Message> tryPop() noexcept
    {
        auto begin = numPopped.load(std::memory_order_relaxed);

        if (begin == numPushed.load(std::memory_order_acquire))
            return std::nullopt;

        auto message = std::optional {messages[placeOf(begin)]};
        numPopped.store(begin + 1, std::memory_order_release);
        return message;
    }

private:
    static int placeOf(std::uint32_t count) noexcept
    {
        return (int) (count % (std::uint32_t) capacity);
    }

    std::atomic<std::uint32_t> numPushed {0};
    std::atomic<std::uint32_t> numPopped {0};
    eacp::Array<Message, capacity> messages;
};
} // namespace blendiny::Sound
