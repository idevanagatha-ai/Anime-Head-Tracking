// Fail-closed privacy state machine. No OBS dependency.
// Not thread safe: the owner serialises access.
#pragma once

#include <cstdint>

namespace ahpf {

enum class PrivacyState { Starting, Tracking, Holding, Lost, Emergency, Preview, ShowOriginal };

// Original = unfiltered webcam. Avatar = anime head composite (Phase 3/4).
// Cover = censor the configured area.
enum class Output { Original, Avatar, Cover };

struct Decision {
	PrivacyState state = PrivacyState::Starting;
	Output output = Output::Cover;
	uint64_t preview_remaining_ms = 0;
};

class PrivacyManager {
public:
	static constexpr uint64_t kTrackingFreshMs = 200; // face age still "live"
	static constexpr uint64_t kHoldMs = 600;          // keep last avatar pose

	// Turning the lock on cancels preview and show-original immediately.
	void set_privacy_lock(bool locked);
	bool privacy_lock() const { return locked_; }

	void set_emergency(bool on);
	bool emergency() const { return emergency_; }

	// Both return false (and do nothing) while locked or in emergency.
	bool request_preview(uint64_t now_ms, uint64_t duration_ms);
	bool set_show_original(bool on);
	bool show_original() const { return show_original_; }

	void cancel_reveal(); // end preview / show-original
	void on_face(uint64_t now_ms);
	void reset_tracking(); // camera (re)connected or resolution changed

	Decision decide(uint64_t now_ms, bool avatar_available);

private:
	bool locked_ = true;
	bool emergency_ = false;
	bool show_original_ = false;
	bool has_face_ = false;
	uint64_t last_face_ms_ = 0;
	uint64_t preview_end_ms_ = 0;
};

const char *privacy_state_name(PrivacyState s);

} // namespace ahpf
