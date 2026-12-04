// Single-slot worker thread: at most one frame in flight, extra frames are
// rejected (frame skipping). Used by the tracking backends from Phase 2 on.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

namespace ahpf {

template<class Frame, class Result> class InferenceWorker {
public:
	using Fn = std::function<Result(const Frame &)>;

	explicit InferenceWorker(Fn fn) : fn_(std::move(fn)), thread_([this] { run(); }) {}
	~InferenceWorker() { stop(); }
	InferenceWorker(const InferenceWorker &) = delete;
	InferenceWorker &operator=(const InferenceWorker &) = delete;

	// Never blocks on inference. False = skipped.
	bool submit(Frame frame)
	{
		{
			std::lock_guard<std::mutex> lock(mutex_);
			if (stopping_ || busy_)
				return false;
			pending_ = std::move(frame);
			busy_ = true;
		}
		cv_.notify_one();
		return true;
	}

	std::optional<Result> take_result()
	{
		std::lock_guard<std::mutex> lock(mutex_);
		std::optional<Result> out = std::move(result_);
		result_.reset();
		return out;
	}

	bool busy() const
	{
		std::lock_guard<std::mutex> lock(mutex_);
		return busy_;
	}

	uint64_t failures() const { return failures_.load(); }

	void stop()
	{
		{
			std::lock_guard<std::mutex> lock(mutex_);
			stopping_ = true;
		}
		cv_.notify_all();
		if (thread_.joinable())
			thread_.join();
	}

private:
	void run()
	{
		for (;;) {
			std::optional<Frame> frame;
			{
				std::unique_lock<std::mutex> lock(mutex_);
				cv_.wait(lock, [this] { return stopping_ || pending_.has_value(); });
				if (stopping_)
					return;
				frame = std::move(pending_);
				pending_.reset();
			}
			std::optional<Result> out;
			try {
				out = fn_(*frame);
			} catch (...) {
				// An exception must never escape into OBS; the missing
				// result makes the privacy manager fall back to cover.
				++failures_;
			}
			std::lock_guard<std::mutex> lock(mutex_);
			result_ = std::move(out);
			busy_ = false;
		}
	}

	Fn fn_;
	mutable std::mutex mutex_;
	std::condition_variable cv_;
	std::optional<Frame> pending_;
	std::optional<Result> result_;
	bool busy_ = false;
	bool stopping_ = false;
	std::atomic<uint64_t> failures_{0};
	std::thread thread_; // must stay last: starts using the members above
};

} // namespace ahpf
