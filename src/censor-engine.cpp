#include "ahpf/censor-engine.hpp"

#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>

#include <algorithm>

namespace ahpf {

namespace {

// Saves the graphics state we change and restores it on scope exit.
class DrawState {
public:
	explicit DrawState(bool blending) : srgb_(gs_framebuffer_srgb_enabled())
	{
		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_enable_blending(blending);
		if (blending)
			gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	}
	~DrawState()
	{
		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(srgb_);
	}

private:
	bool srgb_;
};

bool begin_target(gs_texrender_t *tr, uint32_t w, uint32_t h)
{
	gs_texrender_reset(tr);
	if (!gs_texrender_begin(tr, w, h))
		return false;
	struct vec4 clear;
	vec4_zero(&clear);
	gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
	gs_ortho(0.0f, static_cast<float>(w), 0.0f, static_cast<float>(h), -100.0f, 100.0f);
	return true;
}

void draw_texture(gs_texture_t *tex, uint32_t w, uint32_t h)
{
	gs_effect_t *def = obs_get_base_effect(OBS_EFFECT_DEFAULT);
	gs_effect_set_texture(gs_effect_get_param_by_name(def, "image"), tex);
	while (gs_effect_loop(def, "Draw"))
		gs_draw_sprite(tex, 0, w, h);
}

} // namespace

CensorEngine::CensorEngine()
{
	char *path = obs_module_file("shaders/censor.effect");
	obs_enter_graphics();
	if (path) {
		char *error = nullptr;
		effect_ = gs_effect_create_from_file(path, &error);
		if (!effect_)
			blog(LOG_ERROR, "[ahpf] censor shader failed: %s", error ? error : "unknown error");
		bfree(error);
	} else {
		blog(LOG_ERROR, "[ahpf] data/shaders/censor.effect not found; using solid cover only");
	}
	frame_ = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	ping_ = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	pong_ = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	obs_leave_graphics();
	bfree(path);
}

CensorEngine::~CensorEngine()
{
	obs_enter_graphics();
	gs_effect_destroy(effect_);
	gs_texrender_destroy(frame_);
	gs_texrender_destroy(ping_);
	gs_texrender_destroy(pong_);
	obs_leave_graphics();
}

void CensorEngine::draw_solid(uint32_t w, uint32_t h) const
{
	DrawState state(false);
	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	struct vec4 color;
	vec4_set(&color, 0.09f, 0.09f, 0.12f, 1.0f);
	gs_effect_set_vec4(gs_effect_get_param_by_name(solid, "color"), &color);
	while (gs_effect_loop(solid, "Solid"))
		gs_draw_sprite(nullptr, 0, w, h);
}

bool CensorEngine::capture(obs_source_t *filter, uint32_t w, uint32_t h)
{
	if (captured_ && frame_size_.w == w && frame_size_.h == h)
		return true;

	obs_source_t *target = obs_filter_get_target(filter);
	obs_source_t *parent = obs_filter_get_parent(filter);
	if (!target || !parent || !frame_ || !begin_target(frame_, w, h))
		return false;

	// Same rendering rules as obs_source_process_filter_begin, but without
	// any of its paths that draw the unfiltered input to the output.
	gs_blend_state_push();
	gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	const uint32_t flags = obs_source_get_output_flags(parent);
	if (target == parent && !(flags & OBS_SOURCE_CUSTOM_DRAW) && !(flags & OBS_SOURCE_ASYNC))
		obs_source_default_render(target);
	else
		obs_source_video_render(target);
	gs_blend_state_pop();
	gs_texrender_end(frame_);

	frame_size_ = Size{w, h};
	captured_ = true;
	processed_ = false;
	return true;
}

// Halves repeatedly so that every source pixel contributes (box filter).
bool CensorEngine::downscale(Size target)
{
	gs_texture_t *current = gs_texrender_get_texture(frame_);
	Size size = frame_size_;
	bool use_ping = true;
	do {
		const Size next{std::max(target.w, size.w / 2), std::max(target.h, size.h / 2)};
		gs_texrender_t *dst = use_ping ? ping_ : pong_;
		if (!current || !begin_target(dst, next.w, next.h))
			return false;
		{
			DrawState state(false);
			draw_texture(current, next.w, next.h);
		}
		gs_texrender_end(dst);
		current = gs_texrender_get_texture(dst);
		size = next;
		use_ping = !use_ping;
	} while (size.w > target.w || size.h > target.h);

	censored_ = current;
	return censored_ != nullptr;
}

bool CensorEngine::blur_pass(gs_texrender_t *dst, gs_texture_t *src, Size size, float dx, float dy)
{
	if (!src || !begin_target(dst, size.w, size.h))
		return false;
	{
		DrawState state(false);
		struct vec2 step;
		vec2_set(&step, dx, dy);
		gs_effect_set_texture(gs_effect_get_param_by_name(effect_, "image"), src);
		gs_effect_set_vec2(gs_effect_get_param_by_name(effect_, "texel_step"), &step);
		while (gs_effect_loop(effect_, "Gaussian"))
			gs_draw_sprite(src, 0, size.w, size.h);
	}
	gs_texrender_end(dst);
	return true;
}

bool CensorEngine::draw_censored(const FilterSettings &s, const Rect &area, uint32_t w, uint32_t h)
{
	if (!effect_ || !captured_ || s.mode == CensorMode::Solid)
		return false;

	const bool pixelate = s.mode == CensorMode::Pixelate;
	const Size small = pixelate ? pixelate_size(s, frame_size_, area) : blur_size(s, frame_size_, area);
	// Reuse within a tick only if mode and strength are unchanged: a hotkey
	// can switch to a stronger cover between two renders of the same frame.
	if (!processed_ || processed_mode_ != s.mode || processed_size_.w != small.w || processed_size_.h != small.h) {
		processed_ = false;
		if (!downscale(small))
			return false;
		if (!pixelate) {
			// Two separable iterations. Work between ping_ and pong_ without
			// reading from the render target being written.
			for (int i = 0; i < 4; ++i) {
				gs_texrender_t *dst = censored_ == gs_texrender_get_texture(ping_) ? pong_ : ping_;
				const bool horizontal = (i % 2) == 0;
				if (!blur_pass(dst, censored_, small, horizontal ? 1.0f / small.w : 0.0f,
					       horizontal ? 0.0f : 1.0f / small.h))
					return false;
				censored_ = gs_texrender_get_texture(dst);
			}
		}
		processed_ = true;
		processed_mode_ = s.mode;
		processed_size_ = small;
	}

	gs_texture_t *original = gs_texrender_get_texture(frame_);
	if (!original || !censored_)
		return false;

	DrawState state(true);
	struct vec4 rect;
	vec4_set(&rect, area.x0, area.y0, area.x1, area.y1);
	gs_effect_set_texture(gs_effect_get_param_by_name(effect_, "image"), original);
	gs_effect_set_texture(gs_effect_get_param_by_name(effect_, "censored"), censored_);
	gs_effect_set_vec4(gs_effect_get_param_by_name(effect_, "area"), &rect);
	while (gs_effect_loop(effect_, pixelate ? "CompositePoint" : "CompositeLinear"))
		gs_draw_sprite(original, 0, w, h);
	return true;
}

void CensorEngine::draw_original_frame(uint32_t w, uint32_t h) const
{
	gs_texture_t *tex = gs_texrender_get_texture(frame_);
	if (!tex)
		return;
	DrawState state(true);
	draw_texture(tex, w, h);
}

} // namespace ahpf
