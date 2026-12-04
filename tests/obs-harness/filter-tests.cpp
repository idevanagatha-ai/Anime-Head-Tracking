// Runs the real filter callbacks against fake-obs and checks the privacy paths.
#include <cstdio>

#include <obs-module.h>

extern "C" bool obs_module_load(void);
#include "fake-obs.hpp"

static int failures = 0, checks = 0;
#define CHECK(c)                                                        \
	do {                                                            \
		++checks;                                               \
		if (!(c)) {                                             \
			++failures;                                     \
			std::printf("FAIL line %d: %s\n", __LINE__, #c); \
		}                                                       \
	} while (0)

static void *filter;

static void frame()
{
	fake.now_ms += 33;
	fake.clear_draws();
	fake.info.video_tick(filter, 0.033f);
	fake.info.video_render(filter, nullptr);
	CHECK(fake.target_depth == 0 && fake.blend_depth == 0 && fake.matrix_depth == 0);
	CHECK(fake.raw_to_output == 0);
}

static bool revealed() { return fake.skip > 0; }
static bool full_solid() { return fake.solid == 1 && fake.last_w == fake.width && fake.last_h == fake.height && !revealed(); }

// Change one setting the way the OBS UI does: store it, then call update().
static void set(const char *key, double v)
{
	fake_set(key, v);
	fake.info.update(filter, fake_settings());
}

static void press(const char *hotkey)
{
	const FakeHotkey &h = fake.hotkeys.at(hotkey);
	h.func(h.data, h.id, nullptr, true);
}

static void click(const char *button)
{
	const FakeButton &b = fake.buttons.at(button);
	b.cb(nullptr, nullptr, b.data);
}

int main()
{
	CHECK(obs_module_load());
	fake.info.get_defaults(fake_settings());
	fake_set("privacy_lock", 0); // a previously saved unlocked state
	filter = fake.info.create(fake_settings(), fake_filter_source());
	CHECK(filter != nullptr);
	CHECK(obs_data_get_bool(fake_settings(), "privacy_lock")); // forced back on
	fake.info.get_properties(filter);

	frame(); // default: whole frame solid, no capture needed
	CHECK(full_solid() && fake.captures == 0);
	CHECK(fake.hotkeys.size() == 3);

	click("btn_original"); // locked: refused
	frame();
	CHECK(!revealed());
	press("ahpf.preview");
	frame();
	CHECK(!revealed());

	set("censor_mode", 1);
	frame();
	CHECK(!revealed() && fake.composite == 1 && fake.last_composite == "CompositePoint" && fake.captures == 1);
	set("censor_mode", 2);
	frame();
	CHECK(!revealed() && fake.composite == 1 && fake.last_composite == "CompositeLinear");

	fake.fail_texrender = true; // GPU failure -> solid cover
	frame();
	CHECK(full_solid() && fake.composite == 0);
	fake.fail_texrender = false;

	set("coverage", 1);
	set("censor_mode", 0);
	frame(); // frame + solid zone smaller than the frame
	CHECK(!revealed() && fake.plain_frame == 1 && fake.solid == 1 && fake.last_w < fake.width);
	fake.fail_texrender = true;
	frame();
	CHECK(full_solid() && fake.plain_frame == 0);
	fake.fail_texrender = false;

	press("ahpf.emergency"); // whole frame, even with a zone configured
	frame();
	CHECK(!revealed() && fake.composite == 1 && fake.plain_frame == 0 && fake.last_composite == "CompositeLinear");
	press("ahpf.emergency");

	set("privacy_lock", 0);
	frame();
	CHECK(!revealed()); // unlocking alone reveals nothing
	click("btn_preview");
	frame();
	CHECK(revealed());
	fake.now_ms += 20000;
	frame();
	CHECK(!revealed()); // preview expired

	click("btn_original");
	frame();
	CHECK(revealed());
	press("ahpf.emergency");
	frame();
	CHECK(!revealed()); // emergency beats show original
	press("ahpf.emergency");
	click("btn_original");
	frame();
	CHECK(revealed());
	press("ahpf.relock");
	frame();
	CHECK(!revealed() && obs_data_get_bool(fake_settings(), "privacy_lock"));

	fake.width = fake.height = 0; // camera disconnected
	frame();
	CHECK(!revealed() && fake.solid == 0 && fake.composite == 0);
	fake.width = 720, fake.height = 1280; // reconnects, vertical
	set("coverage", 0);
	frame();
	CHECK(full_solid());

	click("btn_refresh");
	CHECK(fake.status.find("Privacy lock: ON") != std::string::npos);

	fake.info.filter_remove(filter, nullptr);
	CHECK(fake.hotkeys.empty());
	fake.info.destroy(filter);

	// Shader file missing: every mode must still cover.
	fake.shader_ok = false;
	filter = fake.info.create(fake_settings(), fake_filter_source());
	for (int mode = 0; mode < 3; ++mode) {
		set("censor_mode", mode);
		frame();
		CHECK(full_solid());
	}
	fake.info.destroy(filter);

	std::printf("%d checks, %d failures\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
