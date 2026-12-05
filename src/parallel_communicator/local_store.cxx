#include "local_store.h"

#include <cstring>

namespace parallel_communicator
{

void local_store::set(const std::string& key, const std::vector<std::uint8_t>& value)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        values_[key] = value;
    }
    changed_.notify_all();
}

std::vector<std::uint8_t> local_store::get(const std::string& key)
{
    std::unique_lock<std::mutex> lock(mutex_);
    changed_.wait(lock, [&] { return values_.find(key) != values_.end(); });
    return values_[key];
}

std::int64_t local_store::add(const std::string& key, std::int64_t delta)
{
    std::int64_t current = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto                        it = values_.find(key);
        if (it != values_.end() && it->second.size() == sizeof(std::int64_t))
        {
            std::memcpy(&current, it->second.data(), sizeof(std::int64_t));
        }
        current += delta;
        // Store the integer as an 8-byte value so it round-trips with the
        // byte-string payload type.
        std::vector<std::uint8_t> bytes(sizeof(std::int64_t));
        std::memcpy(bytes.data(), &current, sizeof(std::int64_t));
        values_[key] = bytes;
    }
    changed_.notify_all();
    return current;
}

bool local_store::check(const std::vector<std::string>& keys)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (const std::string& key : keys)
    {
        if (values_.find(key) == values_.end())
        {
            return false;
        }
    }
    return true;
}

bool local_store::wait(const std::vector<std::string>& keys, std::chrono::milliseconds timeout)
{
    std::unique_lock<std::mutex> lock(mutex_);
    return changed_.wait_for(lock,
        timeout,
        [&]
        {
            for (const std::string& key : keys)
            {
                if (values_.find(key) == values_.end())
                {
                    return false;
                }
            }
            return true;
        });
}

}  // namespace parallel_communicator
