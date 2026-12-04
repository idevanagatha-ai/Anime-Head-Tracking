// Inference scheduling (used from Phase 2) and rate measurement. No OBS dependency.
#pragma once

#include <cstdint>

namespace ahpf {

enum class PerformancePreset { Lite = 0, Balanced = 1, Quality = 2 };

double preset_target_fps(PerformancePreset p);

class FrameScheduler {
public:
	static constexpr double kMinFps = 4.0;

	explicit FrameScheduler(PerformancePreset p = PerformancePreset::Balanced) { set_preset(p); }
	void set_preset(PerformancePreset p);

	// True when a frame should be handed to the inference worker now.
	// A frame that is due while the worker is busy is skipped, never queued.
	bool should_submit(uint64_t now_ms, bool worker_busy);

	// Feed measured latency; lowers the rate under load and recovers slowly.
	void report_latency(double ms);

	double current_fps() const { return current_fps_; }
	double latency_ms() const { return latency_ema_; }
	uint64_t skipped() const { return skipped_; }

private:
	double target_fps_ = 13.0;
	double current_fps_ = 13.0;
	double latency_ema_ = 0.0;
	int good_samples_ = 0;
	bool started_ = false;
	uint64_t last_submit_ms_ = 0;
	uint64_t skipped_ = 0;
};

// Events per second over windows of at least one second.
class RateMeter {
public:
	void tick(uint64_t now_ms);
	double rate(uint64_t now_ms) const;

private:
	bool started_ = false;
	uint64_t window_start_ms_ = 0;
	uint64_t last_event_ms_ = 0;
	uint32_t count_ = 0;
	double rate_ = 0.0;
};

} // namespace ahpf
