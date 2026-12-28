//	VirtualDub - Video processing and capture application
//	Graphics support library
//	Copyright (C) 1998-2007 Avery Lee
//
//	This program is free software; you can redistribute it and/or modify
//	it under the terms of the GNU General Public License as published by
//	the Free Software Foundation; either version 2 of the License, or
//	(at your option) any later version.
//
//	This program is distributed in the hope that it will be useful,
//	but WITHOUT ANY WARRANTY; without even the implied warranty of
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//	GNU General Public License for more details.
//
//	You should have received a copy of the GNU General Public License
//	along with this program; if not, write to the Free Software
//	Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
//
//  Notes:
//  - VDPixmapBlt is from VirtualDub
//  - sse2 yv12 to yuy2 conversion by Haali
//	(- vd.cpp/h should be renamed to something more sensible already :)

#pragma once

class CCpuID
{
public:
    explicit CCpuID();
    enum flag_t
    {
        mmx = 1,
        ssemmx = 2,
        ssefpu = 4,
        sse2 = 8,
        _3dnow = 16
    } m_flags;
};
extern CCpuID g_cpuid;

[[nodiscard]] extern bool BitBltFromI420ToI420(const int w, const int h, BYTE* const dsty, BYTE* const dstu, BYTE* const dstv, const int dstpitch, BYTE* const srcy, BYTE* const srcu, BYTE* const srcv, const int srcpitch);
[[nodiscard]] extern bool BitBltFromI420ToYUY2(const int w, const int h, BYTE* const dst, const int dstpitch, BYTE* const srcy, BYTE* const srcu, BYTE* const srcv, int srcpitch);
[[nodiscard]] extern bool BitBltFromI420ToYUY2Interlaced(const int w, int h, BYTE* dst, const int dstpitch, BYTE* srcy, BYTE* srcu, BYTE* srcv, int srcpitch);
[[nodiscard]] extern bool BitBltFromI420ToRGB(const int w, const int h, BYTE* const dst, const int dstpitch, const int dbpp, BYTE* const srcy, BYTE* const srcu, BYTE* const srcv, const int srcpitch /* TODO: , bool fInterlaced = false */);
[[nodiscard]] extern bool BitBltFromYUY2ToYUY2(const int w, const int h, BYTE* const dst, const int dstpitch, BYTE* const src, const int srcpitch);
[[nodiscard]] extern bool BitBltFromYUY2ToRGB(const int w, const int h, BYTE* const dst, const int dstpitch, const int dbpp, BYTE* const src, int srcpitch);
[[nodiscard]] extern bool BitBltFromRGBToRGB(const int w, const int h, BYTE* const dst, const int dstpitch, const int dbpp, BYTE* const src, const int srcpitch, const int sbpp);

[[nodiscard]] extern bool BitBltFromP010ToP010(const int w, const int h, BYTE* const dst, const int dstpitch, const BYTE* const src, const int srcpitch);
[[nodiscard]] extern bool BitBltFromP210ToP210(const int w, const int h, BYTE* const dst, const int dstpitch, const BYTE* const src, const int srcpitch);
[[nodiscard]] extern bool BitBltFromNV12ToNV12(const int w, const int h, BYTE* const dst, const int dstpitch, const BYTE* const src, const int srcpitch);

extern void DeinterlaceBlend(BYTE* dst, BYTE* src, const DWORD rowbytes, const DWORD h, const DWORD dstpitch, const DWORD srcpitch);
extern void DeinterlaceBob(BYTE* dst, BYTE* src, const DWORD rowbytes, const DWORD h, const DWORD dstpitch, const DWORD srcpitch, const bool topfield);
extern void DeinterlaceELA_X8R8G8B8(BYTE* dst, BYTE* src, const DWORD w, const DWORD h, const DWORD dstpitch, const DWORD srcpitch, const bool topfield);
extern void DeinterlaceELA(BYTE* dst, BYTE* src, const DWORD w, const DWORD h, const DWORD dstpitch, const DWORD srcpitch, const bool topfield);
