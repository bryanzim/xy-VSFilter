/*
 *  Copyright (C) 2003-2006 Gabest
 *  http://www.gabest.org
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

#include "STS.h"
#include <array>

class CCDecoder
{
    CSimpleTextSubtitle m_sts;
    CString m_fn, m_rawfn;
    __int64 m_time;
    bool m_fEndOfCaption;
    std::array<std::array<WCHAR, 33U>, 16U> m_buff{};
    std::array<std::array<WCHAR, 33U>, 16U> m_disp{};
    CPoint m_cursor;

    void SaveDisp(const __int64 time);
    void MoveCursor(const int x, const int y);
    void OffsetCursor(const int x, const int y);
    void PutChar(const WCHAR c);

public:
    explicit CCDecoder(const CString fn = _T(""), const CString rawfn = _T(""));
    virtual ~CCDecoder();
    void DecodeCC(BYTE* const buff, const int len, const __int64 time);
    void ExtractCC(BYTE* buff, const int len, const __int64 time);
    [[nodiscard]] CSimpleTextSubtitle& GetSTS()

    {
        return m_sts;
    }
};
