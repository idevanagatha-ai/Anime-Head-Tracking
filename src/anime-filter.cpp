// OBS glue: filter registration, settings, hotkeys and rendering.
//
// Privacy rule for this file: once the filter instance exists, no failure path
// may draw the unfiltered input. obs_source_skip_video_filter() is only called
// when the user has explicitly unlocked and asked to see the original.
#include "ahpf/anime-filter.hpp"

#include <util/platform.h>

#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>

#include "ahpf/censor-engine.hpp"
#include "ahpf/performance-manager.hpp"
#include "ahpf/privacy-manager.hpp"
#include "ahpf/settings.hpp"

namespace ahpf {
namespace {

constexpr const char *kFilterId = "anime_head_privacy_filter";

struct Filter {
	obs_source_t *context = nullptr;

	std::mutex mutex; // guards settings, privacy, meters
	FilterSettings settings;
	PrivacyManager privacy;
	RateMeter output_rate;

	std::unique_ptr<CensorEngine> engine;
	os_cpu_usage_info_t *cpu = nullptr;

	// Graphics/tick thread only.
	uint32_t width = 0;
	uint32_t height = 0;
	bool counted_this_tick = false;

	// Hotkeys live on the parent source so OBS saves their bindings.
	obs_hotkey_id hk_emergency = OBS_INVALID_HOTKEY_ID;
	obs_hotkey_id hk_preview = OBS_INVALID_HOTKEY_ID;
	obs_hotkey_id hk_relock = OBS_INVALID_HOTKEY_ID;
	bool hotkeys_registered = false;
};

uint64_t now_ms()
{
	return os_gettime_ns() / 1000000ULL;
}

// ---------------------------------------------------------------- actions

void toggle_emergency(Filter *f)
{
	std::lock_guard<std::mutex> lock(f->mutex);
	f->privacy.set_emergency(!f->privacy.emergency());
}

void start_preview(Filter *f)
{
	std::lock_guard<std::mutex> lock(f->mutex);
	if (!f->privacy.request_preview(now_ms(), 1000ULL * f->settings.preview_seconds))
		blog(LOG_INFO, "[ahpf] preview refused: privacy lock or emergency active");
}

void toggle_original(Filter *f)
{
	std::lock_guard<std::mutex> lock(f->mutex);
	if (!f->privacy.set_show_original(!f->privacy.show_original()))
		blog(LOG_INFO, "[ahpf] show original refused: privacy lock or emergency active");
}

void relock(Filter *f)
{
	{
		std::lock_guard<std::mutex> lock(f->mutex);
		f->privacy.set_privacy_lock(true);
		f->settings.privacy_lock = true;
	}
	obs_data_t *data = obs_source_get_settings(f->context);
	obs_data_set_bool(data, "privacy_lock", true);
	obs_data_release(data);
	obs_source_update_properties(f->context);
}

void hotkey_emergency(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed)
		toggle_emergency(static_cast<Filter *>(data));
}

void hotkey_preview(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed)
		start_preview(static_cast<Filter *>(data));
}

void hotkey_relock(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (pressed)
		relock(static_cast<Filter *>(data));
}

void register_hotkeys(Filter *f, obs_source_t *parent)
{
	f->hk_emergency = obs_hotkey_register_source(parent, "ahpf.emergency", obs_module_text("Hotkey.Emergency"),
						     hotkey_emergency, f);
	f->hk_preview = obs_hotkey_register_source(parent, "ahpf.preview", obs_module_text("Hotkey.Preview"),
						   hotkey_preview, f);
	f->hk_relock = obs_hotkey_register_source(parent, "ahpf.relock", obs_module_text("Hotkey.Relock"),
						  hotkey_relock, f);
	f->hotkeys_registered = true;
}

void unregister_hotkeys(Filter *f)
{
	for (obs_hotkey_id *id : {&f->hk_emergency, &f->hk_preview, &f->hk_relock}) {
		if (*id != OBS_INVALID_HOTKEY_ID)
			obs_hotkey_unregister(*id);
		*id = OBS_INVALID_HOTKEY_ID;
	}
	f->hotkeys_registered = false;
}

// ---------------------------------------------------------------- settings

void get_defaults(obs_data_t *d)
{
	const FilterSettings s;
	obs_data_set_default_bool(d, "privacy_lock", true);
	obs_data_set_default_int(d, "coverage", static_cast<int>(s.coverage));
	obs_data_set_default_int(d, "censor_mode", static_cast<int>(s.mode));
	obs_data_set_default_int(d, "pixel_size", s.pixel_size);
	obs_data_set_default_int(d, "blur_strength", s.blur_strength);
	obs_data_set_default_double(d, "zone_x", s.zone.cx * 100.0);
	obs_data_set_default_double(d, "zone_y", s.zone.cy * 100.0);
	obs_data_set_default_double(d, "zone_w", s.zone.w * 100.0);
	obs_data_set_default_double(d, "zone_h", s.zone.h * 100.0);
	obs_data_set_default_int(d, "preview_seconds", s.preview_seconds);
}

FilterSettings read_settings(obs_data_t *d)
{
	auto fraction = [d](const char *key) { return static_cast<float>(obs_data_get_double(d, key) / 100.0); };
	FilterSettings s;
	s.privacy_lock = obs_data_get_bool(d, "privacy_lock");
	s.coverage = static_cast<Coverage>(obs_data_get_int(d, "coverage"));
	s.mode = static_cast<CensorMode>(obs_data_get_int(d, "censor_mode"));
	s.pixel_size = static_cast<int>(obs_data_get_int(d, "pixel_size"));
	s.blur_strength = static_cast<int>(obs_data_get_int(d, "blur_strength"));
	s.zone = Zone{fraction("zone_x"), fraction("zone_y"), fraction("zone_w"), fraction("zone_h")};
	s.preview_seconds = static_cast<int>(obs_data_get_int(d, "preview_seconds"));
	return sanitize(s);
}

void update(void *data, obs_data_t *d)
{
	auto *f = static_cast<Filter *>(data);
	const FilterSettings s = read_settings(d);
	std::lock_guard<std::mutex> lock(f->mutex);
	f->settings = s;
	f->privacy.set_privacy_lock(s.privacy_lock);
}

// ---------------------------------------------------------------- lifecycle

const char *get_name(void *)
{
	return obs_module_text("FilterName");
}

// Never returns null: OBS would pass the unfiltered video through.
void *create(obs_data_t *settings, obs_source_t *context)
{
	auto *f = new Filter();
	f->context = context;
	// The unlocked state never survives a restart or scene reload.
	obs_data_set_bool(settings, "privacy_lock", true);
	update(f, settings);
	try {
		f->engine = std::make_unique<CensorEngine>();
	} catch (...) {
		blog(LOG_ERROR, "[ahpf] could not create censor engine; output stays blank");
	}
	f->cpu = os_cpu_usage_info_start();
	return f;
}

void destroy(void *data)
{
	auto *f = static_cast<Filter *>(data);
	unregister_hotkeys(f);
	if (f->cpu)
		os_cpu_usage_info_destroy(f->cpu);
	delete f; // CensorEngine releases its GPU resources
}

void filter_remove(void *data, obs_source_t *)
{
	unregister_hotkeys(static_cast<Filter *>(data));
}

// ---------------------------------------------------------------- video

void video_tick(void *data, float)
{
	auto *f = static_cast<Filter *>(data);
	if (f->engine)
		f->engine->begin_tick();
	f->counted_this_tick = false;

	obs_source_t *parent = obs_filter_get_parent(f->context);
	if (parent && !f->hotkeys_registered)
		register_hotkeys(f, parent);

	obs_source_t *target = obs_filter_get_target(f->context);
	const uint32_t w = target ? obs_source_get_base_width(target) : 0;
	const uint32_t h = target ? obs_source_get_base_height(target) : 0;
	if (w != f->width || h != f->height) {
		// Camera disconnected, reconnected or changed format.
		std::lock_guard<std::mutex> lock(f->mutex);
		f->privacy.reset_tracking();
		f->width = w;
		f->height = h;
	}
}

void video_render(void *data, gs_effect_t *)
{
	auto *f = static_cast<Filter *>(data);
	obs_source_t *target = obs_filter_get_target(f->context);
	if (!target || !f->engine)
		return; // draw nothing

	const uint32_t w = obs_source_get_base_width(target);
	const uint32_t h = obs_source_get_base_height(target);
	if (w == 0 || h == 0)
		return;

	FilterSettings s;
	Decision d;
	{
		std::lock_guard<std::mutex> lock(f->mutex);
		const uint64_t now = now_ms();
		s = f->settings;
		// No tracker or avatar renderer exists yet (Phase 2/3), so no face
		// is ever reported and this resolves to Cover unless unlocked.
		d = f->privacy.decide(now, false);
		if (!f->counted_this_tick) {
			f->output_rate.tick(now);
			f->counted_this_tick = true;
		}
	}

	CensorEngine &engine = *f->engine;

	if (d.output == Output::Original) {
		obs_source_skip_video_filter(f->context);
		return;
	}

	Rect area = zone_to_rect(s.zone);
	if (d.state == PrivacyState::Emergency) {
		// Whole frame, strongest blur, regardless of the user's settings.
		s.coverage = Coverage::FullFrame;
		s.mode = CensorMode::Gaussian;
		s.blur_strength = 100;
	}
	const bool full = s.coverage == Coverage::FullFrame;
	if (full)
		area = Rect{0.0f, 0.0f, 1.0f, 1.0f};

	if (full && s.mode == CensorMode::Solid) {
		engine.draw_solid(w, h);
		return;
	}
	if (!engine.capture(f->context, w, h)) {
		engine.draw_solid(w, h);
		return;
	}
	if (s.mode == CensorMode::Solid) {
		engine.draw_original_frame(w, h);
		gs_matrix_push();
		gs_matrix_translate3f(area.x0 * w, area.y0 * h, 0.0f);
		engine.draw_solid(static_cast<uint32_t>(std::ceil((area.x1 - area.x0) * w)),
				  static_cast<uint32_t>(std::ceil((area.y1 - area.y0) * h)));
		gs_matrix_pop();
		return;
	}
	if (!engine.draw_censored(s, area, w, h))
		engine.draw_solid(w, h);
}

enum gs_color_space get_color_space(void *, size_t, const enum gs_color_space *)
{
	// HDR input is converted to SDR so it can always be censored.
	return GS_CS_SRGB;
}

// ---------------------------------------------------------------- properties

std::string status_text(Filter *f)
{
	PrivacyState state;
	bool locked;
	double fps;
	{
		std::lock_guard<std::mutex> lock(f->mutex);
		const uint64_t now = now_ms();
		Decision d = f->privacy.decide(now, false);
		state = d.state;
		locked = f->privacy.privacy_lock();
		fps = f->output_rate.rate(now);
	}
	const double cpu = f->cpu ? os_cpu_usage_info_query(f->cpu) : 0.0;
	const double ram = static_cast<double>(os_get_proc_resident_size()) / (1024.0 * 1024.0);
	const bool shader = f->engine && f->engine->shader_ready();

	char text[768];
	std::snprintf(text, sizeof(text),
		      "State: %s | Privacy lock: %s\n"
		      "Filter output: %.1f FPS\n"
		      "OBS process CPU: %.1f%% | RAM: %.0f MB\n"
		      "OBS lagged frames: %u of %u\n"
		      "Censor shader: %s\n"
		      "AI inference / model / GPU backend: not implemented yet",
		      privacy_state_name(state), locked ? "ON" : "OFF", fps, cpu, ram, obs_get_lagged_frames(),
		      obs_get_total_frames(), shader ? "loaded" : "FAILED (solid cover only)");
	return text;
}

bool on_refresh(obs_properties_t *props, obs_property_t *, void *data)
{
	obs_property_t *status = obs_properties_get(props, "status_info");
	obs_property_set_description(status, status_text(static_cast<Filter *>(data)).c_str());
	return true;
}

bool on_emergency(obs_properties_t *props, obs_property_t *p, void *data)
{
	toggle_emergency(static_cast<Filter *>(data));
	return on_refresh(props, p, data);
}

bool on_preview(obs_properties_t *props, obs_property_t *p, void *data)
{
	start_preview(static_cast<Filter *>(data));
	return on_refresh(props, p, data);
}

bool on_original(obs_properties_t *props, obs_property_t *p, void *data)
{
	toggle_original(static_cast<Filter *>(data));
	return on_refresh(props, p, data);
}

bool on_settings_changed(void *, obs_properties_t *props, obs_property_t *, obs_data_t *d)
{
	const bool locked = obs_data_get_bool(d, "privacy_lock");
	obs_property_set_enabled(obs_properties_get(props, "btn_preview"), !locked);
	obs_property_set_enabled(obs_properties_get(props, "btn_original"), !locked);

	const auto mode = static_cast<CensorMode>(obs_data_get_int(d, "censor_mode"));
	obs_property_set_visible(obs_properties_get(props, "pixel_size"), mode == CensorMode::Pixelate);
	obs_property_set_visible(obs_properties_get(props, "blur_strength"), mode == CensorMode::Gaussian);

	const bool zone = static_cast<Coverage>(obs_data_get_int(d, "coverage")) == Coverage::Zone;
	for (const char *key : {"zone_x", "zone_y", "zone_w", "zone_h", "zone_warning"})
		obs_property_set_visible(obs_properties_get(props, key), zone);
	return true;
}

obs_properties_t *get_properties(void *data)
{
	auto *f = static_cast<Filter *>(data);
	obs_properties_t *props = obs_properties_create();
	if (!f)
		return props;

	obs_properties_add_text(props, "phase_info", obs_module_text("PhaseInfo"), OBS_TEXT_INFO);

	obs_property_t *lock = obs_properties_add_bool(props, "privacy_lock", obs_module_text("PrivacyLock"));
	obs_property_t *coverage = obs_properties_add_list(props, "coverage", obs_module_text("Coverage"),
							   OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(coverage, obs_module_text("Coverage.Full"), static_cast<int>(Coverage::FullFrame));
	obs_property_list_add_int(coverage, obs_module_text("Coverage.Zone"), static_cast<int>(Coverage::Zone));
	obs_properties_add_text(props, "zone_warning", obs_module_text("ZoneWarning"), OBS_TEXT_INFO);

	obs_property_t *mode = obs_properties_add_list(props, "censor_mode", obs_module_text("Mode"),
						       OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(mode, obs_module_text("Mode.Solid"), static_cast<int>(CensorMode::Solid));
	obs_property_list_add_int(mode, obs_module_text("Mode.Pixelate"), static_cast<int>(CensorMode::Pixelate));
	obs_property_list_add_int(mode, obs_module_text("Mode.Gaussian"), static_cast<int>(CensorMode::Gaussian));
	obs_properties_add_int_slider(props, "pixel_size", obs_module_text("PixelSize"), 24, 200, 1);
	obs_properties_add_int_slider(props, "blur_strength", obs_module_text("BlurStrength"), 0, 100, 1);

	obs_properties_add_float_slider(props, "zone_x", obs_module_text("ZoneX"), 0.0, 100.0, 0.5);
	obs_properties_add_float_slider(props, "zone_y", obs_module_text("ZoneY"), 0.0, 100.0, 0.5);
	obs_properties_add_float_slider(props, "zone_w", obs_module_text("ZoneW"), 25.0, 100.0, 0.5);
	obs_properties_add_float_slider(props, "zone_h", obs_module_text("ZoneH"), 30.0, 100.0, 0.5);

	obs_properties_add_button2(props, "btn_emergency", obs_module_text("Btn.Emergency"), on_emergency, f);
	obs_properties_add_int_slider(props, "preview_seconds", obs_module_text("PreviewSeconds"), 1, 15, 1);
	obs_properties_add_button2(props, "btn_preview", obs_module_text("Btn.Preview"), on_preview, f);
	obs_properties_add_button2(props, "btn_original", obs_module_text("Btn.Original"), on_original, f);

	obs_properties_add_text(props, "status_info", status_text(f).c_str(), OBS_TEXT_INFO);
	obs_properties_add_button2(props, "btn_refresh", obs_module_text("Btn.Refresh"), on_refresh, f);

	for (obs_property_t *p : {lock, coverage, mode})
		obs_property_set_modified_callback2(p, on_settings_changed, f);
	return props;
}

} // namespace

void register_anime_filter()
{
	static obs_source_info info = {};
	info.id = kFilterId;
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = get_name;
	info.create = create;
	info.destroy = destroy;
	info.update = update;
	info.get_defaults = get_defaults;
	info.get_properties = get_properties;
	info.video_tick = video_tick;
	info.video_render = video_render;
	info.video_get_color_space = get_color_space;
	info.filter_remove = filter_remove;
	obs_register_source(&info);
}

} // namespace ahpf
