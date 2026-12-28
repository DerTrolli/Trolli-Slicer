#pragma once
// Trolli Slicer: unpacks a file of an archive on another thread, while this one already reads what is there.

#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <string>
#include <thread>

#include "../miniz_extension.hpp"

namespace Slic3r {

// Calls consume(data, size, last) on this thread for the whole file, in order. What consume() throws comes out of here.
// Returns the same as mz_zip_reader_extract_to_callback(). Nothing else may use the archive meanwhile.
template<class Consume> mz_bool extract_in_background(mz_zip_archive &archive, const mz_zip_archive_file_stat &stat, Consume consume)
{
    static constexpr const size_t BLOCK_SIZE = 256 * 1024;
    static constexpr const size_t MAX_BLOCKS = 4;

    if (stat.m_uncomp_size < 4 * BLOCK_SIZE) {
        // Not worth a thread.
        struct Data { Consume &consume; mz_uint64 size; } data{ consume, stat.m_uncomp_size };
        mz_file_write_func callback = [](void *opaque, mz_uint64 offset, const void *buf, size_t n) -> size_t {
            Data &data = *static_cast<Data*>(opaque);
            data.consume(static_cast<const char*>(buf), n, offset + n == data.size);
            return n;
        };
        return mz_zip_reader_extract_to_callback(&archive, stat.m_file_index, callback, &data, 0);
    }

    struct Queue
    {
        std::mutex              mutex;
        std::condition_variable changed;
        std::deque<std::string> blocks;
        std::string             block;      // being filled, only used by the unpacking thread
        bool                    finished { false };
        bool                    stopped  { false };
        mz_bool                 result   { 0 };

        // false if nobody wants the rest any more
        bool push()
        {
            std::unique_lock<std::mutex> lock(mutex);
            changed.wait(lock, [this]() { return stopped || blocks.size() < MAX_BLOCKS; });
            if (stopped)
                return false;
            blocks.emplace_back(std::move(block));
            block = std::string();
            lock.unlock();
            changed.notify_all();
            return true;
        }
    } queue;

    std::thread unpacking([&archive, &stat, &queue]() {
        mz_bool result = 0;
        try {
            mz_file_write_func callback = [](void *opaque, mz_uint64, const void *buf, size_t n) -> size_t {
                Queue &queue = *static_cast<Queue*>(opaque);
                try {
                    if (queue.block.empty())
                        queue.block.reserve(BLOCK_SIZE + n);
                    queue.block.append(static_cast<const char*>(buf), n);
                    return queue.block.size() < BLOCK_SIZE || queue.push() ? n : 0;
                } catch (...) {
                    return 0; // out of memory, the extraction fails
                }
            };
            result = mz_zip_reader_extract_to_callback(&archive, stat.m_file_index, callback, &queue, 0);
            if (! queue.block.empty() && ! queue.push())
                result = 0;
        } catch (...) {
            result = 0;
        }
        std::lock_guard<std::mutex> lock(queue.mutex);
        queue.result   = result;
        queue.finished = true;
        queue.changed.notify_all();
    });

    std::exception_ptr error;
    try {
        mz_uint64 offset = 0;
        for (;;) {
            std::unique_lock<std::mutex> lock(queue.mutex);
            queue.changed.wait(lock, [&queue]() { return queue.finished || ! queue.blocks.empty(); });
            if (queue.blocks.empty())
                break;
            const std::string block = std::move(queue.blocks.front());
            queue.blocks.pop_front();
            lock.unlock();
            queue.changed.notify_all();
            offset += block.size();
            consume(block.data(), block.size(), offset == stat.m_uncomp_size);
        }
    } catch (...) {
        error = std::current_exception();
    }
    {
        std::lock_guard<std::mutex> lock(queue.mutex);
        queue.stopped = true;
    }
    queue.changed.notify_all();
    unpacking.join();
    if (error)
        std::rethrow_exception(error);
    return queue.result;
}

} // namespace Slic3r
