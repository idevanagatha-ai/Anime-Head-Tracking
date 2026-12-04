// A minimal stand-in for libobs so the real filter code can run in a test.
// It records WHAT the filter asked OBS to draw. It does not execute shaders,
// so it cannot show that the pixels look right: that needs real OBS.
#include <obs-module.h>
#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/platform.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "fake-obs.hpp"

FakeObs fake;

struct obs_data {
	std::map<std::string, double> values, defaults;
};
struct obs_source {
	int dummy;
};
struct gs_texture {
	int dummy;
};
struct gs_texture_render {
	gs_texture tex;
	bool rendered = false;
};
struct gs_effect {
	std::string looping;
};
struct obs_properties {
	int dummy;
};
struct obs_property {
	int dummy;
};

static obs_source filter_source, parent_source;
static gs_effect solid_effect, default_effect, censor_effect;
static obs_data filter_data;
static obs_properties dummy_props;
static obs_property dummy_prop;

obs_data_t *fake_settings() { return &filter_data; }
void fake_set(const char *key, double value) { filter_data.values[key] = value; }
obs_source_t *fake_filter_source() { return &filter_source; }
static double get(obs_data_t *d, const char *k)
{
	auto it = d->values.find(k);
	return it != d->values.end() ? it->second : d->defaults[k];
}

extern "C" {
void blog(int, const char *, ...) {}
void bfree(void *p) { free(p); }
void obs_register_source_s(const struct obs_source_info *info, size_t) { fake.info = *info; }

bool obs_data_get_bool(obs_data_t *d, const char *k) { return get(d, k) != 0; }
long long obs_data_get_int(obs_data_t *d, const char *k) { return static_cast<long long>(get(d, k)); }
double obs_data_get_double(obs_data_t *d, const char *k) { return get(d, k); }
void obs_data_set_bool(obs_data_t *d, const char *k, bool v) { d->values[k] = v; }
void obs_data_set_default_bool(obs_data_t *d, const char *k, bool v) { d->defaults[k] = v; }
void obs_data_set_default_int(obs_data_t *d, const char *k, long long v) { d->defaults[k] = static_cast<double>(v); }
void obs_data_set_default_double(obs_data_t *d, const char *k, double v) { d->defaults[k] = v; }
void obs_data_release(obs_data_t *) {}

obs_source_t *obs_filter_get_target(const obs_source_t *) { return fake.attached ? &parent_source : nullptr; }
obs_source_t *obs_filter_get_parent(const obs_source_t *) { return fake.attached ? &parent_source : nullptr; }
uint32_t obs_source_get_base_width(obs_source_t *) { return fake.width; }
uint32_t obs_source_get_base_height(obs_source_t *) { return fake.height; }
uint32_t obs_source_get_output_flags(const obs_source_t *) { return OBS_SOURCE_ASYNC | OBS_SOURCE_VIDEO; }
void obs_source_skip_video_filter(obs_source_t *) { ++fake.skip; }
void obs_source_video_render(obs_source_t *)
{
	if (fake.target_depth == 0)
		++fake.raw_to_output; // unfiltered input drawn straight to output
	else
		++fake.captures;
}
void obs_source_default_render(obs_source_t *s) { obs_source_video_render(s); }
obs_data_t *obs_source_get_settings(const obs_source_t *) { return &filter_data; }
void obs_source_update_properties(obs_source_t *) {}

char *obs_find_module_file(obs_module_t *, const char *) { return fake.shader_ok ? strdup("censor.effect") : nullptr; }
void obs_enter_graphics(void) {}
void obs_leave_graphics(void) {}
gs_effect_t *obs_get_base_effect(enum obs_base_effect e)
{
	return e == OBS_EFFECT_SOLID ? &solid_effect : &default_effect;
}
gs_effect_t *gs_effect_create_from_file(const char *, char **) { return &censor_effect; }
void gs_effect_destroy(gs_effect_t *) {}
gs_eparam_t *gs_effect_get_param_by_name(const gs_effect_t *, const char *) { return nullptr; }
void gs_effect_set_texture(gs_eparam_t *, gs_texture_t *) {}
void gs_effect_set_vec2(gs_eparam_t *, const struct vec2 *) {}
void gs_effect_set_vec4(gs_eparam_t *, const struct vec4 *) {}
bool gs_effect_loop(gs_effect_t *e, const char *name)
{
	if (!e->looping.empty()) {
		e->looping.clear();
		return false;
	}
	e->looping = name;
	if (fake.target_depth == 0) {
		if (e == &solid_effect)
			++fake.solid;
		else if (e == &censor_effect)
			fake.last_composite = name, ++fake.composite;
		else
			++fake.plain_frame;
	}
	return true;
}
void gs_draw_sprite(gs_texture_t *, uint32_t, uint32_t w, uint32_t h)
{
	if (fake.target_depth == 0)
		fake.last_w = w, fake.last_h = h;
}
gs_texrender_t *gs_texrender_create(enum gs_color_format, enum gs_zstencil_format) { return new gs_texture_render(); }
void gs_texrender_destroy(gs_texrender_t *t) { delete t; }
void gs_texrender_reset(gs_texrender_t *t) { t->rendered = false; }
bool gs_texrender_begin(gs_texrender_t *, uint32_t w, uint32_t h)
{
	if (fake.fail_texrender || !w || !h)
		return false;
	++fake.target_depth;
	return true;
}
void gs_texrender_end(gs_texrender_t *t)
{
	--fake.target_depth;
	t->rendered = true;
}
gs_texture_t *gs_texrender_get_texture(const gs_texrender_t *t)
{
	return t && t->rendered ? const_cast<gs_texture_t *>(&t->tex) : nullptr;
}
void gs_clear(uint32_t, const struct vec4 *, float, uint8_t) {}
void gs_ortho(float, float, float, float, float, float) {}
void gs_blend_state_push(void) { ++fake.blend_depth; }
void gs_blend_state_pop(void) { --fake.blend_depth; }
void gs_blend_function(enum gs_blend_type, enum gs_blend_type) {}
void gs_blend_function_separate(enum gs_blend_type, enum gs_blend_type, enum gs_blend_type, enum gs_blend_type) {}
void gs_enable_blending(bool) {}
void gs_enable_framebuffer_srgb(bool v) { fake.srgb = v; }
bool gs_framebuffer_srgb_enabled(void) { return fake.srgb; }
void gs_matrix_push(void) { ++fake.matrix_depth; }
void gs_matrix_pop(void) { --fake.matrix_depth; }
void gs_matrix_translate3f(float, float, float) {}

uint32_t obs_get_lagged_frames(void) { return 0; }
uint32_t obs_get_total_frames(void) { return 100; }
uint64_t os_gettime_ns(void) { return fake.now_ms * 1000000ULL; }
os_cpu_usage_info_t *os_cpu_usage_info_start(void) { return nullptr; }
double os_cpu_usage_info_query(os_cpu_usage_info_t *) { return 0; }
void os_cpu_usage_info_destroy(os_cpu_usage_info_t *) {}
uint64_t os_get_proc_resident_size(void) { return 0; }

obs_hotkey_id obs_hotkey_register_source(obs_source_t *, const char *name, const char *, obs_hotkey_func func, void *data)
{
	const obs_hotkey_id id = fake.next_hotkey++;
	fake.hotkeys[name] = {id, func, data};
	return id;
}
void obs_hotkey_unregister(obs_hotkey_id id)
{
	for (auto it = fake.hotkeys.begin(); it != fake.hotkeys.end(); ++it)
		if (it->second.id == id) {
			fake.hotkeys.erase(it);
			return;
		}
}

obs_properties_t *obs_properties_create(void) { return &dummy_props; }
obs_property_t *obs_properties_add_bool(obs_properties_t *, const char *, const char *) { return &dummy_prop; }
obs_property_t *obs_properties_add_button2(obs_properties_t *, const char *name, const char *, obs_property_clicked_t cb, void *priv)
{
	fake.buttons[name] = {cb, priv};
	return &dummy_prop;
}
obs_property_t *obs_properties_add_float_slider(obs_properties_t *, const char *, const char *, double, double, double) { return &dummy_prop; }
obs_property_t *obs_properties_add_int_slider(obs_properties_t *, const char *, const char *, int, int, int) { return &dummy_prop; }
obs_property_t *obs_properties_add_list(obs_properties_t *, const char *, const char *, enum obs_combo_type, enum obs_combo_format) { return &dummy_prop; }
obs_property_t *obs_properties_add_text(obs_properties_t *, const char *, const char *, enum obs_text_type) { return &dummy_prop; }
obs_property_t *obs_properties_get(obs_properties_t *, const char *) { return &dummy_prop; }
size_t obs_property_list_add_int(obs_property_t *, const char *, long long) { return 0; }
void obs_property_set_description(obs_property_t *, const char *d) { fake.status = d; }
void obs_property_set_enabled(obs_property_t *, bool) {}
void obs_property_set_visible(obs_property_t *, bool) {}
void obs_property_set_modified_callback2(obs_property_t *, obs_property_modified2_t, void *) {}

lookup_t *obs_module_load_locale(obs_module_t *, const char *, const char *) { return nullptr; }
void text_lookup_destroy(lookup_t *) {}
bool text_lookup_getstr(lookup_t *, const char *, const char **) { return false; }
}
