/*
 * VFR translation functions for OverLua
 *

    Copyright 2007  Niels Martin Hansen

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.

    Contact:
    E-mail: <jiifurusu@gmail.com>
    IRC: jfs in #aegisub on irc.rizon.net

 */
#include "StdAfx.h"
#include "vfr.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <vector>


// Work with seconds per frame (spf) here instead of fps since that's more natural for the translation we're doing


class TimecodesV1 : public VFRTranslator
{
private:
    // Used when sections run out
    double default_spf;
    double first_non_section_timestamp;
    int first_non_section_frame;

    // Also generate sections for unspecified ones
    // (use the default framerate then)
    struct FrameRateSection
    {
        double start_time;
        double spf;
        int start_frame;
        int end_frame;
    };
    std::vector<FrameRateSection> sections;

public:
    virtual double TimeStampFromFrameNumber(const int n)
    {
        // Find correct section
        for (std::size_t i{ 0U }; i < sections.size(); ++i)
        {
            const FrameRateSection& sect{ sections[i] };
            if ((n >= sect.start_frame) && (n <= sect.end_frame))
            {
                return sect.start_time + (n - sect.start_frame) * sect.spf;
            }
        }
        // Not in a section
        if (n < 0)
        {
            return 0.0;
        }
        return first_non_section_timestamp + (n - first_non_section_frame) * default_spf;
    }

    explicit TimecodesV1(FILE* const vfrfile)
    {
        std::array<char, 100U> buf{};

        default_spf = -1;
        double cur_time{ 0.0 };

        FrameRateSection temp_section;
        temp_section.start_time = 0.0;
        temp_section.spf = -1;
        temp_section.start_frame = 0;
        temp_section.end_frame = 0;

        while (std::fgets(buf.data(), 100, vfrfile))
        {
            // Comment?
            if (buf[0U] == '#')
            {
                continue;
            }

            if ((_strnicmp(buf.data(), "Assume ", 7) == 0) && (default_spf < 0))
            {
                char* const num{ buf.data() + 7 };
                default_spf = std::atof(num);
                if (default_spf > 0)
                {
                    default_spf = 1 / default_spf;
                }
                else
                {
                    default_spf = -1;
                }
                temp_section.spf = default_spf;
                continue;
            }

            int start_frame, end_frame;
            float fps;
            if (sscanf_s(buf.data(), "%d,%d,%f", &start_frame, &end_frame, &fps) == 3)
            {
                // Finish the current temp section
                temp_section.end_frame = start_frame - 1;
                if (temp_section.end_frame >= temp_section.start_frame)
                {
                    cur_time += (temp_section.end_frame - temp_section.start_frame + 1) * temp_section.spf;
                    sections.push_back(temp_section);
                }
                // Insert the section corresponding to this line
                temp_section.spf = 1 / fps;
                temp_section.start_frame = start_frame;
                temp_section.end_frame = end_frame;
                temp_section.start_time = cur_time;
                cur_time += (end_frame - start_frame + 1) / fps;
                sections.push_back(temp_section);
                // Begin new temp section
                temp_section.spf = default_spf;
                temp_section.start_frame = end_frame + 1;
                temp_section.end_frame = end_frame; // yes, negative duration
                temp_section.start_time = cur_time;
            }
        }

        first_non_section_timestamp = cur_time;
        first_non_section_frame = temp_section.start_frame;
    }
};


class TimecodesV2 : public VFRTranslator
{
private:
    // Main data
    std::vector<double> timestamps;
    // For when data are exhausted (well, they shouldn't, then the vfr file is bad)
    int last_known_frame;
    double last_known_timestamp;
    double assumed_spf;

public:
    virtual double TimeStampFromFrameNumber(const int n)
    {
        if ((n < static_cast<int>(timestamps.size())) && (n >= 0))
        {
            return timestamps[n];
        }
        if (n < 0)
        {
            return 0.0;
        }
        return last_known_timestamp + (n - last_known_frame) * assumed_spf;
    }

    explicit TimecodesV2(FILE* const vfrfile)
    {
        std::array<char, 50U> buf{};

        timestamps.reserve(8192); // should be enough for most cases

        while (std::fgets(buf.data(), 50, vfrfile))
        {
            // Comment?
            if (buf[0U] == '#')
            {
                continue;
            }
            // Otherwise assume it's a good timestamp
            timestamps.push_back(std::atof(buf.data()) / 1000);
        }

        last_known_frame = static_cast<int>(timestamps.size()) - 1;
        last_known_timestamp = timestamps[last_known_frame];
        assumed_spf = last_known_timestamp - timestamps[last_known_frame - 1];
    }
};


[[nodiscard]] VFRTranslator* GetVFRTranslator(const char* const vfrfile)
{
    std::array<char, 32U> buf{};
    buf[19U] = 0; // In "# timecode format v1" the version number is character index 19
    FILE* f{ nullptr };
    [[maybe_unused]] const int rv{ fopen_s(&f, vfrfile, "r") };
    ASSERT(((rv == 0) && f));
    VFRTranslator* res{ 0 };
    if (std::fgets(buf.data(), 32, f) && (buf[0U] == '#'))
    {
        // So do some really shoddy parsing here, assume the file is good
        if (buf[19U] == '1')
        {
            res = new TimecodesV1(f);
        }
        else if (buf[19U] == '2')
        {
            res = new TimecodesV2(f);
        }
    }
    std::fclose(f);
    return res;
}
