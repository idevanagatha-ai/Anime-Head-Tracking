#include "ahpf/censor-math.hpp"

#include <algorithm>
#include <cmath>

namespace ahpf {

namespace {
float longest_px(Size frame, const Rect &r)
{
	const float w = (r.x1 - r.x0) * static_cast<float>(frame.w);
	const float h = (r.y1 - r.y0) * static_cast<float>(frame.h);
	return std::max(1.0f, std::max(w, h));
}

Size divide(Size frame, float factor)
{
	factor = std::max(1.0f, factor);
	Size out;
	out.w = std::max<uint32_t>(1, static_cast<uint32_t>(static_cast<float>(frame.w) / factor));
	out.h = std::max<uint32_t>(1, static_cast<uint32_t>(static_cast<float>(frame.h) / factor));
	return out;
}
} // namespace

Rect zone_to_rect(const Zone &z)
{
	Rect r;
	r.x0 = std::clamp(z.cx - z.w * 0.5f, 0.0f, 1.0f);
	r.y0 = std::clamp(z.cy - z.h * 0.5f, 0.0f, 1.0f);
	r.x1 = std::clamp(z.cx + z.w * 0.5f, 0.0f, 1.0f);
	r.y1 = std::clamp(z.cy + z.h * 0.5f, 0.0f, 1.0f);
	return r;
}

Size pixelate_size(const FilterSettings &s, Size frame, const Rect &area)
{
	const float min_block = std::ceil(longest_px(frame, area) / 12.0f);
	return divide(frame, std::max(static_cast<float>(s.pixel_size), min_block));
}

Size blur_size(const FilterSettings &s, Size frame, const Rect &area)
{
	const float strength = static_cast<float>(std::clamp(s.blur_strength, 0, 100)) / 100.0f;
	const float texels = 24.0f - 16.0f * strength;
	return divide(frame, longest_px(frame, area) / texels);
}

} // namespace ahpf
