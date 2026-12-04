#include "ahpf/privacy-manager.hpp"

namespace ahpf {

void PrivacyManager::set_privacy_lock(bool locked)
{
	locked_ = locked;
	if (locked_)
		cancel_reveal();
}

void PrivacyManager::set_emergency(bool on)
{
	emergency_ = on;
	if (emergency_)
		cancel_reveal();
}

bool PrivacyManager::request_preview(uint64_t now_ms, uint64_t duration_ms)
{
	if (locked_ || emergency_ || duration_ms == 0)
		return false;
	preview_end_ms_ = now_ms + duration_ms;
	return true;
}

bool PrivacyManager::set_show_original(bool on)
{
	if (on && (locked_ || emergency_))
		return false;
	show_original_ = on;
	return true;
}

void PrivacyManager::cancel_reveal()
{
	show_original_ = false;
	preview_end_ms_ = 0;
}

void PrivacyManager::on_face(uint64_t now_ms)
{
	has_face_ = true;
	last_face_ms_ = now_ms;
}

void PrivacyManager::reset_tracking()
{
	has_face_ = false;
	last_face_ms_ = 0;
}

Decision PrivacyManager::decide(uint64_t now_ms, bool avatar_available)
{
	Decision d;
	if (emergency_) {
		d.state = PrivacyState::Emergency;
		return d;
	}
	if (!locked_ && show_original_) {
		d.state = PrivacyState::ShowOriginal;
		d.output = Output::Original;
		return d;
	}
	if (preview_end_ms_ != 0) {
		if (!locked_ && now_ms < preview_end_ms_) {
			d.state = PrivacyState::Preview;
			d.output = Output::Original;
			d.preview_remaining_ms = preview_end_ms_ - now_ms;
			return d;
		}
		preview_end_ms_ = 0;
	}
	if (!has_face_) {
		d.state = PrivacyState::Starting;
		return d;
	}
	// A timestamp from the future is treated as untrustworthy.
	if (now_ms < last_face_ms_ || now_ms - last_face_ms_ > kHoldMs) {
		d.state = PrivacyState::Lost;
		return d;
	}
	d.state = (now_ms - last_face_ms_ <= kTrackingFreshMs) ? PrivacyState::Tracking : PrivacyState::Holding;
	d.output = avatar_available ? Output::Avatar : Output::Cover;
	return d;
}

const char *privacy_state_name(PrivacyState s)
{
	switch (s) {
	case PrivacyState::Starting:
		return "Starting";
	case PrivacyState::Tracking:
		return "Tracking";
	case PrivacyState::Holding:
		return "Holding";
	case PrivacyState::Lost:
		return "Lost";
	case PrivacyState::Emergency:
		return "Emergency";
	case PrivacyState::Preview:
		return "Preview";
	case PrivacyState::ShowOriginal:
		return "ShowOriginal";
	}
	return "?";
}

} // namespace ahpf
