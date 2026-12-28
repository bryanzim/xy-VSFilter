/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2014 see Authors.txt
 *
 * This file is part of MPC-HC.
 *
 * MPC-HC is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-HC is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include <atlcoll.h>
#include <array>

struct COutline
{
    CAtlArray<CPoint> pa;
    CAtlArray<int> da;
    void RemoveAll()
    {
        pa.RemoveAll();
        da.RemoveAll();
    }
    void Add(const CPoint p, const int d)
    {
        pa.Add(p);
        da.Add(d);
    }
};

class CVobSubImage
{
    friend class CVobSubFile;

private:
    CSize org;
    RGBQUAD* lpTemp1;
    RGBQUAD* lpTemp2;

    std::array<std::size_t, 2U> nOffset{};
    bool fCustomPal;
    int tridx;
    RGBQUAD *orgpal /*[16]*/, *cuspal /*[4]*/;

    bool Alloc(const int w, const int h);
    void Free();

    void DrawPixels(CPoint p, int length, const std::size_t colorId);
    void TrimSubImage();

public:
    std::size_t iLang, iIdx;
    bool fForced, fAnimated;
    int tCurrent;
    int displayOffset{ 0 }; // ms from SPU packet time to first display command
    int stopOffset{ -1 };   // ms from packet time, or -1 when no stop was signalled
    CRect rect;
    struct SubPal
    {
        BYTE pal : 4, tr : 4;
    };
    std::array<SubPal, 4U> pal{};
    RGBQUAD* lpPixels;

    explicit CVobSubImage();
    CVobSubImage(const CVobSubImage&) = delete;
    CVobSubImage& operator=(const CVobSubImage&) = delete;
    virtual ~CVobSubImage();

    void Invalidate()
    {
        iLang = iIdx = static_cast<std::size_t>(-1);
    }

    [[nodiscard]] bool GetPacketInfo(const BYTE* const lpData, const std::size_t packetSize, const std::size_t dataSize, const int t = INT_MAX);
    bool Decode(BYTE* const lpData, const std::size_t packetSize, const std::size_t dataSize, const int t,
                const bool useCustomPal,
                const int transparencyIndex,
                RGBQUAD* const originalPal /*[16]*/, RGBQUAD* const customPal /*[4]*/,
                const bool fTrim);

private:
    CAutoPtrList<COutline>* GetOutlineList(CPoint& topleft);
    int GrabSegment(int start, const COutline& o, COutline& ret);
    void SplitOutline(const COutline& o, COutline& o1, COutline& o2);
    void AddSegment(COutline& o, CAtlArray<BYTE>& pathTypes, CAtlArray<CPoint>& pathPoints);

public:
    bool Polygonize(CAtlArray<BYTE>& pathTypes, CAtlArray<CPoint>& pathPoints, const bool fSmooth, const int scale);
    bool Polygonize(CStringW& assstr, const bool fSmooth = true, const int scale = 3);

    void Scale2x();
};
