#include "ahpf/settings.hpp"

#include <algorithm>
#include <cmath>

namespace ahpf {

namespace {
float clamp_finite(float v, float lo, float hi, float fallback)
{
	if (!std::isfinite(v))
		return fallback;
	return std::min(hi, std::max(lo, v));
}
} // namespace

FilterSettings sanitize(FilterSettings s)
{
	const Zone def;
	if (s.coverage != Coverage::FullFrame && s.coverage != Coverage::Zone)
		s.coverage = Coverage::FullFrame;
	if (s.mode != CensorMode::Solid && s.mode != CensorMode::Pixelate && s.mode != CensorMode::Gaussian)
		s.mode = CensorMode::Solid;
	s.pixel_size = std::clamp(s.pixel_size, 24, 200);
	s.blur_strength = std::clamp(s.blur_strength, 0, 100);
	s.preview_seconds = std::clamp(s.preview_seconds, 1, 15);
	s.zone.cx = clamp_finite(s.zone.cx, 0.0f, 1.0f, def.cx);
	s.zone.cy = clamp_finite(s.zone.cy, 0.0f, 1.0f, def.cy);
	// Minimum zone size prevents a "cover" that covers nothing.
	s.zone.w = clamp_finite(s.zone.w, 0.25f, 1.0f, def.w);
	s.zone.h = clamp_finite(s.zone.h, 0.30f, 1.0f, def.h);
	return s;
}

} // namespace ahpf
