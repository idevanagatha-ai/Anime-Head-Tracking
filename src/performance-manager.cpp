#include "ahpf/performance-manager.hpp"

#include <algorithm>

namespace ahpf {

double preset_target_fps(PerformancePreset p)
{
	switch (p) {
	case PerformancePreset::Lite:
		return 9.0;
	case PerformancePreset::Quality:
		return 19.0;
	case PerformancePreset::Balanced:
	default:
		return 13.0;
	}
}

void FrameScheduler::set_preset(PerformancePreset p)
{
	target_fps_ = preset_target_fps(p);
	current_fps_ = target_fps_;
	latency_ema_ = 0.0;
	good_samples_ = 0;
}

bool FrameScheduler::should_submit(uint64_t now_ms, bool worker_busy)
{
	const double interval = 1000.0 / current_fps_;
	if (started_ && static_cast<double>(now_ms - last_submit_ms_) < interval)
		return false;
	if (worker_busy) {
		++skipped_;
		return false;
	}
	started_ = true;
	last_submit_ms_ = now_ms;
	return true;
}

void FrameScheduler::report_latency(double ms)
{
	if (!(ms >= 0.0))
		return;
	latency_ema_ = latency_ema_ <= 0.0 ? ms : latency_ema_ * 0.8 + ms * 0.2;
	const double interval = 1000.0 / current_fps_;
	if (latency_ema_ > interval * 0.8) {
		current_fps_ = std::max(kMinFps, current_fps_ * 0.85);
		good_samples_ = 0;
	} else if (latency_ema_ < interval * 0.4) {
		if (++good_samples_ >= 20) {
			current_fps_ = std::min(target_fps_, current_fps_ + 1.0);
			good_samples_ = 0;
		}
	} else {
		good_samples_ = 0;
	}
}

void RateMeter::tick(uint64_t now_ms)
{
	last_event_ms_ = now_ms;
	if (!started_) {
		started_ = true;
		window_start_ms_ = now_ms;
		return;
	}
	++count_;
	const uint64_t span = now_ms - window_start_ms_;
	if (span >= 1000) {
		rate_ = count_ * 1000.0 / static_cast<double>(span);
		count_ = 0;
		window_start_ms_ = now_ms;
	}
}

double RateMeter::rate(uint64_t now_ms) const
{
	if (!started_ || now_ms - last_event_ms_ > 2000)
		return 0.0;
	return rate_;
}

} // namespace ahpf
