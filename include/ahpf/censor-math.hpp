// Pure geometry / strength calculations for the censor engine.
#pragma once

#include <cstdint>

#include "ahpf/settings.hpp"

namespace ahpf {

struct Rect {
	float x0 = 0, y0 = 0, x1 = 1, y1 = 1; // normalised
};

struct Size {
	uint32_t w = 1, h = 1;
};

Rect zone_to_rect(const Zone &zone);

// Size of the intermediate image used for pixelation. At most 12 blocks span
// the longest side of the covered area, whatever the user asks for.
Size pixelate_size(const FilterSettings &s, Size frame, const Rect &area);

// Size of the intermediate image used for Gaussian blur. The longest side of
// the covered area is reduced to between 8 and 24 texels.
Size blur_size(const FilterSettings &s, Size frame, const Rect &area);

} // namespace ahpf
