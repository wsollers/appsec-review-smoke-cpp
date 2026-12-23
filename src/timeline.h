#pragma once

#include <string>

bool locate_cue(const char *spec, std::string *out);
bool snap_mark(const char *spec, std::string *out);
bool run_track_script(const char *script, std::string *out);
