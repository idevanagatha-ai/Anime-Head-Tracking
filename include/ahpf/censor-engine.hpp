// GPU censoring on the OBS graphics thread.
#pragma once

#include <obs-module.h>

#include "ahpf/censor-math.hpp"
#include "ahpf/settings.hpp"

namespace ahpf {

class CensorEngine {
public:
	CensorEngine();
	~CensorEngine();
	CensorEngine(const CensorEngine &) = delete;
	CensorEngine &operator=(const CensorEngine &) = delete;

	bool shader_ready() const { return effect_ != nullptr; }
	void begin_tick() { captured_ = false; processed_ = false; }

	// Opaque cover over the whole source. Needs no shader or capture.
	void draw_solid(uint32_t w, uint32_t h) const;

	// Renders the filter input once per tick into a texture.
	bool capture(obs_source_t *filter, uint32_t w, uint32_t h);

	// Draws the captured frame with `area` censored. Returns false without
	// drawing anything if the censored image could not be produced; the
	// caller must then draw_solid().
	bool draw_censored(const FilterSettings &s, const Rect &area, uint32_t w, uint32_t h);

	void draw_original_frame(uint32_t w, uint32_t h) const;

private:
	bool downscale(Size target);
	bool blur_pass(gs_texrender_t *dst, gs_texture_t *src, Size size, float dx, float dy);

	gs_effect_t *effect_ = nullptr;
	gs_texrender_t *frame_ = nullptr;
	gs_texrender_t *ping_ = nullptr;
	gs_texrender_t *pong_ = nullptr;
	gs_texture_t *censored_ = nullptr; // owned by ping_/pong_
	Size frame_size_;
	bool captured_ = false;
	bool processed_ = false;
	CensorMode processed_mode_ = CensorMode::Solid;
	Size processed_size_;
};

} // namespace ahpf
