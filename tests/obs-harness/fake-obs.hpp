#pragma once
#include <obs-module.h>
#include <map>
#include <string>

struct FakeHotkey {
	obs_hotkey_id id;
	obs_hotkey_func func;
	void *data;
};
struct FakeButton {
	obs_property_clicked_t cb;
	void *data;
};

struct FakeObs {
	obs_source_info info{};
	// scene
	bool attached = true, shader_ok = true, fail_texrender = false, srgb = false;
	uint32_t width = 1280, height = 720;
	uint64_t now_ms = 1000;
	// recorded calls
	int skip = 0, raw_to_output = 0, captures = 0, solid = 0, composite = 0, plain_frame = 0;
	int target_depth = 0, blend_depth = 0, matrix_depth = 0;
	uint32_t last_w = 0, last_h = 0;
	std::string last_composite, status;
	obs_hotkey_id next_hotkey = 1;
	std::map<std::string, FakeHotkey> hotkeys;
	std::map<std::string, FakeButton> buttons;
	void clear_draws() { skip = raw_to_output = captures = solid = composite = plain_frame = 0; }
};

extern FakeObs fake;
obs_data_t *fake_settings();
void fake_set(const char *key, double value);
obs_source_t *fake_filter_source();
