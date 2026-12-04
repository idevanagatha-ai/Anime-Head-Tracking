// Unit tests for the OBS-independent logic. No framework required.
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <thread>

#include "ahpf/censor-math.hpp"
#include "ahpf/inference-worker.hpp"
#include "ahpf/performance-manager.hpp"
#include "ahpf/privacy-manager.hpp"
#include "ahpf/settings.hpp"

using namespace ahpf;

static int failures = 0;
static int checks = 0;
#define CHECK(c)                                                        \
	do {                                                            \
		++checks;                                               \
		if (!(c)) {                                             \
			++failures;                                     \
			std::printf("FAIL line %d: %s\n", __LINE__, #c); \
		}                                                       \
	} while (0)

static void privacy_tests()
{
	PrivacyManager p;
	CHECK(p.privacy_lock());
	CHECK(p.decide(0, true).output == Output::Cover);
	CHECK(p.decide(0, true).state == PrivacyState::Starting);
	CHECK(!p.request_preview(0, 5000));
	CHECK(!p.set_show_original(true));
	CHECK(p.decide(10, true).output == Output::Cover);

	p.on_face(1000);
	CHECK(p.decide(1100, true).output == Output::Avatar);
	CHECK(p.decide(1100, false).output == Output::Cover); // no renderer
	CHECK(p.decide(1400, true).state == PrivacyState::Holding);
	CHECK(p.decide(1601, true).output == Output::Cover);
	CHECK(p.decide(1601, true).state == PrivacyState::Lost);
	CHECK(p.decide(500, true).output == Output::Cover); // clock went backwards
	p.on_face(2000);
	p.reset_tracking();
	CHECK(p.decide(2001, true).output == Output::Cover);

	p.set_privacy_lock(false);
	CHECK(p.decide(3000, true).output == Output::Cover); // unlock alone reveals nothing
	CHECK(p.request_preview(3000, 5000));
	CHECK(p.decide(7999, true).output == Output::Original);
	CHECK(p.decide(8000, true).output == Output::Cover);

	CHECK(p.set_show_original(true));
	CHECK(p.decide(9000, true).output == Output::Original);
	p.set_privacy_lock(true);
	CHECK(p.decide(9001, true).output == Output::Cover);
	p.set_privacy_lock(false);
	CHECK(p.decide(9002, true).output == Output::Cover); // does not resume

	CHECK(p.set_show_original(true));
	p.set_emergency(true);
	CHECK(p.decide(9100, true).state == PrivacyState::Emergency);
	CHECK(p.decide(9100, true).output == Output::Cover);
	CHECK(!p.set_show_original(true));
	CHECK(!p.request_preview(9100, 1000));
	p.set_emergency(false);
	CHECK(p.decide(9200, true).output == Output::Cover);
}

static void settings_tests()
{
	FilterSettings s;
	s.coverage = static_cast<Coverage>(99);
	s.mode = static_cast<CensorMode>(-1);
	s.pixel_size = 1;
	s.zone.w = 0.0f;
	s.zone.cx = std::numeric_limits<float>::quiet_NaN();
	const FilterSettings c = sanitize(s);
	CHECK(c.coverage == Coverage::FullFrame);
	CHECK(c.mode == CensorMode::Solid);
	CHECK(c.pixel_size == 24);
	CHECK(c.zone.w == 0.25f);
	CHECK(c.zone.cx == 0.5f);

	const Rect r = zone_to_rect(Zone{0.0f, 1.0f, 0.6f, 0.6f});
	CHECK(r.x0 == 0.0f && r.y1 == 1.0f && r.x1 > 0.29f && r.y0 < 0.71f);

	// Privacy floor: never more than 12 blocks / 24 texels across the area.
	const Size frame{1920, 1080};
	const Rect full{0, 0, 1, 1};
	FilterSettings weak;
	weak.pixel_size = 24;
	weak.blur_strength = 0;
	CHECK(pixelate_size(weak, frame, full).w <= 12);
	CHECK(blur_size(weak, frame, full).w <= 24);
	weak.blur_strength = 100;
	CHECK(blur_size(weak, frame, full).w <= 8);
	const Size tiny = blur_size(weak, Size{2, 2}, full);
	CHECK(tiny.w >= 1 && tiny.h >= 1);
}

static void scheduler_tests()
{
	FrameScheduler s(PerformancePreset::Balanced);
	int submitted = 0;
	for (uint64_t t = 0; t < 10000; t += 16)
		submitted += s.should_submit(t, false) ? 1 : 0;
	CHECK(submitted >= 100 && submitted <= 135); // ~12 per second at 60 Hz ticks
	CHECK(!s.should_submit(20000, true));
	CHECK(s.skipped() == 1);

	for (int i = 0; i < 100; ++i)
		s.report_latency(500.0);
	CHECK(s.current_fps() == FrameScheduler::kMinFps);
	for (int i = 0; i < 2000; ++i)
		s.report_latency(5.0);
	CHECK(s.current_fps() == preset_target_fps(PerformancePreset::Balanced));

	RateMeter m;
	for (uint64_t t = 0; t <= 3000; t += 100)
		m.tick(t);
	CHECK(std::fabs(m.rate(3000) - 10.0) < 0.2);
	CHECK(m.rate(10000) == 0.0);
}

static void worker_tests()
{
	using namespace std::chrono_literals;
	std::atomic<bool> release{false};
	InferenceWorker<int, int> w([&](const int &v) {
		while (!release)
			std::this_thread::sleep_for(1ms);
		if (v < 0)
			throw std::runtime_error("boom");
		return v * 2;
	});
	CHECK(w.submit(21));
	CHECK(!w.submit(1)); // busy -> skipped
	release = true;
	for (int i = 0; i < 2000 && w.busy(); ++i)
		std::this_thread::sleep_for(1ms);
	const auto r = w.take_result();
	CHECK(r && *r == 42);
	CHECK(!w.take_result());
	CHECK(w.submit(-1));
	for (int i = 0; i < 2000 && w.busy(); ++i)
		std::this_thread::sleep_for(1ms);
	CHECK(!w.take_result());
	CHECK(w.failures() == 1);
	w.stop();
	CHECK(!w.submit(1));
}

int main()
{
	privacy_tests();
	settings_tests();
	scheduler_tests();
	worker_tests();
	std::printf("%d checks, %d failures\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
