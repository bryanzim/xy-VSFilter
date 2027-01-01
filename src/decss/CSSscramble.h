#pragma once

#include <array>

extern void CSSdisckey(unsigned char* const dkey, const unsigned char* const pkey);
extern void CSStitlekey(unsigned char* const tkey, const unsigned char* const dkey);
extern void CSSdescramble(unsigned char* sector, const unsigned char* const tkey);

extern const std::array<std::array<unsigned char, 6U>, 31U> g_PlayerKeys;
extern const int g_nPlayerKeys;