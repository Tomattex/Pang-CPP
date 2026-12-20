#pragma once
// Countries' flags and names, by two-letter code (ISO 3166), for the port's
// online screens and the launcher: famfamfam's flag icons (public domain) and
// i18n-iso-countries' names (MIT), put together by tools/make_flags.py.
#include <string>

namespace fx {
class Map;
}

namespace fx::flags {

// The flag of `code` at its own size (16x11, a few narrower), null if there is
// none. It stays loaded for good (whatever the graphics do).
Map* get(const std::string& code);

// The country's name in the game's language `lng` (its lng file name:
// "espanol", "english"...; English for any other), "" for an unknown code.
std::string name(const std::string& code, const std::string& lng);

}  // namespace fx::flags
