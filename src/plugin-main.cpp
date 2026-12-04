#include <obs-module.h>

#include "ahpf/anime-filter.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("anime-head-privacy-filter", "en-US")

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Anime Head Privacy Filter (Phase 1: privacy cover foundation)";
}

bool obs_module_load(void)
{
	ahpf::register_anime_filter();
	blog(LOG_INFO, "[ahpf] loaded version %s", AHPF_VERSION);
	return true;
}

void obs_module_unload(void)
{
	blog(LOG_INFO, "[ahpf] unloaded");
}
