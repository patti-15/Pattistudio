/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The Patti'studio MLT module (libmltpattistudio): Gaming Toolkit filters
 * the Light Sweep cut transition, a fast Glow, Blade Slash, Shadow Fog and the
 * atmosphere filters (Fog Drift, Particles, Color Light, Side Fade, Rune Circle).
 */
extern "C" {
#include <framework/mlt.h>
}

#include <limits.h>
#include <string.h>

extern "C" {
mlt_filter filter_pattistudio_path_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_callout_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_card_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_sweep_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_glow_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_slash_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_fog_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_fogdrift_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_particles_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_colorlight_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_sidefade_init(mlt_profile, mlt_service_type, const char *, char *);
mlt_filter filter_pattistudio_runecircle_init(mlt_profile, mlt_service_type, const char *, char *);
}

static mlt_properties metadata(mlt_service_type, const char *id, void *)
{
    char file[PATH_MAX];
    snprintf(file, PATH_MAX, "%s/pattistudio/filter_%s.yml", mlt_environment("MLT_DATA"), id);
    return mlt_properties_parse_yaml(file);
}

extern "C" MLT_REPOSITORY
{
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_path", filter_pattistudio_path_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_path", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_callout", filter_pattistudio_callout_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_callout", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_card", filter_pattistudio_card_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_card", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_sweep", filter_pattistudio_sweep_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_sweep", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_glow", filter_pattistudio_glow_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_glow", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_slash", filter_pattistudio_slash_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_slash", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_fog", filter_pattistudio_fog_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_fog", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_fogdrift", filter_pattistudio_fogdrift_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_fogdrift", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_particles", filter_pattistudio_particles_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_particles", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_colorlight", filter_pattistudio_colorlight_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_colorlight", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_sidefade", filter_pattistudio_sidefade_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_sidefade", metadata, nullptr);
    MLT_REGISTER(mlt_service_filter_type, "pattistudio_runecircle", filter_pattistudio_runecircle_init);
    MLT_REGISTER_METADATA(mlt_service_filter_type, "pattistudio_runecircle", metadata, nullptr);
}
