// Plain settings structure. No OBS dependency so it can be unit tested.
#pragma once

namespace ahpf {

enum class CensorMode { Solid = 0, Pixelate = 1, Gaussian = 2 };
enum class Coverage { FullFrame = 0, Zone = 1 };

// Normalised (0..1) rectangle given by centre and size.
struct Zone {
	float cx = 0.5f;
	float cy = 0.4f;
	float w = 0.6f;
	float h = 0.7f;
};

struct FilterSettings {
	bool privacy_lock = true;
	Coverage coverage = Coverage::FullFrame;
	CensorMode mode = CensorMode::Solid;
	int pixel_size = 64;    // requested block size in source pixels
	int blur_strength = 80; // 0..100
	Zone zone;
	int preview_seconds = 5;
};

// Clamps every field to a safe range (also handles NaN / bad enum values).
FilterSettings sanitize(FilterSettings s);

} // namespace ahpf
