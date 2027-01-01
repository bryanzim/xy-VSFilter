/*
 *	Copyright (C) 2003-2006 Gabest
 *	http://www.gabest.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with GNU Make; see the file COPYING.  If not, write to
 *  the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.
 *  http://www.gnu.org/copyleft/gpl.html
 *
 */

#pragma once

#include "File.h"
#include "Subtitle.h"

namespace ssf
{
    class SubtitleFile : public File
    {
        static LPCWSTR s_predef;

    public:
        struct SegmentItem
        {
            Definition* pDef;
            float start, stop;
        };

        class Segment : public CAtlList<SegmentItem>
        {
        public:
            float m_start, m_stop;
            explicit Segment() {}
            Segment(const float start, const float stop, const SegmentItem* const si = nullptr);
            Segment(const Segment& s);
            void operator=(const Segment& s);
        };

        class SegmentList : public CAtlList<Segment>
        {
            CAtlArray<Segment*> m_index;
            std::size_t Index(const bool fForce = false);

        public:
            void RemoveAll();
            void Insert(float start, float stop, Definition* const pDef);
            void Lookup(const float at, CAtlList<SegmentItem>& sis);
            bool Lookup(const float at, std::size_t& k);
            [[nodiscard]] const Segment* GetSegment(const std::size_t k);
        };

        SegmentList m_segments;

    public:
        explicit SubtitleFile();
        virtual ~SubtitleFile();

        void Parse(InputStream& s);
        void Append(InputStream& s, const float start, const float stop, const bool fSetTime = false);
        bool Lookup(const float at, CAutoPtrList<Subtitle>& subs);
    };
}