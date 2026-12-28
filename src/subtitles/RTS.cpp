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

#include "stdafx.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include "RTS.h"
#include "GdiTextRenderer.h"
#include "draw_item.h"
#include "cache_manager.h"
#include "subpixel_position_controler.h"
#include "xy_overlay_paint_machine.h"
#include "xy_clipper_paint_machine.h"
#include "..\dsutil\DSUtil.h"
#include <array>

#if ENABLE_XY_LOG_TEXT_PARSER
#define TRACE_PARSER(msg) XY_LOG_TRACE(msg)
#else
#define TRACE_PARSER(msg)
#endif

#if ENABLE_XY_LOG_RENDERER_REQUEST2
#define TRACE_RENDERER_REQUEST(msg) XY_LOG_TRACE(msg)
#define TRACE_RENDERER_REQUEST_TIMING(msg) XY_AUTO_TIMING(msg)
#else
#define TRACE_RENDERER_REQUEST(msg)
#define TRACE_RENDERER_REQUEST_TIMING(msg)
#endif

const int MAX_SUB_PIXEL{ 8 };
const double MAX_SUB_PIXEL_F{ 8.0 };

// WARNING: this isn't very thread safe, use only one RTS a time.
static HDC g_hDC;
static int g_hDC_refcnt{ 0 };

[[nodiscard]] static constexpr long revcolor(const long c)

{
    return ((c & 0xff0000) >> 16) + (c & 0xff00) + ((c & 0xff) << 16);
}

// Skip all leading whitespace
[[nodiscard]] inline CStringW::PCXSTR SkipWhiteSpaceLeft(const CStringW& str)
{
    CStringW::PCXSTR psz{ str.GetString() };

    while (iswspace(*psz))
    {
        ++psz;
    }
    return psz;
}

// Skip all trailing whitespace
[[nodiscard]] inline CStringW::PCXSTR SkipWhiteSpaceRight(const CStringW& str)
{
    const CStringW::PCXSTR psz{ str.GetString() };
    CStringW::PCXSTR pszLast{ psz + str.GetLength() - 1 };
    while (iswspace(*pszLast))
    {
        --pszLast;
        if (pszLast < psz)
        {
            break;
        }
    }
    return pszLast;
}

// Skip all leading whitespace
[[nodiscard]] inline CStringW::PCXSTR SkipWhiteSpaceLeft(CStringW::PCXSTR start, const CStringW::PCXSTR end)
{
    while ((start != end) && iswspace(*start))
    {
        ++start;
    }
    return start;
}

// Skip all trailing whitespace, first char must NOT be white space
[[nodiscard]] inline CStringW::PCXSTR FastSkipWhiteSpaceRight(const CStringW::PCXSTR start, CStringW::PCXSTR end)
{
    while (iswspace(*--end))
    {
        ;
    }
    return end + 1;
}

[[nodiscard]] inline CStringW::PCXSTR FindChar(CStringW::PCXSTR start, const CStringW::PCXSTR end, const WCHAR c)
{
    while ((start != end) && (*start != c))
    {
        ++start;
    }
    return start;
}

//////////////////////////////////////////////////////////////////////////////////////////////

// CMyFont

CMyFont::CMyFont(const STSStyleBase& style)
{
    LOGFONT lf;
    ZeroMemory(&lf, sizeof(lf));
    lf <<= style;
    lf.lfHeight = static_cast<LONG>((style.fontSize + 0.5));
    lf.lfOutPrecision = OUT_TT_PRECIS;
    lf.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    lf.lfQuality = ANTIALIASED_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    if (!CreateFontIndirect(&lf))
    {
        _tcscpy(lf.lfFaceName, _T("Arial"));
        VERIFY(CreateFontIndirect(&lf));
    }
    const HFONT hOldFont{ SelectFont(g_hDC, *this) };
    TEXTMETRIC tm;
    GetTextMetrics(g_hDC, &tm);
    m_ascent = ((tm.tmAscent + 4) >> 3);
    m_descent = ((tm.tmDescent + 4) >> 3);
    SelectFont(g_hDC, hOldFont);
}

// CWord

CWord::CWord(const FwSTSStyle& style, const CStringW& str, const int ktype, const int kstart, const int kend, const double target_scale_x /*=1.0*/, const double target_scale_y /*=1.0*/
             ,
             const bool round_to_whole_pixel_after_scale_to_target /*=false*/)
    : m_str(DEBUG_NEW CStringW(str)), m_fWhiteSpaceChar(false), m_fLineBreak(false), m_style(style), m_ktype(ktype), m_kstart(kstart), m_kend(kend), m_width(0), m_ascent(0), m_descent(0), m_target_scale_x(target_scale_x), m_target_scale_y(target_scale_y), m_round_to_whole_pixel_after_scale_to_target(round_to_whole_pixel_after_scale_to_target)
//, m_pOpaqueBox(NULL)
{
    if (m_str.Get().IsEmpty())
    {
        m_fWhiteSpaceChar = m_fLineBreak = true;
    }
    m_width = 0;
}

CWord::CWord(const CWord& src) : m_str(src.m_str)
{
    m_fWhiteSpaceChar = src.m_fWhiteSpaceChar;
    m_fLineBreak = src.m_fLineBreak;
    m_style = src.m_style;
    m_pOpaqueBox = src.m_pOpaqueBox; // allow since it is shared_ptr
    m_ktype = src.m_ktype;
    m_kstart = src.m_kstart;
    m_kend = src.m_kend;
    m_width = src.m_width;
    m_ascent = src.m_ascent;
    m_descent = src.m_descent;
    m_target_scale_x = src.m_target_scale_x;
    m_target_scale_y = src.m_target_scale_y;
    m_round_to_whole_pixel_after_scale_to_target = src.m_round_to_whole_pixel_after_scale_to_target;
}

CWord::~CWord()
{
    // if(m_pOpaqueBox) delete m_pOpaqueBox;
}

[[nodiscard]] bool CWord::Append(const SharedPtrCWord& w)
{
    if ((m_style != w->m_style) ||
        m_fLineBreak || w->m_fLineBreak ||
        (w->m_kstart != w->m_kend) || (m_ktype != w->m_ktype))
    {
        return (false);
    }
    m_fWhiteSpaceChar = m_fWhiteSpaceChar && w->m_fWhiteSpaceChar;
    CStringW* const str{ DEBUG_NEW CStringW() }; // Fix me: anyway to avoid this flyweight update?
    ASSERT(str);
    *str = m_str.Get();
    *str += w->m_str.Get();
    m_str = XyFwStringW(str);
    m_width += w->m_width;
    return (true);
}

void CWord::PaintFromOverlay(const CPointCoor2& p, const CPointCoor2& trans_org2, OverlayKey& subpixel_variance_key, SharedPtrOverlay& overlay)
{
    if (SubpixelPositionControler::GetGlobalControler().UseBilinearShift())
    {
        const CPoint psub{ SubpixelPositionControler::GetGlobalControler().GetSubpixel(p) };
        if (((psub.x != (p.x & SubpixelPositionControler::EIGHT_X_EIGHT_MASK)) ||
             (psub.y != (p.y & SubpixelPositionControler::EIGHT_X_EIGHT_MASK))))
        {
            overlay.reset(overlay->GetSubpixelVariance((p.x & SubpixelPositionControler::EIGHT_X_EIGHT_MASK) - psub.x,
                                                       (p.y & SubpixelPositionControler::EIGHT_X_EIGHT_MASK) - psub.y));
            OverlayMruCache* const overlay_cache{ CacheManager::GetSubpixelVarianceCache() };
            static_cast<void>(overlay_cache->UpdateCache(subpixel_variance_key, overlay));
        }
    }
}

void CWord::PaintFromNoneBluredOverlay(const SharedPtrOverlay raterize_result, const OverlayKey& overlay_key, SharedPtrOverlay* overlay)
{
    if (Rasterizer::IsItReallyBlur(m_style.get().fBlur, m_style.get().fGaussianBlur))
    {
        overlay->reset(DEBUG_NEW Overlay());
        if (!Rasterizer::Blur(
                *raterize_result,
                m_style.get().fBlur,
                m_style.get().fGaussianBlur,
                m_target_scale_x,
                m_target_scale_y,
                *overlay))
        {
            *overlay = raterize_result;
        }
    }
    else
    {
        *overlay = raterize_result;
    }
    OverlayMruCache* const overlay_cache{ CacheManager::GetOverlayMruCache() };
    static_cast<void>(overlay_cache->UpdateCache(overlay_key, *overlay));
}

[[nodiscard]] bool CWord::PaintFromScanLineData2(const CPointCoor2& psub, const ScanLineData2& scan_line_data2, const OverlayKey& key, SharedPtrOverlay* const overlay)
{
    const SharedPtrOverlay raterize_result(DEBUG_NEW Overlay());
    if (!Rasterizer::Rasterize(scan_line_data2, psub.x, psub.y, raterize_result))
    {
        return false;
    }
    OverlayNoBlurMruCache* const overlay_no_blur_cache{ CacheManager::GetOverlayNoBlurMruCache() };
    static_cast<void>(overlay_no_blur_cache->UpdateCache(key, raterize_result));
    PaintFromNoneBluredOverlay(raterize_result, key, overlay);
    return true;
}

[[nodiscard]] bool CWord::PaintFromPathData(const CPointCoor2& psub, const CPointCoor2& trans_org, const PathData& path_data, const OverlayKey& key, SharedPtrOverlay* const overlay)
{
    bool result{ false };

    PathData* const path_data2{ DEBUG_NEW PathData(path_data) }; // fix me: this copy operation can be saved if no transform is needed
    const SharedPtrConstPathData shared_ptr_path_data2{ path_data2 };
    const bool need_transform{ NeedTransform() };
    if (need_transform)
    {
        Transform(path_data2, CPoint(trans_org.x * MAX_SUB_PIXEL, trans_org.y * MAX_SUB_PIXEL));
    }

    CPoint left_top;
    CSize size;
    path_data2->AlignLeftTop(&left_top, &size);

    int border_x{ static_cast<int>(m_style.get().outlineWidthX * m_target_scale_x + 0.5) }; // fix me: rounding err
    int border_y{ static_cast<int>(m_style.get().outlineWidthY * m_target_scale_y + 0.5) }; // fix me: rounding err
    const int wide_border{ border_x > border_y ? border_x : border_y };
    if (m_style.get().borderStyle == 1)
    {
        border_x = border_y = 0;
    }

    OverlayNoOffsetMruCache* const overlay_key_cache{ CacheManager::GetOverlayNoOffsetMruCache() };
    OverlayNoOffsetKey overlay_no_offset_key{ shared_ptr_path_data2, psub.x, psub.y, border_x, border_y };
    overlay_no_offset_key.UpdateHashValue();
    const POSITION pos_key{ overlay_key_cache->Lookup(overlay_no_offset_key) };
    POSITION pos{ nullptr };

    OverlayNoBlurMruCache* const overlay_cache{ CacheManager::GetOverlayNoBlurMruCache() };
    if (pos_key != nullptr)
    {
        const OverlayNoBlurKey overlay_key{ overlay_key_cache->GetAt(pos_key) };
        pos = overlay_cache->Lookup(overlay_key);
    }
    if (pos)
    {
        const SharedPtrOverlay raterize_result(DEBUG_NEW Overlay());
        *raterize_result = *overlay_cache->GetAt(pos);
        raterize_result->mOffsetX = left_top.x - psub.x - ((wide_border + 7) & ~7);
        raterize_result->mOffsetY = left_top.y - psub.y - ((wide_border + 7) & ~7);
        PaintFromNoneBluredOverlay(raterize_result, key, overlay);
        result = true;
        static_cast<void>(overlay_cache->UpdateCache(key, raterize_result));
    }
    else
    {
        ScanLineDataMruCache* const scan_line_data_cache{ CacheManager::GetScanLineDataMruCache() };
        pos = scan_line_data_cache->Lookup(overlay_no_offset_key);
        SharedPtrConstScanLineData scan_line_data;
        if (pos != nullptr)
        {
            scan_line_data = scan_line_data_cache->GetAt(pos);
            static_cast<void>(scan_line_data_cache->UpdateCache(pos));
        }
        else
        {
            ScanLineData* const tmp{ DEBUG_NEW ScanLineData() };
            scan_line_data.reset(tmp);
            if (!tmp->ScanConvert(*path_data2, size))
            {
                return false;
            }
            static_cast<void>(scan_line_data_cache->UpdateCache(overlay_no_offset_key, scan_line_data));
        }
        ScanLineData2* const tmp{ DEBUG_NEW ScanLineData2(left_top, scan_line_data) };
        const SharedPtrScanLineData2 scan_line_data2{ tmp };
        if ((m_style.get().borderStyle == 0) && (m_style.get().outlineWidthX + m_style.get().outlineWidthY > 0))
        {
            if (!tmp->CreateWidenedRegion(border_x, border_y))
            {
                return false;
            }
        }
        ScanLineData2MruCache* const scan_line_data2_cache{ CacheManager::GetScanLineData2MruCache() };
        static_cast<void>(scan_line_data2_cache->UpdateCache(key, scan_line_data2));
        result = PaintFromScanLineData2(psub, *tmp, key, overlay);
    }
    if (result)
    {
        if (pos_key != nullptr)
        {
            static_cast<void>(overlay_key_cache->UpdateCache(pos_key, key));
        }
        else
        {
            static_cast<void>(overlay_key_cache->UpdateCache(overlay_no_offset_key, key));
        }
    }
    return result;
}

[[nodiscard]] bool CWord::PaintFromRawData(const CPointCoor2& psub, const CPointCoor2& trans_org, const OverlayKey& key, SharedPtrOverlay* const overlay)
{
    PathDataMruCache* const path_data_cache{ CacheManager::GetPathDataMruCache() };

    PathData* const tmp{ DEBUG_NEW PathData() };
    const SharedPtrPathData path_data{ tmp };
    if (!CreatePath(tmp))
    {
        return false;
    }
    static_cast<void>(path_data_cache->UpdateCache(key, path_data));
    return PaintFromPathData(psub, trans_org, *tmp, key, overlay);
}

[[nodiscard]] bool CWord::DoPaint(const CPointCoor2& psub, const CPointCoor2& trans_org, SharedPtrOverlay* const overlay, const OverlayKey& key)
{
    bool result{ true };
    OverlayNoBlurMruCache* const overlay_no_blur_cache{ CacheManager::GetOverlayNoBlurMruCache() };
    POSITION pos{ overlay_no_blur_cache->Lookup(key) };

    if (pos != nullptr)
    {
        const SharedPtrOverlay raterize_result{ overlay_no_blur_cache->GetAt(pos) };
        static_cast<void>(overlay_no_blur_cache->UpdateCache(pos));
        PaintFromNoneBluredOverlay(raterize_result, key, overlay);
    }
    else
    {
        ScanLineData2MruCache* const scan_line_data_cache{ CacheManager::GetScanLineData2MruCache() };
        pos = scan_line_data_cache->Lookup(key);
        if (pos != nullptr)
        {
            const SharedPtrConstScanLineData2 scan_line_data{ scan_line_data_cache->GetAt(pos) };
            static_cast<void>(scan_line_data_cache->UpdateCache(pos));
            result = PaintFromScanLineData2(psub, *scan_line_data, key, overlay);
        }
        else
        {
            PathDataMruCache* const path_data_cache{ CacheManager::GetPathDataMruCache() };
            const POSITION pos_path{ path_data_cache->Lookup(key) };
            if (pos_path != nullptr)
            {
                const SharedPtrConstPathData path_data{ path_data_cache->GetAt(pos_path) }; // important! copy not ref
                static_cast<void>(path_data_cache->UpdateCache(pos_path));
                result = PaintFromPathData(psub, trans_org, *path_data, key, overlay);
            }
            else
            {
                result = PaintFromRawData(psub, trans_org, key, overlay);
            }
        }
    }
    return result;
}

[[nodiscard]] bool CWord::NeedTransform()

{
    return (std::fabs(m_style.get().fontScaleX - 100) > 0.000001) ||
           (std::fabs(m_style.get().fontScaleY - 100) > 0.000001) ||
           (std::fabs(m_style.get().fontAngleX) > 0.000001) ||
           (std::fabs(m_style.get().fontAngleY) > 0.000001) ||
           (std::fabs(m_style.get().fontAngleZ) > 0.000001) ||
           (std::fabs(m_style.get().fontShiftX) > 0.000001) ||
           (std::fabs(m_style.get().fontShiftY) > 0.000001) ||
           (std::fabs(m_target_scale_x - 1.0) > 0.000001) ||
           (std::fabs(m_target_scale_y - 1.0) > 0.000001);
}

// void CWord::Transform(PathData* path_data, const CPointCoor2& org)
//{
//     //// CPUID from VDub
//     //bool fSSE2 = !!(g_cpuid.m_flags & CCpuID::sse2);
//
//     //if(fSSE2) {	// SSE code
//     //	Transform_SSE2(path_data, org);
//     //} else		// C-code
//           Transform_C(path_data, org);
// }

void CWord::Transform(PathData* const path_data, const CPointCoor2& org)
{
    ASSERT(path_data);
    const STSStyle& style{ m_style.get() };

    const double scalex{ style.fontScaleX / 100.0 };
    const double scaley{ style.fontScaleY / 100.0 };

    const double caz{ std::cos((M_PI / 180.0) * style.fontAngleZ) };
    const double saz{ std::sin((M_PI / 180.0) * style.fontAngleZ) };
    const double cax{ std::cos((M_PI / 180.0) * style.fontAngleX) };
    const double sax{ std::sin((M_PI / 180.0) * style.fontAngleX) };
    const double cay{ std::cos((M_PI / 180.0) * style.fontAngleY) };
    const double say{ std::sin((M_PI / 180.0) * style.fontAngleY) };

    std::array<std::array<double, 3U>, 3U> xxx{};
    // targetScaleX            0    0
    // S0 =            0 targetScaleY    0
    //                 0            0    1
    //      20000     0    0
    // A0 =     0 20000    0
    //          0     0    1
    //      cay    0  say
    // A1 =   0    1    0
    //      say    0 -cay
    //        1    0    0
    // A2 =   0  cax  sax
    //        0  sax -cax
    //      caz  saz    0
    // A3 =-saz  caz    0
    //        0    0    1
    //      scalex            scalex*fontShiftX -org.x/targetScaleX
    // A4 = scaley*fontShiftY scaley            -org.y/targetScaleY
    //      0                 0                  0
    //          0     0      0
    // B0 =     0     0      0
    //          0     0  20000
    // Formula:
    //   (x,y,z)' = (S0*A0*A1*A2*A3*A4 + B0) * (x y 1)'
    //   z = max(1000,z)
    //   x = x/z + org.x
    //   y = y/z + org.y

    // A3*A4
    ASSERT(((m_target_scale_x != 0) && (m_target_scale_y != 0)));
    double tmp1{ -org.x / m_target_scale_x };
    double tmp2{ -org.y / m_target_scale_y };

    xxx[0U][0U] = caz * scalex + saz * scaley * style.fontShiftY;
    xxx[0U][1U] = caz * scalex * style.fontShiftX + saz * scaley;
    xxx[0U][2U] = caz * tmp1 + saz * tmp2;

    xxx[1U][0U] = -saz * scalex + caz * scaley * style.fontShiftY;
    xxx[1U][1U] = -saz * scalex * style.fontShiftX + caz * scaley;
    xxx[1U][2U] = -saz * tmp1 + caz * tmp2;

    xxx[2U][0U] =
        xxx[2U][0U] =
            xxx[2U][0U] = 0;

    // A2*A3*A4

    xxx[2U][0U] = sax * xxx[1U][0U];
    xxx[2U][1U] = sax * xxx[1U][1U];
    xxx[2U][2U] = sax * xxx[1U][2U];

    xxx[1U][0U] = cax * xxx[1U][0U];
    xxx[1U][1U] = cax * xxx[1U][1U];
    xxx[1U][2U] = cax * xxx[1U][2U];

    // A1*A2*A3*A4

    tmp1 = xxx[0U][0U];
    tmp2 = xxx[0U][1U];
    const double tmp3{ xxx[0U][2U] };
    xxx[0U][0U] = cay * tmp1 + say * xxx[2U][0U];
    xxx[0U][1U] = cay * tmp2 + say * xxx[2U][1U];
    xxx[0U][2U] = cay * tmp3 + say * xxx[2U][2U];

    xxx[2U][0U] = say * tmp1 - cay * xxx[2U][0U];
    xxx[2U][1U] = say * tmp2 - cay * xxx[2U][1U];
    xxx[2U][2U] = say * tmp3 - cay * xxx[2U][2U];

    // S0*A0*A1*A2*A3*A4

    tmp1 = 20000.0 * m_target_scale_x;
    xxx[0U][0U] *= tmp1;
    xxx[0U][1U] *= tmp1;
    xxx[0U][2U] *= tmp1;

    tmp1 = 20000.0 * m_target_scale_y;
    xxx[1U][0U] *= tmp1;
    xxx[1U][1U] *= tmp1;
    xxx[1U][2U] *= tmp1;

    // A0*A1*A2*A3*A4+B0

    xxx[2U][2U] += 20000.0;

    const double scaled_org_x{ org.x + 0.5 };
    const double scaled_org_y{ org.y + 0.5 };

    for (std::ptrdiff_t i{ 0 }; i < path_data->mPathPoints; ++i)
    {
        double x, y, z, xx;

        xx = path_data->mpPathPoints[i].x;
        y = path_data->mpPathPoints[i].y;

        z = xxx[2U][0U] * xx + xxx[2U][1U] * y + xxx[2U][2U];
        x = xxx[0U][0U] * xx + xxx[0U][1U] * y + xxx[0U][2U];
        y = xxx[1U][0U] * xx + xxx[1U][1U] * y + xxx[1U][2U];

        z = z > 1000.0 ? z : 1000.0;

        x = x / z;
        y = y / z;

        path_data->mpPathPoints[i].x = static_cast<long>((x + scaled_org_x));
        path_data->mpPathPoints[i].y = static_cast<long>((y + scaled_org_y));
        if (m_round_to_whole_pixel_after_scale_to_target && ((m_target_scale_x != 1.0) || (m_target_scale_y != 1.0)))
        {
            path_data->mpPathPoints[i].x = (path_data->mpPathPoints[i].x + 32) & ~63;
            path_data->mpPathPoints[i].y = (path_data->mpPathPoints[i].y + 32) & ~63; // fix me: readability
        }
    }
}

[[nodiscard]] bool CWord::CreateOpaqueBox()
{
    if (m_pOpaqueBox)
    {
        return (true);
    }
    STSStyle style{ m_style.get() };
    style.borderStyle = 0;
    style.outlineWidthX = style.outlineWidthY = 0;
    style.colors[0U] = m_style.get().colors[2U];
    style.alpha[0U] = m_style.get().alpha[2U];
    const int w{ static_cast<int>((m_style.get().outlineWidthX + 0.5)) };
    const int h{ static_cast<int>((m_style.get().outlineWidthY + 0.5)) };
    CStringW str;
    str.Format(L"m %d %d l %d %d %d %d %d %d",
               -w, -h,
               m_width + w, -h,
               m_width + w, m_ascent + m_descent + h,
               -w, m_ascent + m_descent + h);
    m_pOpaqueBox.reset(DEBUG_NEW CPolygon(FwSTSStyle(style), str, 0, 0, 0, 1.0 / MAX_SUB_PIXEL, 1.0 / MAX_SUB_PIXEL, 0, m_target_scale_x, m_target_scale_y));
    return (!!m_pOpaqueBox);
}

[[nodiscard]] bool CWord::operator==(const CWord& rhs) const
{
    return (this == &rhs) || ((m_str.GetId() == rhs.m_str.GetId()) &&
                              (m_fWhiteSpaceChar == rhs.m_fWhiteSpaceChar) &&
                              (m_fLineBreak == rhs.m_fLineBreak) &&
                              (m_style == rhs.m_style) && // fix me:?
                              (m_ktype == rhs.m_ktype) &&
                              (m_kstart == rhs.m_kstart) &&
                              (m_kend == rhs.m_kend) &&
                              (m_width == rhs.m_width) &&
                              (m_ascent == rhs.m_ascent) &&
                              (m_descent == rhs.m_descent) &&
                              (m_target_scale_x == rhs.m_target_scale_x) &&
                              (m_target_scale_y == rhs.m_target_scale_y));
    // m_pOpaqueBox
}


// CText

CText::CText(const FwSTSStyle& style, const CStringW& str, const int ktype, const int kstart, const int kend, const double target_scale_x /*=1.0*/, const double target_scale_y /*=1.0*/
             ,
             const TextRendererMode text_renderer_mode /*=TEXT_RENDERER_LEGACY_GDI*/)
    : CWord(style, str, ktype, kstart, kend, target_scale_x, target_scale_y), m_text_renderer_mode(NormalizeTextRendererMode(text_renderer_mode))
{
    if (m_str.Get() == L" ")
    {
        m_fWhiteSpaceChar = true;
    }
    SharedPtrTextInfo text_info;
    TextInfoCacheKey text_info_key;
    text_info_key.m_str_id = m_str.GetId();
    text_info_key.m_style = m_style;
    text_info_key.m_text_renderer_mode = m_text_renderer_mode;
    text_info_key.UpdateHashValue();
    TextInfoMruCache* const text_info_cache{ CacheManager::GetTextInfoCache() };
    const POSITION pos{ text_info_cache->Lookup(text_info_key) };
    if (pos == nullptr)
    {
        TextInfo* const tmp{ DEBUG_NEW TextInfo() };
        GetTextInfo(tmp, m_style, m_str.Get(), m_text_renderer_mode);
        text_info.reset(tmp);
        static_cast<void>(text_info_cache->UpdateCache(text_info_key, text_info));
    }
    else
    {
        text_info = text_info_cache->GetAt(pos);
        static_cast<void>(text_info_cache->UpdateCache(pos));
    }
    this->m_ascent = text_info->m_ascent;
    this->m_descent = text_info->m_descent;
    this->m_width = text_info->m_width;
}

CText::CText(const CText& src)
    : CWord(src), m_text_renderer_mode(src.m_text_renderer_mode)
{
    m_width = src.m_width;
}

[[nodiscard]] SharedPtrCWord CText::Copy()
{
    SharedPtrCWord result(DEBUG_NEW CText(*this));
    return result;
}

[[nodiscard]] bool CText::Append(const SharedPtrCWord& w)
{
    const boost::shared_ptr<CText> p{ boost::dynamic_pointer_cast<CText>(w) };
    return (p && (m_text_renderer_mode == p->m_text_renderer_mode) && CWord::Append(w));
}

[[nodiscard]] bool CText::CreatePath(PathData* path_data)
{
    bool succeeded{ false };
    const FwCMyFont font{ m_style };
    const HFONT hOldFont{ SelectFont(g_hDC, font.get()) };
    ASSERT(hOldFont);

    int width{ 0 };
    const CStringW& str{ m_str.Get() };
    if (m_style.get().fontSpacing)
    {
        bool bFirstPath{ true };
        for (LPCWSTR s{ str }; *s; ++s)
        {
            CSize extent;
            const GdiTextRenderer text_renderer{ g_hDC, s, 1, m_text_renderer_mode };
            if (!text_renderer.GetExtent(&extent))
            {
                SelectFont(g_hDC, hOldFont);
                ASSERT(0);
                return (false);
            }
            static_cast<void>(path_data->PartialBeginPath(g_hDC, bFirstPath));
            bFirstPath = false;
            if (!text_renderer.Draw(0, 0))
            {
                SelectFont(g_hDC, hOldFont);
                ASSERT(0);
                return (false);
            }
            static_cast<void>(path_data->PartialEndPath(g_hDC, width, 0));
            width += extent.cx + static_cast<int>(m_style.get().fontSpacing);
        }
    }
    else
    {
        CSize extent;
        const GdiTextRenderer text_renderer{ g_hDC, str, str.GetLength(), m_text_renderer_mode };
        succeeded = text_renderer.GetExtent(&extent);
        if (!succeeded)
        {
            SelectFont(g_hDC, hOldFont);
            ASSERT(0);
            return (false);
        }
        succeeded = path_data->BeginPath(g_hDC);
        if (!succeeded)
        {
            SelectFont(g_hDC, hOldFont);
            ASSERT(0);
            return (false);
        }
        succeeded = text_renderer.Draw(0, 0);
        if (!succeeded)
        {
            SelectFont(g_hDC, hOldFont);
            ASSERT(0);
            return (false);
        }
        succeeded = path_data->EndPath(g_hDC);
        if (!succeeded)
        {
            SelectFont(g_hDC, hOldFont);
            ASSERT(0);
            return (false);
        }
    }
    ASSERT(SelectFont(g_hDC, hOldFont));
    return (true);
}

void CText::GetTextInfo(TextInfo* const output, const FwSTSStyle& style, const CStringW& str,
                        const TextRendererMode text_renderer_mode)
{
    const FwCMyFont font{ style };
    output->m_ascent = static_cast<int>((style.get().fontScaleY / 100 * font.get().m_ascent));
    output->m_descent = static_cast<int>((style.get().fontScaleY / 100 * font.get().m_descent));

    const HFONT hOldFont{ SelectFont(g_hDC, font.get()) };
    if (style.get().fontSpacing)
    {
        for (LPCWSTR s{ str }; *s; ++s)
        {
            CSize extent;
            const GdiTextRenderer text_renderer{ g_hDC, s, 1, text_renderer_mode };
            if (!text_renderer.GetExtent(&extent))
            {
                SelectFont(g_hDC, hOldFont);
                ASSERT(0);
                return;
            }
            output->m_width += extent.cx + static_cast<int>(style.get().fontSpacing);
        }
        //          m_width -= (int)m_style.get().fontSpacing; // TODO: subtract only at the end of the line
    }
    else
    {
        CSize extent;
        const GdiTextRenderer text_renderer{ g_hDC, str, str.GetLength(), text_renderer_mode };
        if (!text_renderer.GetExtent(&extent))
        {
            SelectFont(g_hDC, hOldFont);
            ASSERT(0);
            return;
        }
        output->m_width += extent.cx;
    }
    output->m_width = static_cast<int>((style.get().fontScaleX / 100 * output->m_width + 4)) >> 3;
    SelectFont(g_hDC, hOldFont);
}

// CPolygon

CPolygon::CPolygon(const FwSTSStyle& style, const CStringW& str, const int ktype, const int kstart, const int kend, const double scalex, const double scaley, const int baseline, const double target_scale_x /*=1.0*/, const double target_scale_y /*=1.0*/
                   ,
                   const bool round_to_whole_pixel_after_scale_to_target /*=false*/)
    : CWord(style, str, ktype, kstart, kend, target_scale_x, target_scale_y, round_to_whole_pixel_after_scale_to_target), m_scalex(scalex), m_scaley(scaley), m_baseline(baseline)
{
    static_cast<void>(ParseStr());
}

CPolygon::CPolygon(CPolygon& src) : CWord(src)
{
    m_scalex = src.m_scalex;
    m_scaley = src.m_scaley;
    m_baseline = src.m_baseline;
    m_width = src.m_width;
    m_ascent = src.m_ascent;
    m_descent = src.m_descent;
    m_pathTypesOrg.Copy(src.m_pathTypesOrg);
    m_pathPointsOrg.Copy(src.m_pathPointsOrg);
}

CPolygon::~CPolygon()

{
}

[[nodiscard]] SharedPtrCWord CPolygon::Copy()
{
    SharedPtrCWord result(DEBUG_NEW CPolygon(*this));
    return result;
}

[[nodiscard]] bool CPolygon::Append(const SharedPtrCWord& w)
{
    // TODO
    return (false);
}

[[nodiscard]] bool CPolygon::Get6BitFixedPoint(CStringW& str, LONG& ret)
{
    const LPWSTR s{ const_cast<LPWSTR>(static_cast<LPCWSTR>(str)) };
    LPWSTR e{ s };
    ret = wcstod(str, &e) * 64;
    str.Delete(0, e - s);
    TRACE_PARSER(ret); // fix me: use a specific logger for it
    return (e > s);
}

[[nodiscard]] bool CPolygon::GetPOINT(CStringW& str, POINT& ret)
{
    return (Get6BitFixedPoint(str, ret.x) && Get6BitFixedPoint(str, ret.y));
}

[[nodiscard]] bool CPolygon::ParseStr()
{
    if (m_pathTypesOrg.GetCount() > 0)
    {
        return (true);
    }
    CPoint p;
    int j, lastsplinestart{ -1 }, firstmoveto{ -1 }, lastmoveto{ -1 };
    CStringW str{ m_str.Get() };
    str.SpanIncluding(L"mnlbspc 0123456789");
    str.Replace(L"m", L"*m");
    str.Replace(L"n", L"*n");
    str.Replace(L"l", L"*l");
    str.Replace(L"b", L"*b");
    str.Replace(L"s", L"*s");
    str.Replace(L"p", L"*p");
    str.Replace(L"c", L"*c");
    int k{ 0 };
    for (CStringW s{ str.Tokenize(L"*", k) }; !s.IsEmpty(); s = str.Tokenize(L"*", k))
    {
        const WCHAR c{ s[0U] };
        s.TrimLeft(L"mnlbspc ");
        switch (c)
        {
        case 'm':
            lastmoveto = m_pathTypesOrg.GetCount();
            if (firstmoveto == -1)
            {
                firstmoveto = lastmoveto;
            }
            while (GetPOINT(s, p))
            {
                m_pathTypesOrg.Add(PT_MOVETO);
                m_pathPointsOrg.Add(p);
            }
            break;
        case 'n':
            while (GetPOINT(s, p))
            {
                m_pathTypesOrg.Add(PT_MOVETONC);
                m_pathPointsOrg.Add(p);
            }
            break;
        case 'l':
            if (m_pathPointsOrg.GetCount() < 1)
            {
                break;
            }
            while (GetPOINT(s, p))
            {
                m_pathTypesOrg.Add(PT_LINETO);
                m_pathPointsOrg.Add(p);
            }
            break;
        case 'b':
            j = m_pathTypesOrg.GetCount();
            if (j < 1)
            {
                break;
            }
            while (GetPOINT(s, p))
            {
                m_pathTypesOrg.Add(PT_BEZIERTO);
                m_pathPointsOrg.Add(p);
                ++j;
            }
            j = m_pathTypesOrg.GetCount() - ((m_pathTypesOrg.GetCount() - j) % 3);
            m_pathTypesOrg.SetCount(j);
            m_pathPointsOrg.SetCount(j);
            break;
        case 's':
            if (m_pathPointsOrg.GetCount() < 1)
            {
                break;
            }
            {
                j = lastsplinestart = m_pathTypesOrg.GetCount();
                int i{ 3 };
                while ((i--) && GetPOINT(s, p))
                {
                    m_pathTypesOrg.Add(PT_BSPLINETO);
                    m_pathPointsOrg.Add(p);
                    ++j;
                }
                if (m_pathTypesOrg.GetCount() - lastsplinestart < 3)
                {
                    m_pathTypesOrg.SetCount(lastsplinestart);
                    m_pathPointsOrg.SetCount(lastsplinestart);
                    lastsplinestart = -1;
                }
            }
            // no break here
#if defined(__clang__)
            [[clang::fallthrough]];
#endif
        case 'p':
            if (m_pathPointsOrg.GetCount() < 3)
            {
                break;
            }
            while (GetPOINT(s, p))
            {
                m_pathTypesOrg.Add(PT_BSPLINEPATCHTO);
                m_pathPointsOrg.Add(p);
            }
            break;
        case 'c':
            if (lastsplinestart > 0)
            {
                m_pathTypesOrg.Add(PT_BSPLINEPATCHTO);
                m_pathTypesOrg.Add(PT_BSPLINEPATCHTO);
                m_pathTypesOrg.Add(PT_BSPLINEPATCHTO);
                p = m_pathPointsOrg[lastsplinestart - 1]; // we need p for temp storage, because operator [] will return a reference to CPoint and Add() may reallocate its internal buffer (this is true for MFC 7.0 but not for 6.0, hehe)
                m_pathPointsOrg.Add(p);
                p = m_pathPointsOrg[lastsplinestart];
                m_pathPointsOrg.Add(p);
                p = m_pathPointsOrg[lastsplinestart + 1];
                m_pathPointsOrg.Add(p);
                lastsplinestart = -1;
            }
            break;
        default:
            break;
        }
    }
    if ((lastmoveto == -1) || (firstmoveto > 0))
    {
        m_pathTypesOrg.RemoveAll();
        m_pathPointsOrg.RemoveAll();
        return (false);
    }
    int minx{ INT_MAX }, miny{ INT_MAX }, maxx{ -INT_MAX }, maxy{ -INT_MAX };
    for (std::size_t i{ 0U }; i < m_pathTypesOrg.GetCount(); ++i)
    {
        m_pathPointsOrg[i].x = static_cast<int>((m_scalex * m_pathPointsOrg[i].x));
        m_pathPointsOrg[i].y = static_cast<int>((m_scaley * m_pathPointsOrg[i].y));
        if (minx > m_pathPointsOrg[i].x)
        {
            minx = m_pathPointsOrg[i].x;
        }
        if (miny > m_pathPointsOrg[i].y)
        {
            miny = m_pathPointsOrg[i].y;
        }
        if (maxx < m_pathPointsOrg[i].x)
        {
            maxx = m_pathPointsOrg[i].x;
        }
        if (maxy < m_pathPointsOrg[i].y)
        {
            maxy = m_pathPointsOrg[i].y;
        }
    }
    m_width = max(maxx - minx, 0);
    m_ascent = max(maxy - miny, 0);
    const int baseline{ static_cast<int>((64 * m_scaley * m_baseline)) };
    m_descent = baseline;
    m_ascent -= baseline;
    m_width = (static_cast<int>((m_style.get().fontScaleX / 100 * m_width)) + 4) >> 3;
    m_ascent = (static_cast<int>((m_style.get().fontScaleY / 100 * m_ascent)) + 4) >> 3;
    m_descent = (static_cast<int>((m_style.get().fontScaleY / 100 * m_descent)) + 4) >> 3;
    return (true);
}

[[nodiscard]] bool CPolygon::CreatePath(PathData* path_data)
{
    const int len{ static_cast<int>(m_pathTypesOrg.GetCount()) };
    if (len == 0)
    {
        return (false);
    }
    if (path_data->mPathPoints != len)
    {
        BYTE* const pNewPathTypes{ reinterpret_cast<BYTE*>(std::realloc(path_data->mpPathTypes, len * sizeof(BYTE))) };
        if (!pNewPathTypes)
        {
            TRACE_PARSER("Overflow!");
            return false;
        }
        path_data->mpPathTypes = pNewPathTypes;

        POINT* const pNewPathPoints{ reinterpret_cast<POINT*>(std::realloc(path_data->mpPathPoints, len * sizeof(POINT))) };
        if (!pNewPathPoints)
        {
            TRACE_PARSER("Overflow!");
            return false;
        }
        path_data->mpPathPoints = pNewPathPoints;
        path_data->mPathPoints = len;
    }
    std::memcpy(path_data->mpPathTypes, m_pathTypesOrg.GetData(), len * sizeof(BYTE));
    std::memcpy(path_data->mpPathPoints, m_pathPointsOrg.GetData(), len * sizeof(POINT));
    return (true);
}

// CClipper

CClipper::CClipper(const CStringW str, const CSizeCoor2 size, const double scalex, const double scaley, const bool inverse, const double target_scale_x /*=1.0*/, const double target_scale_y /*=1.0*/)
    : m_polygon(DEBUG_NEW CPolygon(FwSTSStyle(), str, 0, 0, 0, scalex, scaley, 0, target_scale_x, target_scale_y, true)), m_size(size), m_inverse(inverse), m_effectType(-1), m_painted(false)
{
}

CClipper::~CClipper()

{
}

[[nodiscard]] GrayImage2* CClipper::PaintSimpleClipper()
{
    GrayImage2* result{ nullptr };
    if ((m_size.cx < 0) || (m_size.cy < 0))
    {
        return result;
    }

    SharedPtrOverlay overlay;
    CWordPaintMachine::PaintBody(m_polygon, CPoint(0, 0), CPoint(0, 0), &overlay);
    const int w{ overlay->mOverlayWidth };
    const int h{ overlay->mOverlayHeight };
    const int x{ (overlay->mOffsetX + 4) >> 3 };
    const int y{ (overlay->mOffsetY + 4) >> 3 };
    result = DEBUG_NEW GrayImage2{};
    if (!result)
    {
        return result;
    }
    result->data = overlay->mBody;
    result->pitch = overlay->mOverlayPitch;
    result->size.SetSize(w, h);
    result->left_top.SetPoint(x, y);
    return result;
}

[[nodiscard]] GrayImage2* CClipper::PaintBaseClipper()
{
    GrayImage2* result{ nullptr };
    // m_pAlphaMask = NULL;
    if ((m_size.cx <= 0) || (m_size.cy <= 0))
    {
        return result;
    }

    const std::size_t alphaMaskSize{ static_cast<std::size_t>(m_size.cx) * m_size.cy };

    SharedPtrOverlay overlay;

    CWordPaintMachine::PaintBody(m_polygon, CPoint(0, 0), CPoint(0, 0), &overlay);
    int w{ overlay->mOverlayWidth },
        h{ overlay->mOverlayHeight };
    int x{ (overlay->mOffsetX + 4) >> 3 },
        y{ (overlay->mOffsetY + 4) >> 3 };
    int xo{ 0 }, yo{ 0 };

    if (x < 0)
    {
        xo = -x;
        w -= -x;
        x = 0;
    }
    if (y < 0)
    {
        yo = -y;
        h -= -y;
        y = 0;
    }
    if (x + w > m_size.cx)
    {
        w = m_size.cx - x;
    }
    if (y + h > m_size.cy)
    {
        h = m_size.cy - y;
    }

    if ((w <= 0) || (h <= 0))
    {
        return result;
    }

    result = DEBUG_NEW GrayImage2{};

    if (!result)
    {
        return result;
    }

    result->data.reset(reinterpret_cast<BYTE*>(xy_malloc(alphaMaskSize)), xy_free);
    result->pitch = m_size.cx;
    result->size = m_size;
    result->left_top.SetPoint(0, 0);

    BYTE* const result_data{ result->data.get() };

    if (!result_data)
    {
        delete result;
        return nullptr;
    }

    std::memset(result_data, (m_inverse ? 0x40 : 0), alphaMaskSize);

    const BYTE* src{ overlay->mBody.get() + (overlay->mOverlayPitch * yo + xo) };
    BYTE* dst{ result_data + m_size.cx * y + x };

    if (m_inverse)
    {
        for (std::ptrdiff_t i{ 0 }; i < h; ++i)
        {
            for (std::ptrdiff_t wt{ 0 }; wt < w; ++wt)
            {
                dst[wt] = 0x40 - src[wt];
            }

            src += overlay->mOverlayPitch;
            dst += m_size.cx;
        }
    }
    else
    {
        for (std::ptrdiff_t i{ 0 }; i < h; ++i)
        {
            std::memcpy(dst, src, w * sizeof(BYTE));
            src += overlay->mOverlayPitch;
            dst += m_size.cx;
        }
    }
    return result;
}

[[nodiscard]] GrayImage2* CClipper::PaintBannerClipper()
{
    ASSERT(m_polygon);

    const int width{ static_cast<int>(m_effect.param[2U] * m_polygon->m_target_scale_x) }; // fix me: rounding err
    const int w{ m_size.cx };
    const int h{ m_size.cy };

    GrayImage2* const result{ PaintBaseClipper() };
    if (!result)
    {
        return result;
    }

    const int da{ (64 << 8) / width };
    BYTE* am{ result->data.get() };
    for (int j{ 0 }; j < h; ++j, am += w)
    {
        int a{ 0 };
        int k{ min(width, w) };
        for (int i{ 0 }; i < k; ++i, a += da)
        {
            am[i] = (am[i] * a) >> 14;
        }
        a = 0x40 << 8;
        k = w - width;
        if (k < 0)
        {
            a -= -k * da;
            k = 0;
        }
        for (int i{ k }; i < w; ++i, a -= da)
        {
            am[i] = (am[i] * a) >> 14;
        }
    }
    return result;
}

[[nodiscard]] GrayImage2* CClipper::PaintScrollClipper()
{
    ASSERT(m_polygon);

    const int height{ static_cast<int>(m_effect.param[4U] * m_polygon->m_target_scale_y) }; // fix me: rounding err
    const int w{ m_size.cx };
    const int h{ m_size.cy };

    GrayImage2* const result{ PaintBaseClipper() };
    if (!result)
    {
        return result;
    }

    BYTE* const data{ result->data.get() };

    int da{ (64 << 8) / height };
    int a{ 0 };
    int k{ (static_cast<int>(m_effect.param[0U] * m_polygon->m_target_scale_y) >> 3) }; // fix me: rounding err
    int l{ k + height };
    if (k < 0)
    {
        a += -k * da;
        k = 0;
    }
    if (l > h)
    {
        l = h;
    }
    if (k < h)
    {
        BYTE* am{ &data[k * w] };
        std::memset(data, 0, am - data);
        for (int j{ k }; j < l; ++j, a += da)
        {
            for (int i{ 0 }; i < w; ++i, ++am)
            {
                *am = ((*am) * a) >> 14;
            }
        }
    }
    da = -(64 << 8) / height;
    a = 0x40 << 8;
    l = (static_cast<int>(m_effect.param[1U] * m_polygon->m_target_scale_y) >> 3); // fix me: rounding err
    k = l - height;
    if (k < 0)
    {
        a += -k * da;
        k = 0;
    }
    if (l > h)
    {
        l = h;
    }
    if (k < h)
    {
        BYTE* am{ &data[k * w] };
        int j{ k };
        for (; j < l; ++j, a += da)
        {
            for (int i{ 0 }; i < w; ++i, ++am)
            {
                *am = ((*am) * a) >> 14;
            }
        }
        std::memset(am, 0, (h - j) * w);
    }
    return result;
}

[[nodiscard]] GrayImage2* CClipper::Paint()
{
    GrayImage2* result{ nullptr };
    switch (m_effectType)
    {
    case -1:
        if (!m_inverse)
        {
            result = PaintSimpleClipper();
        }
        else
        {
            result = PaintBaseClipper();
        }
        break;
    case EF_BANNER:
        result = PaintBannerClipper();
        break;
    case EF_SCROLL:
        result = PaintScrollClipper();
        break;
    }
    return result;
}

void CClipper::SetEffect(const Effect& effect, const int effectType)

{
    m_effectType = effectType;
    m_effect = effect;
}

[[nodiscard]] SharedPtrGrayImage2 CClipper::GetAlphaMask(const SharedPtrCClipper& clipper)
{
    SharedPtrGrayImage2 result;
    CClipperPaintMachine paint_machine{ clipper };
    paint_machine.Paint(&result);
    return result;
}

// CLine

CLine::~CLine()

{
    // POSITION pos = GetHeadPosition();
    // while(pos) delete GetNext(pos);
}

void CLine::Compact()
{
    POSITION pos{ GetHeadPosition() };
    while (pos)
    {
        const SharedPtrCWord w{ GetNext(pos) };
        if (!w->m_fWhiteSpaceChar)
        {
            break;
        }
        m_width -= w->m_width;
        //        delete w;
        RemoveHead();
    }
    pos = GetTailPosition();
    while (pos)
    {
        const SharedPtrCWord w{ GetPrev(pos) };
        if (!w->m_fWhiteSpaceChar)
        {
            break;
        }
        m_width -= w->m_width;
        //        delete w;
        RemoveTail();
    }
    if (IsEmpty())
    {
        return;
    }
    CLine l;
    l.AddTailList(this);
    RemoveAll();
    SharedPtrCWord last;
    pos = l.GetHeadPosition();
    while (pos)
    {
        const SharedPtrCWord w{ l.GetNext(pos) };
        if (!last || !last->Append(w))
        {
            AddTail(last = w->Copy());
        }
    }
    m_ascent = m_descent = m_borderX = m_borderY = 0;
    pos = GetHeadPosition();
    while (pos)
    {
        const SharedPtrCWord w{ GetNext(pos) };
        if (m_ascent < w->m_ascent)
        {
            m_ascent = w->m_ascent;
        }
        if (m_descent < w->m_descent)
        {
            m_descent = w->m_descent;
        }
        if (m_borderX < w->m_style.get().outlineWidthX)
        {
            m_borderX = static_cast<int>((w->m_style.get().outlineWidthX + 0.5));
        }
        if (m_borderY < w->m_style.get().outlineWidthY)
        {
            m_borderY = static_cast<int>((w->m_style.get().outlineWidthY + 0.5));
        }
    }
}

[[nodiscard]] CRectCoor2 CLine::PaintAll(CompositeDrawItemList* const output, const CRectCoor2& clipRect,
                                         const CPointCoor2& margin,
                                         const SharedPtrCClipperPaintMachine& clipper, CPoint p, const CPoint& org, const int time, const int alpha)
{
    CRectCoor2 bbox{ 0, 0, 0, 0 };
    POSITION pos{ GetHeadPosition() };
    POSITION outputPos{ output->GetHeadPosition() };
    while (pos)
    {
        const SharedPtrCWord w{ GetNext(pos) };
        CompositeDrawItem& outputItem{ output->GetNext(outputPos) };
        if (w->m_fLineBreak)
        {
            return (bbox);
        } // should not happen since this class is just a line of text without any breaks
        CPointCoor2 shadowPos, outlinePos, bodyPos, org_coor2;

        const double shadowPos_x{ p.x + w->m_style.get().shadowDepthX };
        const double shadowPos_y{ p.y + w->m_style.get().shadowDepthY + m_ascent - w->m_ascent };
        outlinePos = CPoint(p.x, p.y + m_ascent - w->m_ascent);
        bodyPos = CPoint(p.x, p.y + m_ascent - w->m_ascent);

        shadowPos.x = static_cast<int>(w->m_target_scale_x * shadowPos_x + 0.5) + margin.x;
        shadowPos.y = static_cast<int>(w->m_target_scale_y * shadowPos_y + 0.5) + margin.y;
        outlinePos.x = w->m_target_scale_x * outlinePos.x + margin.x;
        outlinePos.y = w->m_target_scale_y * outlinePos.y + margin.y;
        bodyPos.x = w->m_target_scale_x * bodyPos.x + margin.x;
        bodyPos.y = w->m_target_scale_y * bodyPos.y + margin.y;
        org_coor2.x = w->m_target_scale_x * org.x + margin.x; // fix me: move it out of this loop
        org_coor2.y = w->m_target_scale_y * org.y + margin.y;

        const bool hasShadow{ (w->m_style.get().shadowDepthX != 0) || (w->m_style.get().shadowDepthY != 0) };
        const bool hasOutline{ ((w->m_style.get().outlineWidthX * w->m_target_scale_x + 0.5 >= 1.0) ||
                           (w->m_style.get().outlineWidthY * w->m_target_scale_y + 0.5 >= 1.0)) &&
                          !((w->m_ktype == 2) && (time < w->m_kstart)) };
        const bool hasBody{ true };

        SharedPtrOverlayPaintMachine shadow_pm, outline_pm, body_pm;
        CWordPaintMachine::CreatePaintMachines(w, shadowPos, outlinePos, bodyPos, org_coor2,
                                               hasShadow ? &shadow_pm : nullptr,
                                               hasOutline ? &outline_pm : nullptr,
                                               hasBody ? &body_pm : nullptr);

        // shadow
        if (hasShadow)
        {
            // NOTE: Calculation of shadow's alpha value is different from outline's and body's in the way they're rounded.
            //  Shadow is rounded to invisible while outline and body is rounded to visible.
            //  Should we change it to be consist with one rounding polocy?
            DWORD a{ 0xffU - w->m_style.get().alpha[3U] };
            if (alpha > 0)
            {
                a = MulDiv(a, 0xff - alpha, 0xff);
            }
            const COLORREF shadow{ revcolor(w->m_style.get().colors[3U]) | (a << 24) };

            std::array<DWORD, 6U> sw{ shadow, 0xFFFFFFFFU };
            sw[0U] = XySubRenderFrameCreater::GetDefaultCreater()->TransColor(sw[0U]);
            if (w->m_style.get().borderStyle == 0)
            {
                outputItem.shadow.reset(
                    DrawItem::CreateDrawItem(shadow_pm, clipRect, clipper, shadowPos.x, shadowPos.y, sw.data(),
                                             ((w->m_ktype > 0) || (w->m_style.get().alpha[0U] < 0xff)),
                                             hasOutline));
            }
            else if (w->m_style.get().borderStyle == 1)
            {
                outputItem.shadow.reset(
                    DrawItem::CreateDrawItem(shadow_pm, clipRect, clipper, shadowPos.x, shadowPos.y, sw.data(), true, false));
            }
        }
        // outline
        if (hasOutline)
        {
            DWORD aoutline{ w->m_style.get().alpha[2U] };
            if (alpha > 0)
            {
                aoutline += MulDiv(alpha, 0xff - w->m_style.get().alpha[2U], 0xff);
            }
            const COLORREF outline{ revcolor(w->m_style.get().colors[2U]) | ((0xff - aoutline) << 24) };
            std::array<DWORD, 6U> sw{ outline, 0xFFFFFFFFU };
            sw[0U] = XySubRenderFrameCreater::GetDefaultCreater()->TransColor(sw[0U]);
            if (w->m_style.get().borderStyle == 0)
            {
                outputItem.outline.reset(
                    DrawItem::CreateDrawItem(outline_pm, clipRect, clipper, outlinePos.x, outlinePos.y, sw.data(),
                                             (!w->m_style.get().alpha[0U] && !w->m_style.get().alpha[1U] && !alpha), true));
            }
            else if (w->m_style.get().borderStyle == 1)
            {
                outputItem.outline.reset(
                    DrawItem::CreateDrawItem(outline_pm, clipRect, clipper, outlinePos.x, outlinePos.y, sw.data(), true, false));
            }
        }
        // body
        if (hasBody)
        {
            // colors
            DWORD aprimary{ w->m_style.get().alpha[0U] };
            DWORD asecondary{ w->m_style.get().alpha[1U] };
            if (alpha > 0)
            {
                aprimary += MulDiv(alpha, 0xff - w->m_style.get().alpha[0U], 0xff),
                    asecondary += MulDiv(alpha, 0xff - w->m_style.get().alpha[1U], 0xff);
            }
            const COLORREF primary{ revcolor(w->m_style.get().colors[0U]) | ((0xff - aprimary) << 24) };
            const COLORREF secondary{ revcolor(w->m_style.get().colors[1U]) | ((0xff - asecondary) << 24) };
            std::array<DWORD, 6U> sw{ primary, 0, secondary };
            // karaoke
            double t{ 0 };
            if ((w->m_ktype == 0) || (w->m_ktype == 2))
            {
                t = time < w->m_kstart ? 0 : 1;
            }
            else if (w->m_ktype == 1)
            {
                if (time < w->m_kstart)
                {
                    t = 0;
                }
                else if (time < w->m_kend)
                {
                    t = 1.0 * (time - w->m_kstart) / (w->m_kend - w->m_kstart);
                    const double angle{ std::fmod(w->m_style.get().fontAngleZ, 360.0) };
                    if ((angle > 90) && (angle < 270))
                    {
                        t = 1 - t;
                        const COLORREF tmp{ sw[0U] };
                        sw[0U] = sw[2U];
                        sw[2U] = tmp;
                    }
                }
                else
                {
                    t = 1.0;
                }
            }
            if (t >= 1)
            {
                sw[1U] = 0xffffffff;
            }
            sw[3U] = static_cast<int>(((w->m_style.get().outlineWidthX + t * w->m_width) * w->m_target_scale_x)) >> 3;
            sw[4U] = sw[2U];
            sw[5U] = 0x00ffffff;
            sw[0U] = XySubRenderFrameCreater::GetDefaultCreater()->TransColor(sw[0U]);
            sw[2U] = XySubRenderFrameCreater::GetDefaultCreater()->TransColor(sw[2U]);
            sw[4U] = XySubRenderFrameCreater::GetDefaultCreater()->TransColor(sw[4U]);
            outputItem.body.reset(
                DrawItem::CreateDrawItem(body_pm, clipRect, clipper, bodyPos.x, bodyPos.y, sw.data(), true, false));
        }
        bbox |= CompositeDrawItem::GetDirtyRect(outputItem);
        p.x += w->m_width;
    }
    return (bbox);
}

void CLine::AddWord2Tail(const SharedPtrCWord words)
{
    __super::AddTail(words);
}

[[nodiscard]] bool CLine::IsEmpty()
{
    return __super::IsEmpty();
}

[[nodiscard]] int CLine::GetWordCount()
{
    return GetCount();
}

// CSubtitle

CSubtitle::CSubtitle()
{
    std::memset(m_effects.data(), 0, sizeof(Effect*) * EF_NUMBEROFEFFECTS);
    m_clipInverse = false;
    m_scalex = m_scaley = 1;
    m_fAnimated2 = false;

    m_target_scale_x = m_target_scale_y = 1.0;
    m_hard_position_level = -1;
}

CSubtitle::~CSubtitle()
{
    Empty();
}

void CSubtitle::Empty()
{
    POSITION pos{ GetHeadPosition() };
    while (pos)
    {
        delete GetNext(pos);
    }
    //    pos = m_words.GetHeadPosition();
    //    while(pos) delete m_words.GetNext(pos);
    for (int i{ 0 }; i < EF_NUMBEROFEFFECTS; ++i)
    {
        if (m_effects[i])
        {
            delete m_effects[i];
        }
    }
    std::memset(m_effects.data(), 0, sizeof(Effect*) * EF_NUMBEROFEFFECTS);
}

[[nodiscard]] int CSubtitle::GetFullWidth()
{
    int width{ 0 };
    POSITION pos{ m_words.GetHeadPosition() };
    while (pos)
    {
        width += m_words.GetNext(pos)->m_width;
    }
    return (width);
}

[[nodiscard]] int CSubtitle::GetFullLineWidth(POSITION pos)
{
    int width{ 0 };
    while (pos)
    {
        const SharedPtrCWord w{ m_words.GetNext(pos) };
        if (w->m_fLineBreak)
        {
            break;
        }
        width += w->m_width;
    }
    return (width);
}

[[nodiscard]] int CSubtitle::GetWrapWidth(POSITION pos, int maxwidth)
{
    if ((m_wrapStyle == 0) || (m_wrapStyle == 3))
    {
        if (maxwidth > 0)
        {
            const int fullwidth{ GetFullLineWidth(pos) };
            const int minwidth{ fullwidth / ((std::abs(fullwidth) / maxwidth) + 1) };
            int width{ 0 }, wordwidth{ 0 };
            while (pos && (width < minwidth))
            {
                const SharedPtrCWord w{ m_words.GetNext(pos) };
                wordwidth = w->m_width;
                if (std::abs(width + wordwidth) < std::abs(maxwidth))
                {
                    width += wordwidth;
                }
            }
            if ((m_wrapStyle == 3) && (width < fullwidth) && (fullwidth - width + wordwidth < maxwidth))
            {
                width -= wordwidth;
            }
            maxwidth = width;
        }
    }
    else if (m_wrapStyle == 1)
    {
        //      maxwidth = maxwidth;
    }
    else if (m_wrapStyle == 2)
    {
        maxwidth = INT_MAX;
    }
    return (maxwidth);
}

[[nodiscard]] CLine* CSubtitle::GetNextLine(POSITION& pos, int maxwidth)
{
    if (pos == nullptr)
    {
        return (nullptr);
    }
    CLine* const ret{ DEBUG_NEW CLine() };
    if (!ret)
    {
        return (nullptr);
    }
    ret->m_width = ret->m_ascent = ret->m_descent = ret->m_borderX = ret->m_borderY = 0;
    maxwidth = GetWrapWidth(pos, maxwidth);
    bool fEmptyLine{ true };
    while (pos)
    {
        const SharedPtrCWord w{ m_words.GetNext(pos) };
        if (ret->m_ascent < w->m_ascent)
        {
            ret->m_ascent = w->m_ascent;
        }
        if (ret->m_descent < w->m_descent)
        {
            ret->m_descent = w->m_descent;
        }
        if (ret->m_borderX < w->m_style.get().outlineWidthX)
        {
            ret->m_borderX = static_cast<int>((w->m_style.get().outlineWidthX + 0.5));
        }
        if (ret->m_borderY < w->m_style.get().outlineWidthY)
        {
            ret->m_borderY = static_cast<int>((w->m_style.get().outlineWidthY + 0.5));
        }
        if (w->m_fLineBreak)
        {
            if (fEmptyLine)
            {
                ret->m_ascent /= 2;
                ret->m_descent /= 2;
                ret->m_borderX = ret->m_borderY = 0;
            }
            ret->Compact();
            return (ret);
        }
        fEmptyLine = false;
        const bool fWSC{ w->m_fWhiteSpaceChar };
        int width{ w->m_width };
        POSITION pos2{ pos };
        while (pos2)
        {
            if ((m_words.GetAt(pos2)->m_fWhiteSpaceChar != fWSC) || m_words.GetAt(pos2)->m_fLineBreak)
            {
                break;
            }
            const SharedPtrCWord w2{ m_words.GetNext(pos2) };
            width += w2->m_width;
        }
        if (((ret->m_width += width) <= maxwidth) || ret->IsEmpty())
        {
            ret->AddWord2Tail(w);
            while (pos != pos2)
            {
                ret->AddWord2Tail(m_words.GetNext(pos));
            }
            pos = pos2;
        }
        else
        {
            if (pos)
            {
                m_words.GetPrev(pos);
            }
            else
            {
                pos = m_words.GetTailPosition();
            }
            ret->m_width -= width;
            break;
        }
    }
    ret->Compact();
    return (ret);
}

void CSubtitle::CreateClippers(CSize size1, const CSizeCoor2& size_scale_to)
{
    size1.cx >>= 3;
    size1.cy >>= 3;
    if (m_effects[EF_BANNER] && m_effects[EF_BANNER]->param[2U])
    {
        const int w{ size1.cx };
        const int h{ size1.cy };
        if (!m_pClipper)
        {
            CStringW str;
            str.Format(L"m %d %d l %d %d %d %d %d %d", 0, 0, w, 0, w, h, 0, h);
            m_pClipper.reset(DEBUG_NEW CClipper(str, size_scale_to, 1, 1, false, m_target_scale_x, m_target_scale_y));
            if (!m_pClipper)
            {
                return;
            }
        }
        m_pClipper->SetEffect(*m_effects[EF_BANNER], EF_BANNER);
    }
    else if (m_effects[EF_SCROLL] && m_effects[EF_SCROLL]->param[4U])
    {
        const int w{ size1.cx };
        const int h{ size1.cy };
        if (!m_pClipper)
        {
            CStringW str;
            str.Format(L"m %d %d l %d %d %d %d %d %d", 0, 0, w, 0, w, h, 0, h);
            m_pClipper.reset(DEBUG_NEW CClipper(str, size_scale_to, 1, 1, false, m_target_scale_x, m_target_scale_y));
            if (!m_pClipper)
            {
                return;
            }
        }
        m_pClipper->SetEffect(*m_effects[EF_SCROLL], EF_SCROLL);
    }
}

void CSubtitle::MakeLines(CSize size, CRect marginRect)
{
    CSize spaceNeeded{ 0, 0 };
    bool fFirstLine{ true };
    m_topborder = m_bottomborder = 0;
    CLine* l{ nullptr };
    POSITION pos{ m_words.GetHeadPosition() };
    while (pos)
    {
        l = GetNextLine(pos, size.cx - marginRect.left - marginRect.right);
        if (!l)
        {
            break;
        }
        if (fFirstLine)
        {
            m_topborder = l->m_borderY;
            fFirstLine = false;
        }
        spaceNeeded.cx = max(l->m_width + l->m_borderX, spaceNeeded.cx);
        spaceNeeded.cy += l->m_ascent + l->m_descent;
        AddTail(l);
    }
    if (l)
    {
        m_bottomborder = l->m_borderY;
    }
    m_rect = CRect(
        CPoint((m_scrAlignment % 3) == 1   ? marginRect.left
               : (m_scrAlignment % 3) == 2 ? (marginRect.left + (size.cx - marginRect.right) - spaceNeeded.cx + 1) / 2
                                           : (size.cx - marginRect.right - spaceNeeded.cx),
               m_scrAlignment <= 3   ? (size.cy - marginRect.bottom - spaceNeeded.cy)
               : m_scrAlignment <= 6 ? (marginRect.top + (size.cy - marginRect.bottom) - spaceNeeded.cy + 1) / 2
                                     : marginRect.top),
        spaceNeeded);
}

[[nodiscard]] POSITION CSubtitle::GetHeadLinePosition()
{
    return __super::GetHeadPosition();
}

[[nodiscard]] CLine* CSubtitle::GetNextLine(POSITION& pos)
{
    return __super::GetNext(pos);
}

// CScreenLayoutAllocator

void CScreenLayoutAllocator::Empty()
{
    m_subrects.RemoveAll();
}

void CScreenLayoutAllocator::AdvanceToSegment(const int segment, const CAtlArray<int>& sa)
{
    TRACE_RENDERER_REQUEST("Begin AdvanceToSegment. m_subrects.size:"
                           << m_subrects.GetCount() << " sa.size:" << sa.GetCount());
    POSITION pos{ m_subrects.GetHeadPosition() };
    while (pos)
    {
        const POSITION prev{ pos };
        SubRect& sr{ m_subrects.GetNext(pos) };
        bool fFound{ false };
        if (std::abs(sr.segment - segment) <= 1) // using abs() makes it possible to play the subs backwards, too :)
        {
            for (std::size_t i{ 0U }; (i < sa.GetCount()) && !fFound; ++i)
            {
                if (sa[i] == sr.entry)
                {
                    sr.segment = segment;
                    fFound = true;
                }
            }
        }
        if (!fFound)
        {
            m_subrects.RemoveAt(prev);
        }
    }
}

[[nodiscard]] CRect CScreenLayoutAllocator::AllocRect(CSubtitle* const s, const int segment, const int entry, const int layer, const int collisions)
{
    // TODO: handle collisions == 1 (reversed collisions)
    POSITION pos{ m_subrects.GetHeadPosition() };
    while (pos)
    {
        const SubRect& sr{ m_subrects.GetNext(pos) };
        if ((sr.segment == segment) && (sr.entry == entry))
        {
            return (sr.r + CRect(0, -s->m_topborder, 0, -s->m_bottomborder));
        }
    }
    CRect r{ s->m_rect + CRect(0, s->m_topborder, 0, s->m_bottomborder) };
    const bool fSearchDown{ s->m_scrAlignment > 3 };
    bool fOK;
    do
    {
        fOK = true;
        pos = m_subrects.GetHeadPosition();
        while (pos)
        {
            const SubRect& sr{ m_subrects.GetNext(pos) };
            if ((layer == sr.layer) && !(r & sr.r).IsRectEmpty())
            {
                if (fSearchDown)
                {
                    r.bottom = sr.r.bottom + r.Height();
                    r.top = sr.r.bottom;
                }
                else
                {
                    r.top = sr.r.top - r.Height();
                    r.bottom = sr.r.top;
                }
                fOK = false;
            }
        }
    } while (!fOK);
    SubRect sr;
    sr.r = r;
    sr.segment = segment;
    sr.entry = entry;
    sr.layer = layer;
    m_subrects.AddTail(sr);
    return (sr.r + CRect(0, -s->m_topborder, 0, -s->m_bottomborder));
}

// CRenderedTextSubtitle

CAtlMap<CStringW, CRenderedTextSubtitle::AssCmdType, CStringElementTraits<CStringW>> CRenderedTextSubtitle::m_cmdMap;

std::size_t CRenderedTextSubtitle::s_max_cache_size{ SIZE_MAX };

[[nodiscard]] std::size_t CRenderedTextSubtitle::SetMaxCacheSize(const std::size_t max_cache_size)
{
    s_max_cache_size = max_cache_size;
    XY_LOG_INFO("MAX_CACHE_SIZE: " << s_max_cache_size);
    return s_max_cache_size;
}

CAtlArray<AssCmdPosLevel> CRenderedTextSubtitle::m_cmd_pos_level;

CRenderedTextSubtitle::CRenderedTextSubtitle(CCritSec* const pLock)
    : CSubPicProviderImpl(pLock), m_target_scale_x(1.0), m_target_scale_y(1.0)
{
    if (m_cmdMap.IsEmpty())
    {
        InitCmdMap();
    }
    m_size = CSize(0, 0);
    if (g_hDC_refcnt == 0)
    {
        g_hDC = CreateCompatibleDC(nullptr);
        SetBkMode(g_hDC, TRANSPARENT);
        SetTextColor(g_hDC, 0xffffff);
        SetMapMode(g_hDC, MM_TEXT);
    }
    ++g_hDC_refcnt;
    m_movable = true;
}

CRenderedTextSubtitle::~CRenderedTextSubtitle()
{
    Deinit();
    --g_hDC_refcnt;
    if (g_hDC_refcnt == 0)
    {
        DeleteDC(g_hDC);
    }
}

void CRenderedTextSubtitle::InitCmdMap()
{
    if (m_cmdMap.IsEmpty())
    {
        m_cmdMap.SetAt(L"1c", CMD_1c);
        m_cmdMap.SetAt(L"2c", CMD_2c);
        m_cmdMap.SetAt(L"3c", CMD_3c);
        m_cmdMap.SetAt(L"4c", CMD_4c);
        m_cmdMap.SetAt(L"1a", CMD_1a);
        m_cmdMap.SetAt(L"2a", CMD_2a);
        m_cmdMap.SetAt(L"3a", CMD_3a);
        m_cmdMap.SetAt(L"4a", CMD_4a);
        m_cmdMap.SetAt(L"alpha", CMD_alpha);
        m_cmdMap.SetAt(L"an", CMD_an);
        m_cmdMap.SetAt(L"a", CMD_a);
        m_cmdMap.SetAt(L"blur", CMD_blur);
        m_cmdMap.SetAt(L"bord", CMD_bord);
        m_cmdMap.SetAt(L"be", CMD_be);
        m_cmdMap.SetAt(L"b", CMD_b);
        m_cmdMap.SetAt(L"clip", CMD_clip);
        m_cmdMap.SetAt(L"iclip", CMD_iclip);
        m_cmdMap.SetAt(L"c", CMD_c);
        m_cmdMap.SetAt(L"fade", CMD_fade);
        m_cmdMap.SetAt(L"fad", CMD_fad);
        m_cmdMap.SetAt(L"fax", CMD_fax);
        m_cmdMap.SetAt(L"fay", CMD_fay);
        m_cmdMap.SetAt(L"fe", CMD_fe);
        m_cmdMap.SetAt(L"fn", CMD_fn);
        m_cmdMap.SetAt(L"frx", CMD_frx);
        m_cmdMap.SetAt(L"fry", CMD_fry);
        m_cmdMap.SetAt(L"frz", CMD_frz);
        m_cmdMap.SetAt(L"fr", CMD_fr);
        m_cmdMap.SetAt(L"fscx", CMD_fscx);
        m_cmdMap.SetAt(L"fscy", CMD_fscy);
        m_cmdMap.SetAt(L"fsc", CMD_fsc);
        m_cmdMap.SetAt(L"fsp", CMD_fsp);
        m_cmdMap.SetAt(L"fs", CMD_fs);
        m_cmdMap.SetAt(L"i", CMD_i);
        m_cmdMap.SetAt(L"kt", CMD_kt);
        m_cmdMap.SetAt(L"kf", CMD_kf);
        m_cmdMap.SetAt(L"K", CMD_K);
        m_cmdMap.SetAt(L"ko", CMD_ko);
        m_cmdMap.SetAt(L"k", CMD_k);
        m_cmdMap.SetAt(L"move", CMD_move);
        m_cmdMap.SetAt(L"org", CMD_org);
        m_cmdMap.SetAt(L"pbo", CMD_pbo);
        m_cmdMap.SetAt(L"pos", CMD_pos);
        m_cmdMap.SetAt(L"p", CMD_p);
        m_cmdMap.SetAt(L"q", CMD_q);
        m_cmdMap.SetAt(L"r", CMD_r);
        m_cmdMap.SetAt(L"shad", CMD_shad);
        m_cmdMap.SetAt(L"s", CMD_s);
        m_cmdMap.SetAt(L"t", CMD_t);
        m_cmdMap.SetAt(L"u", CMD_u);
        m_cmdMap.SetAt(L"xbord", CMD_xbord);
        m_cmdMap.SetAt(L"xshad", CMD_xshad);
        m_cmdMap.SetAt(L"ybord", CMD_ybord);
        m_cmdMap.SetAt(L"yshad", CMD_yshad);
    }
    m_cmd_pos_level.SetCount(CMD_COUNT + 1);
    m_cmd_pos_level[CMD_1c] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_2c] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_3c] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_4c] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_1a] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_2a] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_3a] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_4a] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_alpha] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_an] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_a] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_blur] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_bord] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_be] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_b] = POS_LVL_NONE;

    m_cmd_pos_level[CMD_clip] = POS_LVL_HARD;
    m_cmd_pos_level[CMD_iclip] = POS_LVL_HARD;

    m_cmd_pos_level[CMD_c] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_fade] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_fad] = POS_LVL_NONE;

    m_cmd_pos_level[CMD_fax] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fay] = POS_LVL_SOFT;

    m_cmd_pos_level[CMD_fe] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_fn] = POS_LVL_NONE;

    m_cmd_pos_level[CMD_frx] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fry] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_frz] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fr] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fscx] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fscy] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fsc] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fsp] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_fs] = POS_LVL_SOFT;

    m_cmd_pos_level[CMD_i] = POS_LVL_NONE;

    m_cmd_pos_level[CMD_kt] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_kf] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_K] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_ko] = POS_LVL_SOFT;
    m_cmd_pos_level[CMD_k] = POS_LVL_SOFT;

    m_cmd_pos_level[CMD_move] = POS_LVL_HARD;
    m_cmd_pos_level[CMD_org] = POS_LVL_HARD;
    m_cmd_pos_level[CMD_pbo] = POS_LVL_HARD;
    m_cmd_pos_level[CMD_pos] = POS_LVL_HARD;
    m_cmd_pos_level[CMD_p] = POS_LVL_HARD;

    m_cmd_pos_level[CMD_q] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_r] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_shad] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_s] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_t] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_u] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_xbord] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_xshad] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_ybord] = POS_LVL_NONE;
    m_cmd_pos_level[CMD_yshad] = POS_LVL_NONE;

    m_cmd_pos_level[CMD_COUNT] = POS_LVL_NONE;
}

void CRenderedTextSubtitle::Copy(CSimpleTextSubtitle& sts)
{
    __super::Copy(sts);
    m_size = CSize(0, 0);
    if (CRenderedTextSubtitle* const pRTS{ dynamic_cast<CRenderedTextSubtitle*>(&sts) })
    {
        m_size = pRTS->m_size;
        m_text_renderer_mode = pRTS->m_text_renderer_mode;
    }
}

void CRenderedTextSubtitle::Empty()
{
    Deinit();
    __super::Empty();
}

void CRenderedTextSubtitle::OnChanged()
{
    __super::OnChanged();
    POSITION pos{ m_subtitleCacheEntry.GetHeadPosition() };
    while (pos)
    {
        const int i{ m_subtitleCacheEntry.GetNext(pos) };
        delete m_subtitleCache.GetAt(i);
        static_cast<void>(m_subtitleCache.SetAt(i, nullptr));
    }
    m_subtitleCacheEntry.RemoveAll();
    m_subtitleCache.ReleaseMemory(m_entries.GetCount());

    m_sla.Empty();
}


[[nodiscard]] bool CRenderedTextSubtitle::Init(const CRectCoor2& video_rect, const CRectCoor2& subtitle_target_rect,
                                               const SIZE& layout_size)
{
    XY_LOG_INFO(_T(""));
    Deinit();

    m_video_rect = CRect(video_rect.left * MAX_SUB_PIXEL,
                         video_rect.top * MAX_SUB_PIXEL,
                         video_rect.right * MAX_SUB_PIXEL,
                         video_rect.bottom * MAX_SUB_PIXEL);
    m_subtitle_target_rect = CRect(subtitle_target_rect.left * MAX_SUB_PIXEL, subtitle_target_rect.top * MAX_SUB_PIXEL,
                                   subtitle_target_rect.right * MAX_SUB_PIXEL, subtitle_target_rect.bottom * MAX_SUB_PIXEL);
    m_size = CSize(layout_size.cx * MAX_SUB_PIXEL, layout_size.cy * MAX_SUB_PIXEL);

    ASSERT(((layout_size.cx != 0) && (layout_size.cy != 0)));

    m_target_scale_x = video_rect.Width() * 1.0 / layout_size.cx;
    m_target_scale_y = video_rect.Height() * 1.0 / layout_size.cy;

    return (true);
}

void CRenderedTextSubtitle::SetTextRendererMode(const TextRendererMode mode)
{
    const TextRendererMode normalized{ NormalizeTextRendererMode(mode) };
    if (m_text_renderer_mode == normalized)
    {
        return;
    }
    m_text_renderer_mode = normalized;
    Deinit();
}

void CRenderedTextSubtitle::Deinit()
{
    POSITION pos{ m_subtitleCacheEntry.GetHeadPosition() };
    while (pos)
    {
        const int i{ m_subtitleCacheEntry.GetNext(pos) };
        delete m_subtitleCache.GetAt(i);
    }
    m_subtitleCache.ReleaseMemory();
    m_subtitleCacheEntry.RemoveAll();
    m_sla.Empty();

    m_video_rect.SetRectEmpty();
    m_subtitle_target_rect.SetRectEmpty();
    m_size = CSize(0, 0);

    m_target_scale_x = m_target_scale_y = 1.0;

    CacheManager::GetBitmapMruCache()->RemoveAll();

    CacheManager::GetClipperAlphaMaskMruCache()->RemoveAll();
    CacheManager::GetTextInfoCache()->RemoveAll();
    CacheManager::GetAssTagListMruCache()->RemoveAll();

    CacheManager::GetScanLineDataMruCache()->RemoveAll();
    CacheManager::GetOverlayNoOffsetMruCache()->RemoveAll();

    CacheManager::GetSubpixelVarianceCache()->RemoveAll();
    CacheManager::GetOverlayMruCache()->RemoveAll();
    CacheManager::GetOverlayNoBlurMruCache()->RemoveAll();
    CacheManager::GetScanLineData2MruCache()->RemoveAll();
    CacheManager::GetPathDataMruCache()->RemoveAll();

    // The ids generated by XyFlyWeight is ever increasing.
    // That is good for ids generated after re-init won't conflict with ids generated before re-init.
    XyFwGroupedDrawItemsHashKey::GetCacher()->RemoveAll();
}

void CRenderedTextSubtitle::ParseEffect(CSubtitle* const sub, const CStringW& str)
{
    CStringW::PCXSTR str_start{ str.GetString() };
    CStringW::PCXSTR str_end{ str.GetLength() + str_start };
    str_start = SkipWhiteSpaceLeft(str_start, str_end);

    if (!sub || (*str_start == 0))
    {
        return;
    }

    str_end = FastSkipWhiteSpaceRight(str_start, str_end);

    const WCHAR* s{ FindChar(str_start, str_end, L';') };
    if (*s == L';')
    {
        ++s;
    }

    const CStringW effect(str_start, s - str_start);
    if (!effect.CompareNoCase(L"Banner;"))
    {
        int delay, lefttoright{ 0 }, fadeawaywidth{ 0 };
        if (swscanf(s, L"%d;%d;%d", &delay, &lefttoright, &fadeawaywidth) < 1)
        {
            return;
        }
        Effect* const e{ DEBUG_NEW Effect };
        if (!e)
        {
            return;
        }
        sub->m_effects[e->type = EF_BANNER] = e;
        e->param[0U] = static_cast<int>((max(1.0 * delay / sub->m_scalex, 1)));
        e->param[1U] = lefttoright;
        e->param[2U] = static_cast<int>((sub->m_scalex * fadeawaywidth));
        sub->m_wrapStyle = 2;

        sub->m_hard_position_level = sub->m_hard_position_level > POS_LVL_NONE ? sub->m_hard_position_level : POS_LVL_NONE;
    }
    else if (!effect.CompareNoCase(L"Scroll up;") || !effect.CompareNoCase(L"Scroll down;"))
    {
        int top, bottom, delay, fadeawayheight{ 0 };
        if (swscanf(s, L"%d;%d;%d;%d", &top, &bottom, &delay, &fadeawayheight) < 3)
        {
            return;
        }
        if (top > bottom)
        {
            const int tmp{ top };
            top = bottom;
            bottom = tmp;
        }
        Effect* const e{ DEBUG_NEW Effect };
        if (!e)
        {
            return;
        }
        sub->m_effects[e->type = EF_SCROLL] = e;
        e->param[0U] = static_cast<int>((sub->m_scaley * top * MAX_SUB_PIXEL));
        e->param[1U] = static_cast<int>((sub->m_scaley * bottom * MAX_SUB_PIXEL));
        e->param[2U] = static_cast<int>((max(1.0 * delay / sub->m_scaley, 1)));
        e->param[3U] = (effect.GetLength() == 12);
        e->param[4U] = static_cast<int>((sub->m_scaley * fadeawayheight));

        sub->m_hard_position_level = POS_LVL_HARD;
    }
}

void CRenderedTextSubtitle::ParseString(CSubtitle* const sub, CStringW str, const FwSTSStyle& style)
{
    if (!sub)
    {
        return;
    }
    str.Replace(L"\\N", L"\n");
    str.Replace(L"\\n", ((sub->m_wrapStyle < 2) || (sub->m_wrapStyle == 3)) ? L" " : L"\n");
    str.Replace(L"\\h", L"\x00A0");
    for (int ite{ 0 }, j{ 0 }, len{ str.GetLength() }; j <= len; ++j)
    {
        const WCHAR c{ str[j] };
        if ((c != L'\n') && (c != L' ') && (c != 0))
        {
            continue;
        }
        if (ite < j)
        {
            if (const PCWord tmp_ptr{ DEBUG_NEW CText(style, str.Mid(ite, j - ite), m_ktype, m_kstart, m_kend, m_target_scale_x, m_target_scale_y, m_text_renderer_mode) })
            {
                const SharedPtrCWord w{ tmp_ptr };
                sub->m_words.AddTail(w);
            }
            else
            {
                /// TODO: overflow handling
            }
            m_kstart = m_kend;
        }
        if (c == L'\n')
        {
            if (const PCWord tmp_ptr{ DEBUG_NEW CText(style, CStringW(), m_ktype, m_kstart, m_kend, m_target_scale_x, m_target_scale_y, m_text_renderer_mode) })
            {
                const SharedPtrCWord w{ tmp_ptr };
                sub->m_words.AddTail(w);
            }
            else
            {
                /// TODO: overflow handling
            }
            m_kstart = m_kend;
        }
        else if (c == L' ')
        {
            if (const PCWord tmp_ptr{ DEBUG_NEW CText(style, CStringW(c), m_ktype, m_kstart, m_kend, m_target_scale_x, m_target_scale_y, m_text_renderer_mode) })
            {
                const SharedPtrCWord w{ tmp_ptr };
                sub->m_words.AddTail(w);
            }
            else
            {
                /// TODO: overflow handling
            }
            m_kstart = m_kend;
        }
        ite = j + 1;
    }
    return;
}

void CRenderedTextSubtitle::ParsePolygon(CSubtitle* const sub, const CStringW& str, const FwSTSStyle& style)
{
    if (!sub || !str.GetLength() || !m_nPolygon)
    {
        return;
    }

    if (const PCWord tmp_ptr{ DEBUG_NEW CPolygon(style, str, m_ktype, m_kstart, m_kend, sub->m_scalex / (1 << (m_nPolygon - 1)), sub->m_scaley / (1 << (m_nPolygon - 1)), m_polygonBaselineOffset, m_target_scale_x, m_target_scale_y) })
    {
        const SharedPtrCWord w{ tmp_ptr };
        /// Todo: fix me
        // if( PCWord w_cache = m_wordCache.lookup(*w) )
        //{
        //     sub->m_words.AddTail(w_cache);
        //     delete w;
        // }
        // else
        {
            sub->m_words.AddTail(w);
        }
        m_kstart = m_kend;
    }
}

[[nodiscard]] bool CRenderedTextSubtitle::ParseSSATag(AssTagList* const assTags, const CStringW& str)
{
    if (!assTags)
    {
        return (false);
    }
    for (int i{ 0 }, j; (j = str.Find(L'\\', i)) >= 0; i = j)
    {
        const POSITION pos{ assTags->AddTail() };
        AssTag& assTag{ assTags->GetAt(pos) };
        assTag.cmdType = CMD_COUNT;

        ++j;
        CStringW::PCXSTR str_start{ str.GetString() + j };
        CStringW::PCXSTR pc{ str_start };
        while (iswspace(*pc))
        {
            ++pc;
        }
        j += pc - str_start;
        str_start = pc;
        while (*pc && (*pc != L'(') && (*pc != L'\\'))
        {
            ++pc;
        }
        j += pc - str_start;
        if (pc - str_start > 0)
        {
            while (iswspace(*--pc))
            {
                ;
            }
            ++pc;
        }

        const CStringW cmd(str_start, pc - str_start);
        if (cmd.IsEmpty())
        {
            continue;
        }

        CAtlArray<CStringW>& params{ assTag.strParams };
        if (str[j] == L'(')
        {
            ++j;
            CStringW::PCXSTR argsStart{ str.GetString() + j };
            CStringW::PCXSTR argsScan{ argsStart };
            while (iswspace(*argsScan))
            {
                ++argsScan;
            }
            j += argsScan - argsStart;
            argsStart = argsScan;
            while (*argsScan && (*argsScan != L')'))
            {
                ++argsScan;
            }
            j += argsScan - argsStart;
            if (argsScan - argsStart > 0)
            {
                while (iswspace(*--argsScan))
                {
                    ;
                }
                ++argsScan;
            }

            CStringW::PCXSTR param_start{ argsStart };
            const CStringW::PCXSTR param_end{ argsScan };
            while (param_start < param_end)
            {
                param_start = SkipWhiteSpaceLeft(param_start, param_end);

                const CStringW::PCXSTR newstart{ FindChar(param_start, param_end, L',') };
                CStringW::PCXSTR newend{ FindChar(param_start, param_end, L'\\') };
                if (newstart < newend)
                {
                    if (newstart > param_start)
                    {
                        newend = FastSkipWhiteSpaceRight(param_start, newstart);
                        const CStringW s(param_start, newend - param_start);
                        if (!s.IsEmpty())
                        {
                            params.Add(s);
                        }
                    }
                    param_start = newstart + 1;
                }
                else if (param_start < param_end)
                {
                    const CStringW s(param_start, param_end - param_start);

                    params.Add(s);
                    param_start = param_end;
                }
            }
        }

        AssCmdType cmd_type{ CMD_COUNT };
        int cmd_length{ min(MAX_CMD_LENGTH, cmd.GetLength()) };
        for (; cmd_length >= MIN_CMD_LENGTH; --cmd_length)
        {
            if (m_cmdMap.Lookup(cmd.Left(cmd_length), cmd_type))
            {
                break;
            }
        }
        if (cmd_length < MIN_CMD_LENGTH)
        {
            cmd_type = CMD_COUNT;
        }
        switch (cmd_type)
        {
        case CMD_fax:
        case CMD_fay:
        case CMD_fe:
        case CMD_fn:
        case CMD_frx:
        case CMD_fry:
        case CMD_frz:
        case CMD_fr:
        case CMD_fscx:
        case CMD_fscy:
        case CMD_fsc:
        case CMD_fsp:
        case CMD_fs:
        case CMD_i:
        case CMD_kt:
        case CMD_kf:
        case CMD_K:
        case CMD_ko:
        case CMD_k:
        case CMD_pbo:
        case CMD_p:
        case CMD_q:
        case CMD_r:
        case CMD_shad:
        case CMD_s:
        case CMD_an:
        case CMD_a:
        case CMD_blur:
        case CMD_bord:
        case CMD_be:
        case CMD_b:
        case CMD_u:
        case CMD_xbord:
        case CMD_xshad:
        case CMD_ybord:
        case CMD_yshad:
            //        default:
            params.Add(cmd.Mid(cmd_length));
            break;
        case CMD_c:
        case CMD_1c:
        case CMD_2c:
        case CMD_3c:
        case CMD_4c:
        case CMD_1a:
        case CMD_2a:
        case CMD_3a:
        case CMD_4a:
        case CMD_alpha:
            params.Add(cmd.Mid(cmd_length).Trim(L"&H"));
            break;
        case CMD_clip:
        case CMD_iclip:
        case CMD_fade:
        case CMD_fad:
        case CMD_move:
        case CMD_org:
        case CMD_pos:
            break;
        case CMD_t:
            if (!params.IsEmpty() && (params.GetCount() <= 4))
            {
                static_cast<void>(ParseSSATag(&assTag.embeded, params[params.GetCount() - 1]));
            }
            break;
        case CMD_COUNT:
            break;
        }

        assTag.cmdType = cmd_type;
    }
    return (true);
}

[[nodiscard]] bool CRenderedTextSubtitle::ParseSSATag(CSubtitle* const sub, const AssTagList& assTags, STSStyle& style, const STSStyle& org, const bool fAnimate /*= false*/)
{
    if (!sub)
    {
        return (false);
    }

    POSITION pos{ assTags.GetHeadPosition() };
    while (pos)
    {
        const AssTag& assTag{ assTags.GetNext(pos) };
        const AssCmdType cmd_type{ assTag.cmdType };
        const CAtlArray<CStringW>& params{ assTag.strParams };

        sub->m_hard_position_level = sub->m_hard_position_level > m_cmd_pos_level[cmd_type] ? sub->m_hard_position_level : m_cmd_pos_level[cmd_type];
        // TODO: call ParseStyleModifier(cmd, params, ..) and move the rest there
        const CStringW& p{ params.GetCount() > 0 ? params[0U] : CStringW("") };
        switch (cmd_type)
        {
        case CMD_1c:
        case CMD_2c:
        case CMD_3c:
        case CMD_4c: {
            const int i{ cmd_type == CMD_1c ? 0 : cmd_type == CMD_2c ? 1
                                              : cmd_type == CMD_3c   ? 2
                                                                     :
                                                                     /*cmd_type==CMD_4c ?*/ 3 };
            const DWORD c{ static_cast<DWORD>(std::wcstol(p, nullptr, 16)) };
            style.colors[i] = !p.IsEmpty()
                                  ? (((static_cast<int>(CalcAnimation(c & 0x0000ff, style.colors[i] & 0x0000ff, fAnimate))) & 0x0000ff) | ((static_cast<int>(CalcAnimation(c & 0x00ff00, style.colors[i] & 0x00ff00, fAnimate))) & 0x00ff00) | ((static_cast<int>(CalcAnimation(c & 0xff0000, style.colors[i] & 0xff0000, fAnimate))) & 0xff0000))
                                  : org.colors[i];
            break;
        }
        case CMD_1a:
        case CMD_2a:
        case CMD_3a:
        case CMD_4a: {
            const int i{ cmd_type == CMD_1a ? 0 : cmd_type == CMD_2a ? 1
                                              : cmd_type == CMD_3a   ? 2
                                                                     :
                                                                     /*cmd_type==CMD_4a ?*/ 3 };
            style.alpha[i] = !p.IsEmpty()
                                 ? static_cast<BYTE>(CalcAnimation(std::wcstol(p, nullptr, 16), style.alpha[i], fAnimate))
                                 : org.alpha[i];
            break;
        }
        case CMD_alpha: {
            for (int i{ 0 }; i < 4; ++i)
            {
                style.alpha[i] = !p.IsEmpty()
                                     ? static_cast<BYTE>(CalcAnimation(std::wcstol(p, nullptr, 16), style.alpha[i], fAnimate))
                                     : org.alpha[i];
            }
            break;
        }
        case CMD_an: {
            const int n{ std::wcstol(p, nullptr, 10) };
            if (sub->m_scrAlignment < 0)
            {
                sub->m_scrAlignment = ((n > 0) && (n < 10)) ? n : org.scrAlignment;
            }
            break;
        }
        case CMD_a: {
            const int n{ std::wcstol(p, nullptr, 10) };
            if (sub->m_scrAlignment < 0)
            {
                sub->m_scrAlignment = ((n > 0) && (n < 12)) ? ((((n - 1) & 3) + 1) + ((n & 4) ? 6 : 0) + ((n & 8) ? 3 : 0)) : org.scrAlignment;
            }
            break;
        }
        case CMD_blur: {
            const double n{ CalcAnimation(wcstod(p, nullptr), style.fGaussianBlur, fAnimate) };
            style.fGaussianBlur = !p.IsEmpty()
                                      ? (n < 0 ? 0 : n)
                                      : org.fGaussianBlur;
            break;
        }
        case CMD_bord: {
            const double dst{ wcstod(p, nullptr) };
            const double nx{ CalcAnimation(dst, style.outlineWidthX, fAnimate) };
            style.outlineWidthX = !p.IsEmpty()
                                      ? (nx < 0 ? 0 : nx)
                                      : org.outlineWidthX;
            const double ny{ CalcAnimation(dst, style.outlineWidthY, fAnimate) };
            style.outlineWidthY = !p.IsEmpty()
                                      ? (ny < 0 ? 0 : ny)
                                      : org.outlineWidthY;
            break;
        }
        case CMD_be: {
            const double d{ CalcAnimation(wcstod(p, nullptr), style.fBlur, fAnimate) };
            style.fBlur = !p.IsEmpty()
                              ? d
                              : org.fBlur;
            break;
        }
        case CMD_b: {
            const int n{ std::wcstol(p, nullptr, 10) };
            style.fontWeight = !p.IsEmpty()
                                   ? (n == 0 ? FW_NORMAL : n == 1 ? FW_BOLD
                                                       : n >= 100 ? n
                                                                  : org.fontWeight)
                                   : org.fontWeight;
            break;
        }
        case CMD_clip:
        case CMD_iclip: {
            const bool invert{ (cmd_type == CMD_iclip) };
            if ((params.GetCount() == 1) && !sub->m_pClipper)
            {
                sub->m_pClipper.reset(DEBUG_NEW CClipper(params[0U],
                                                         CSize(m_video_rect.Width() >> 3, m_video_rect.Height() >> 3),
                                                         sub->m_scalex, sub->m_scaley, invert, m_target_scale_x, m_target_scale_y));
            }
            else if ((params.GetCount() == 2) && !sub->m_pClipper)
            {
                const int scale{ max(std::wcstol(p, nullptr, 10), 1) };
                sub->m_pClipper.reset(DEBUG_NEW CClipper(params[1U],
                                                         CSize(m_video_rect.Width() >> 3, m_video_rect.Height() >> 3),
                                                         sub->m_scalex / (1 << (scale - 1)), sub->m_scaley / (1 << (scale - 1)), invert, m_target_scale_x, m_target_scale_y));
            }
            else if (params.GetCount() == 4)
            {
                CRect r;
                sub->m_clipInverse = invert;
                r.SetRect(
                    wcstod(params[0U], nullptr) + 0.5,
                    wcstod(params[1U], nullptr) + 0.5,
                    wcstod(params[2U], nullptr) + 0.5,
                    wcstod(params[3U], nullptr) + 0.5);
                sub->m_clip.SetRect(
                    static_cast<int>(CalcAnimation(sub->m_scalex * r.left, sub->m_clip.left, fAnimate)),
                    static_cast<int>(CalcAnimation(sub->m_scaley * r.top, sub->m_clip.top, fAnimate)),
                    static_cast<int>(CalcAnimation(sub->m_scalex * r.right, sub->m_clip.right, fAnimate)),
                    static_cast<int>(CalcAnimation(sub->m_scaley * r.bottom, sub->m_clip.bottom, fAnimate)));
            }
            break;
        }
        case CMD_c: {
            const DWORD c{ static_cast<DWORD>(std::wcstol(p, nullptr, 16)) };
            style.colors[0U] = !p.IsEmpty()
                                   ? (((static_cast<int>(CalcAnimation(c & 0x0000ff, style.colors[0U] & 0x0000ff, fAnimate))) & 0x0000ff) | ((static_cast<int>(CalcAnimation(c & 0x00ff00, style.colors[0U] & 0x00ff00, fAnimate))) & 0x00ff00) | ((static_cast<int>(CalcAnimation(c & 0xff0000, style.colors[0U] & 0xff0000, fAnimate))) & 0xff0000))
                                   : org.colors[0U];
            break;
        }
        case CMD_fade:
        case CMD_fad: {
            sub->m_fAnimated2 = true;
            if ((params.GetCount() == 7) && !sub->m_effects[EF_FADE]) // {\fade(a1=param[0], a2=param[1], a3=param[2], t1=t[0], t2=t[1], t3=t[2], t4=t[3])
            {
                if (Effect* const e{ DEBUG_NEW Effect })
                {
                    for (int i{ 0 }; i < 3; ++i)
                    {
                        e->param[i] = std::wcstol(params[i], nullptr, 10);
                    }
                    for (int i{ 0 }; i < 4; ++i)
                    {
                        e->t[i] = std::wcstol(params[3U + i], nullptr, 10);
                    }
                    sub->m_effects[EF_FADE] = e;
                }
            }
            else if ((params.GetCount() == 2) && !sub->m_effects[EF_FADE]) // {\fad(t1=t[1], t2=t[2])
            {
                if (Effect* const e{ DEBUG_NEW Effect })
                {
                    e->param[0U] = e->param[2U] = 0xff;
                    e->param[1U] = 0x00;
                    for (int i{ 1 }; i < 3; ++i)
                    {
                        e->t[i] = std::wcstol(params[i - 1], nullptr, 10);
                    }
                    e->t[0U] = e->t[3U] = -1; // will be substituted with "start" and "end"
                    sub->m_effects[EF_FADE] = e;
                }
            }
            break;
        }
        case CMD_fax: {
            style.fontShiftX = !p.IsEmpty()
                                   ? CalcAnimation(wcstod(p, nullptr), style.fontShiftX, fAnimate)
                                   : org.fontShiftX;
            break;
        }
        case CMD_fay: {
            style.fontShiftY = !p.IsEmpty()
                                   ? CalcAnimation(wcstod(p, nullptr), style.fontShiftY, fAnimate)
                                   : org.fontShiftY;
            break;
        }
        case CMD_fe: {
            int n{ std::wcstol(p, nullptr, 10) };
            if (n < 0)
            {
                n = DEFAULT_CHARSET;
            }
            style.charSet = !p.IsEmpty()
                                ? n
                                : org.charSet;
            break;
        }
        case CMD_fn: {
            if (!p.IsEmpty() && (p != L'0'))
            {
                style.fontName = CString(p).Trim();
            }
            else
            {
                style.fontName = org.fontName;
            }
            break;
        }
        case CMD_frx: {
            style.fontAngleX = !p.IsEmpty()
                                   ? CalcAnimation(wcstod(p, nullptr), style.fontAngleX, fAnimate)
                                   : org.fontAngleX;
            break;
        }
        case CMD_fry: {
            style.fontAngleY = !p.IsEmpty()
                                   ? CalcAnimation(wcstod(p, nullptr), style.fontAngleY, fAnimate)
                                   : org.fontAngleY;
            break;
        }
        case CMD_frz:
        case CMD_fr: {
            style.fontAngleZ = !p.IsEmpty()
                                   ? CalcAnimation(wcstod(p, nullptr), style.fontAngleZ, fAnimate)
                                   : org.fontAngleZ;
            break;
        }
        case CMD_fscx: {
            const double n{ CalcAnimation(wcstod(p, nullptr), style.fontScaleX, fAnimate) };
            style.fontScaleX = !p.IsEmpty()
                                   ? ((n < 0) ? 0 : n)
                                   : org.fontScaleX;
            break;
        }
        case CMD_fscy: {
            const double n{ CalcAnimation(wcstod(p, nullptr), style.fontScaleY, fAnimate) };
            style.fontScaleY = !p.IsEmpty()
                                   ? ((n < 0) ? 0 : n)
                                   : org.fontScaleY;
            break;
        }
        case CMD_fsc: {
            style.fontScaleX = org.fontScaleX;
            style.fontScaleY = org.fontScaleY;
            break;
        }
        case CMD_fsp: {
            style.fontSpacing = !p.IsEmpty()
                                    ? CalcAnimation(wcstod(p, nullptr), style.fontSpacing, fAnimate)
                                    : org.fontSpacing;
            break;
        }
        case CMD_fs: {
            if (!p.IsEmpty())
            {
                if ((p[0U] == L'-') || (p[0U] == L'+'))
                {
                    const double n{ CalcAnimation(style.fontSize + style.fontSize * wcstod(p, nullptr) / 10, style.fontSize, fAnimate) };
                    style.fontSize = (n > 0) ? n : org.fontSize;
                }
                else
                {
                    const double n{ CalcAnimation(wcstod(p, nullptr), style.fontSize, fAnimate) };
                    style.fontSize = (n > 0) ? n : org.fontSize;
                }
            }
            else
            {
                style.fontSize = org.fontSize;
            }
            break;
        }
        case CMD_i: {
            const int n{ std::wcstol(p, nullptr, 10) };
            style.fItalic = !p.IsEmpty()
                                ? (n == 0 ? false : n == 1 ? true
                                                           : org.fItalic)
                                : org.fItalic;
            break;
        }
        case CMD_kt: {
            m_kstart = !p.IsEmpty()
                           ? wcstod(p, nullptr) * 10
                           : 0;
            m_kend = m_kstart;
            sub->m_fAnimated2 = true; // fix me: define m_fAnimated m_fAnimated2 strictly
            break;
        }
        case CMD_kf:
        case CMD_K: {
            m_ktype = 1;
            m_kstart = m_kend;
            m_kend += !p.IsEmpty()
                          ? wcstod(p, nullptr) * 10
                          : 1000;
            sub->m_fAnimated2 = true; // fix me: define m_fAnimated m_fAnimated2 strictly
            break;
        }
        case CMD_ko: {
            m_ktype = 2;
            m_kstart = m_kend;
            m_kend += !p.IsEmpty()
                          ? wcstod(p, nullptr) * 10
                          : 1000;
            sub->m_fAnimated2 = true; // fix me: define m_fAnimated m_fAnimated2 strictly
            break;
        }
        case CMD_k: {
            m_ktype = 0;
            m_kstart = m_kend;
            m_kend += !p.IsEmpty()
                          ? wcstod(p, nullptr) * 10
                          : 1000;
            sub->m_fAnimated2 = true; // fix me: define m_fAnimated m_fAnimated2 strictly
            break;
        }
        case CMD_move: // {\move(x1=param[0], y1=param[1], x2=param[2], y2=param[3][, t1=t[0], t2=t[1]])}
        {
            if (((params.GetCount() == 4) || (params.GetCount() == 6)) && !sub->m_effects[EF_MOVE])
            {
                if (Effect* const e{ DEBUG_NEW Effect })
                {
                    e->param[0U] = static_cast<int>((sub->m_scalex * wcstod(params[0U], nullptr) * MAX_SUB_PIXEL));
                    e->param[1U] = static_cast<int>((sub->m_scaley * wcstod(params[1U], nullptr) * MAX_SUB_PIXEL));
                    e->param[2U] = static_cast<int>((sub->m_scalex * wcstod(params[2U], nullptr) * MAX_SUB_PIXEL));
                    e->param[3U] = static_cast<int>((sub->m_scaley * wcstod(params[3U], nullptr) * MAX_SUB_PIXEL));
                    e->t[0U] = e->t[1U] = -1;
                    if (params.GetCount() == 6)
                    {
                        for (int i{ 0 }; i < 2; ++i)
                        {
                            e->t[i] = std::wcstol(params[4U + i], nullptr, 10);
                        }
                    }
                    sub->m_effects[EF_MOVE] = e;
                    sub->m_fAnimated2 = true;
                }
            }
            break;
        }
        case CMD_org: // {\org(x=param[0], y=param[1])}
        {
            if ((params.GetCount() == 2) && !sub->m_effects[EF_ORG])
            {
                if (Effect* const e{ DEBUG_NEW Effect })
                {
                    e->param[0U] = static_cast<int>((sub->m_scalex * wcstod(params[0U], nullptr) * MAX_SUB_PIXEL));
                    e->param[1U] = static_cast<int>((sub->m_scaley * wcstod(params[1U], nullptr) * MAX_SUB_PIXEL));
                    sub->m_effects[EF_ORG] = e;
                }
            }
            break;
        }
        case CMD_pbo: {
            m_polygonBaselineOffset = std::wcstol(p, nullptr, 10);
            break;
        }
        case CMD_pos: {
            if ((params.GetCount() == 2) && !sub->m_effects[EF_MOVE])
            {
                if (Effect* const e{ DEBUG_NEW Effect })
                {
                    e->param[0U] = e->param[2U] = static_cast<int>((sub->m_scalex * wcstod(params[0U], nullptr) * MAX_SUB_PIXEL));
                    e->param[1U] = e->param[3U] = static_cast<int>((sub->m_scaley * wcstod(params[1U], nullptr) * MAX_SUB_PIXEL));
                    e->t[0U] = e->t[1U] = 0;
                    sub->m_effects[EF_MOVE] = e;
                }
            }
            break;
        }
        case CMD_p: {
            const int n{ std::wcstol(p, nullptr, 10) };
            m_nPolygon = (n <= 0 ? 0 : n);
            break;
        }
        case CMD_q: {
            const int n{ std::wcstol(p, nullptr, 10) };
            sub->m_wrapStyle = !p.IsEmpty() && ((0 <= n) && (n <= 3))
                                   ? n
                                   : m_defaultWrapStyle;
            break;
        }
        case CMD_r: {
            STSStyle* val;
            style = (!p.IsEmpty() && m_styles.Lookup(p, val) && val) ? *val : org;
            break;
        }
        case CMD_shad: {
            const double dst{ wcstod(p, nullptr) };
            const double nx{ CalcAnimation(dst, style.shadowDepthX, fAnimate) };
            style.shadowDepthX = !p.IsEmpty()
                                     ? (nx < 0 ? 0 : nx)
                                     : org.shadowDepthX;
            const double ny{ CalcAnimation(dst, style.shadowDepthY, fAnimate) };
            style.shadowDepthY = !p.IsEmpty()
                                     ? (ny < 0 ? 0 : ny)
                                     : org.shadowDepthY;
            break;
        }
        case CMD_s: {
            const int n{ std::wcstol(p, nullptr, 10) };
            style.fStrikeOut = !p.IsEmpty()
                                   ? (n == 0 ? false : n == 1 ? true
                                                              : org.fStrikeOut)
                                   : org.fStrikeOut;
            break;
        }
        case CMD_t: // \t([<t1>,<t2>,][<accel>,]<style modifiers>)
        {
            CStringW param;
            m_animStart = m_animEnd = 0;
            m_animAccel = 1;
            if (params.GetCount() == 1)
            {
                param = params[0U];
            }
            else if (params.GetCount() == 2)
            {
                m_animAccel = wcstod(params[0U], nullptr);
                param = params[1U];
            }
            else if (params.GetCount() == 3)
            {
                m_animStart = static_cast<int>(wcstod(params[0U], nullptr));
                m_animEnd = static_cast<int>(wcstod(params[1U], nullptr));
                param = params[2U];
            }
            else if (params.GetCount() == 4)
            {
                m_animStart = std::wcstol(params[0U], nullptr, 10);
                m_animEnd = std::wcstol(params[1U], nullptr, 10);
                m_animAccel = wcstod(params[2U], nullptr);
                param = params[3U];
            }
            static_cast<void>(ParseSSATag(sub, assTag.embeded, style, org, true));
            sub->m_fAnimated = true;
            sub->m_fAnimated2 = true;
            break;
        }
        case CMD_u: {
            const int n{ std::wcstol(p, nullptr, 10) };
            style.fUnderline = !p.IsEmpty()
                                   ? (n == 0 ? false : n == 1 ? true
                                                              : org.fUnderline)
                                   : org.fUnderline;
            break;
        }
        case CMD_xbord: {
            const double dst{ wcstod(p, nullptr) };
            const double nx{ CalcAnimation(dst, style.outlineWidthX, fAnimate) };
            style.outlineWidthX = !p.IsEmpty()
                                      ? (nx < 0 ? 0 : nx)
                                      : org.outlineWidthX;
            break;
        }
        case CMD_xshad: {
            const double dst{ wcstod(p, nullptr) };
            const double nx{ CalcAnimation(dst, style.shadowDepthX, fAnimate) };
            style.shadowDepthX = !p.IsEmpty()
                                     ? nx
                                     : org.shadowDepthX;
            break;
        }
        case CMD_ybord: {
            const double dst{ wcstod(p, nullptr) };
            const double ny{ CalcAnimation(dst, style.outlineWidthY, fAnimate) };
            style.outlineWidthY = !p.IsEmpty()
                                      ? (ny < 0 ? 0 : ny)
                                      : org.outlineWidthY;
            break;
        }
        case CMD_yshad: {
            const double dst{ wcstod(p, nullptr) };
            const double ny{ CalcAnimation(dst, style.shadowDepthY, fAnimate) };
            style.shadowDepthY = !p.IsEmpty()
                                     ? ny
                                     : org.shadowDepthY;
            break;
        }
        default:
            break;
        }
    }
    return (true);
}

[[nodiscard]] bool CRenderedTextSubtitle::ParseSSATag(CSubtitle* const sub, const CStringW& str, STSStyle& style, const STSStyle& org, const bool fAnimate)
{
    if (!sub)
    {
        return (false);
    }

    SharedPtrConstAssTagList assTags;
    AssTagListMruCache* const ass_tag_cache{ CacheManager::GetAssTagListMruCache() };
    const POSITION pos{ ass_tag_cache->Lookup(str) };
    if (pos == nullptr)
    {
        AssTagList* const tmp{ DEBUG_NEW AssTagList() };
        static_cast<void>(ParseSSATag(tmp, str));
        assTags.reset(tmp);
        static_cast<void>(ass_tag_cache->UpdateCache(str, assTags));
    }
    else
    {
        assTags = ass_tag_cache->GetAt(pos);
        static_cast<void>(ass_tag_cache->UpdateCache(pos));
    }
    return ParseSSATag(sub, *assTags, style, org, fAnimate);
}

[[nodiscard]] bool CRenderedTextSubtitle::ParseHtmlTag(CSubtitle* const sub, CStringW str, STSStyle& style, STSStyle& org)
{
    if (str.Find(L"!--") == 0)
    {
        return (true);
    }
    const bool fClosing{ str[0U] == L'/' };
    str.Trim(L" /");
    int i{ str.Find(L' ') };
    if (i < 0)
    {
        i = str.GetLength();
    }
    const CStringW tag{ str.Left(i).MakeLower() };
    str = str.Mid(i).Trim();
    CAtlArray<CStringW> attribs, params;
    while ((i = str.Find(L'=')) > 0)
    {
        attribs.Add(str.Left(i).Trim().MakeLower());
        str = str.Mid(i + 1);
        for (i = 0; _istspace(str[i]); ++i)
        {
            ;
        }
        str = str.Mid(i);
        if (str[0U] == L'\"')
        {
            str = str.Mid(1);
            i = str.Find(L'\"');
        }
        else
        {
            i = str.Find(L' ');
        }
        if (i < 0)
        {
            i = str.GetLength();
        }
        params.Add(str.Left(i).Trim().MakeLower());
        str = str.Mid(i + 1);
    }
    if (tag == L"text")
    {
        ;
    }
    else if ((tag == L"b") || (tag == L"strong"))
    {
        style.fontWeight = !fClosing ? FW_BOLD : org.fontWeight;
    }
    else if ((tag == L"i") || (tag == L"em"))
    {
        style.fItalic = !fClosing ? true : org.fItalic;
    }
    else if (tag == L"u")
    {
        style.fUnderline = !fClosing ? true : org.fUnderline;
    }
    else if ((tag == L"s") || (tag == L"strike") || (tag == L"del"))
    {
        style.fStrikeOut = !fClosing ? true : org.fStrikeOut;
    }
    else if (tag == L"font")
    {
        if (!fClosing)
        {
            for (std::size_t attribIndex{ 0U }; attribIndex < attribs.GetCount(); ++attribIndex)
            {
                if (params[attribIndex].IsEmpty())
                {
                    continue;
                }
                int nColor{ -1 };
                if (attribs[attribIndex] == L"face")
                {
                    style.fontName = params[attribIndex];
                }
                else if (attribs[attribIndex] == L"size")
                {
                    if (params[attribIndex][0U] == L'+')
                    {
                        style.fontSize += std::wcstol(params[attribIndex], nullptr, 10);
                    }
                    else if (params[attribIndex][0U] == L'-')
                    {
                        style.fontSize -= std::wcstol(params[attribIndex], nullptr, 10);
                    }
                    else
                    {
                        style.fontSize = std::wcstol(params[attribIndex], nullptr, 10);
                    }
                }
                else if (attribs[attribIndex] == L"color")
                {
                    nColor = 0;
                }
                else if (attribs[attribIndex] == L"outline-color")
                {
                    nColor = 2;
                }
                else if (attribs[attribIndex] == L"outline-level")
                {
                    style.outlineWidthX = style.outlineWidthY = std::wcstol(params[attribIndex], nullptr, 10);
                }
                else if (attribs[attribIndex] == L"shadow-color")
                {
                    nColor = 3;
                }
                else if (attribs[attribIndex] == L"shadow-level")
                {
                    style.shadowDepthX = style.shadowDepthY = std::wcstol(params[attribIndex], nullptr, 10);
                }
                if ((nColor >= 0) && (nColor < 4))
                {
                    const CString key{ params[attribIndex].TrimLeft(L'#') };
                    DWORD val;
                    if (g_colors.Lookup(key, val))
                    {
                        style.colors[nColor] = val;
                    }
                    else if ((style.colors[nColor] = _tcstol(key, nullptr, 16)) == 0)
                    {
                        style.colors[nColor] = 0x00ffffff;
                    } // default is white
                    style.colors[nColor] = ((style.colors[nColor] >> 16) & 0xff) | ((style.colors[nColor] & 0xff) << 16) | (style.colors[nColor] & 0x00ff00);
                }
            }
        }
        else
        {
            style.fontName = org.fontName;
            style.fontSize = org.fontSize;
            std::memcpy(style.colors.data(), org.colors.data(), sizeof(style.colors));
        }
    }
    else if ((tag == L"k") && (attribs.GetCount() == 1) && (attribs[0U] == L"t"))
    {
        m_ktype = 1;
        m_kstart = m_kend;
        m_kend += std::wcstol(params[0U], nullptr, 10);
    }
    else
    {
        return (false);
    }
    return (true);
}

[[nodiscard]] double CRenderedTextSubtitle::CalcAnimation(double dst, const double src, const bool fAnimate)

{
    const int s{ m_animStart ? m_animStart : 0 };
    const int e{ m_animEnd ? m_animEnd : m_delay };
    if ((std::fabs(dst - src) >= 0.0001) && fAnimate)
    {
        if (m_time < s)
        {
            dst = src;
        }
        else if ((s <= m_time) && (m_time < e))
        {
            const double t{ std::pow(1.0 * (m_time - s) / (e - s), m_animAccel) };
            dst = (1 - t) * src + t * dst;
        }
        //      else dst = dst;
    }
    return (dst);
}

[[nodiscard]] CSubtitle* CRenderedTextSubtitle::GetSubtitle(const int entry)
{
    CSubtitle* sub{ m_subtitleCache.GetAt(entry) };
    if (sub)
    {
        return sub;
    }
    sub = DEBUG_NEW CSubtitle{};
    if (!sub)
    {
        return (nullptr);
    }
    CStringW str{ GetStrW(entry, true) };
    STSStyle stss, orgstss;
    static_cast<void>(GetStyle(entry, &stss));
    if ((stss.fontScaleX == stss.fontScaleY) && (m_dPARCompensation != 1.0))
    {
        switch (m_ePARCompensationType)
        {
        case EPCTUpscale:
            if (m_dPARCompensation < 1.0)
            {
                stss.fontScaleY /= m_dPARCompensation;
            }
            else
            {
                stss.fontScaleX *= m_dPARCompensation;
            }
            break;
        case EPCTDownscale:
            if (m_dPARCompensation < 1.0)
            {
                stss.fontScaleX *= m_dPARCompensation;
            }
            else
            {
                stss.fontScaleY /= m_dPARCompensation;
            }
            break;
        case EPCTAccurateSize:
            stss.fontScaleX *= m_dPARCompensation;
            break;
        case EPCTDisabled:
            break;
        }
    }
    orgstss = stss;
    sub->m_clip.SetRect(0, 0, m_size.cx >> 3, m_size.cy >> 3);
    sub->m_scrAlignment = -stss.scrAlignment;
    sub->m_wrapStyle = m_defaultWrapStyle;
    sub->m_fAnimated = false;
    sub->m_relativeTo = stss.relativeTo;
    sub->m_scalex = m_dstScreenSize.cx > 0 ? 1.0 * m_size.cx / (m_dstScreenSize.cx * MAX_SUB_PIXEL) : 1.0;
    sub->m_scaley = m_dstScreenSize.cy > 0 ? 1.0 * m_size.cy / (m_dstScreenSize.cy * MAX_SUB_PIXEL) : 1.0;

    sub->m_target_scale_x = m_target_scale_x;
    sub->m_target_scale_y = m_target_scale_y;

    m_animStart =
        m_animEnd = 0;
    m_animAccel = 1;
    m_ktype =
        m_kstart =
            m_kend = 0;
    m_nPolygon = 0;
    m_polygonBaselineOffset = 0;
    ParseEffect(sub, m_entries.GetAt(entry).effect);
    while (!str.IsEmpty())
    {
        bool fParsed{ false };
        int i;
        if ((str[0U] == L'{') && ((i = str.Find(L'}')) > 0))
        {
            fParsed = ParseSSATag(sub, str.Mid(1, i - 1), stss, orgstss);
            if (fParsed)
            {
                str = str.Mid(i + 1);
            }
        }
        else if ((str[0U] == L'<') && ((i = str.Find(L'>')) > 0))
        {
            fParsed = ParseHtmlTag(sub, str.Mid(1, i - 1), stss, orgstss);
            if (fParsed)
            {
                str = str.Mid(i + 1);
            }
        }
        if (fParsed)
        {
            i = str.FindOneOf(L"{<");
            if (i < 0)
            {
                i = str.GetLength();
            }
            if (i == 0)
            {
                continue;
            }
        }
        else
        {
            i = str.Mid(1).FindOneOf(L"{<");
            if (i < 0)
            {
                i = str.GetLength() - 1;
            }
            ++i;
        }
        STSStyle tmp{ stss };
        tmp.fontSpacing *= sub->m_scalex * 64;
        tmp.fontSize *= sub->m_scaley * 64;
        tmp.outlineWidthX *= (m_fScaledBAS ? sub->m_scalex : 1) * MAX_SUB_PIXEL;
        tmp.outlineWidthY *= (m_fScaledBAS ? sub->m_scaley : 1) * MAX_SUB_PIXEL;
        tmp.shadowDepthX *= (m_fScaledBAS ? sub->m_scalex : 1) * MAX_SUB_PIXEL;
        tmp.shadowDepthY *= (m_fScaledBAS ? sub->m_scaley : 1) * MAX_SUB_PIXEL;
        const FwSTSStyle fw_tmp{ tmp };
        if (m_nPolygon)
        {
            ParsePolygon(sub, str.Left(i), fw_tmp);
        }
        else
        {
            ParseString(sub, str.Left(i), fw_tmp);
        }
        str = str.Mid(i);
    }
    if (sub->m_effects[EF_BANNER] || sub->m_effects[EF_SCROLL])
    {
        sub->m_fAnimated2 = true;
    }
    // just a "work-around" solution... in most cases nobody will want to use \org together with moving but without rotating the subs
    if (sub->m_effects[EF_ORG] && (sub->m_effects[EF_MOVE] || sub->m_effects[EF_BANNER] || sub->m_effects[EF_SCROLL]))
    {
        sub->m_fAnimated = true;
    }
    sub->m_scrAlignment = std::abs(sub->m_scrAlignment);
    const STSEntry stse{ m_entries.GetAt(entry) };
    CRect marginRect{ stse.marginRect };
    if (marginRect.left == 0)
    {
        marginRect.left = orgstss.marginRect.get().left;
    }
    if (marginRect.top == 0)
    {
        marginRect.top = orgstss.marginRect.get().top;
    }
    if (marginRect.right == 0)
    {
        marginRect.right = orgstss.marginRect.get().right;
    }
    if (marginRect.bottom == 0)
    {
        marginRect.bottom = orgstss.marginRect.get().bottom;
    }
    marginRect.left = static_cast<int>((sub->m_scalex * marginRect.left * MAX_SUB_PIXEL));
    marginRect.top = static_cast<int>((sub->m_scaley * marginRect.top * MAX_SUB_PIXEL));
    marginRect.right = static_cast<int>((sub->m_scalex * marginRect.right * MAX_SUB_PIXEL));
    marginRect.bottom = static_cast<int>((sub->m_scaley * marginRect.bottom * MAX_SUB_PIXEL));

    sub->CreateClippers(m_size, m_video_rect.Size());
    sub->MakeLines(m_size, marginRect);
    if (!sub->m_fAnimated)
    {
        if (!m_subtitleCache.SetAt(entry, sub))
        {
            XY_LOG_FATAL("Out of Memory!");
            delete sub;
            return nullptr;
        }
        m_subtitleCacheEntry.AddTail(entry);
    }
    return (sub);
}

void CRenderedTextSubtitle::ClearUnCachedSubtitle(CSubtitle2List& sub2List)
{
    POSITION pos{ sub2List.GetHeadPosition() };
    while (pos)
    {
        const CSubtitle2& sub2{ sub2List.GetNext(pos) };
        if (sub2.s->m_fAnimated)
        {
            delete sub2.s;
        }
    }
}

void CRenderedTextSubtitle::ShrinkCache()
{
    OverlayNoBlurMruCache* const cache1{ CacheManager::GetOverlayNoBlurMruCache() };
    OverlayMruCache* const cache2{ CacheManager::GetOverlayMruCache() };
    BitmapMruCache* const cache3{ CacheManager::GetBitmapMruCache() };
    while ((g_xy_malloc_used_size > s_max_cache_size) &&
           ((cache1->GetCurItemNum() > 0) || (cache2->GetCurItemNum() > 0) || (cache3->GetCurItemNum() > 0)))
    {
        cache1->RemoveTail();
        cache2->RemoveTail();
        cache3->RemoveTail();
    }
}

//

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    CheckPointer(ppv, E_POINTER);
    *ppv = nullptr;
    return QI(IPersist)
        QI(ISubStream)
            QI(ISubPicProviderEx2)
                QI(ISubPicProvider)
                    QI(ISubPicProviderEx) __super::NonDelegatingQueryInterface(riid, ppv);
}

// ISubPicProvider

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) CRenderedTextSubtitle::GetStartPosition(const REFERENCE_TIME rt, const double fps)
{
    m_fps = fps;

    int iSegment;
    const STSSegment* const stss{ SearchSubs(rt, fps, &iSegment, nullptr) };
    if (stss == nullptr)
    {
        TRACE_PARSER("No subtitle at " << XY_LOG_VAR_2_STR(RT2MS(rt)));
        return nullptr;
    }
    return reinterpret_cast<POSITION>(static_cast<INT_PTR>(iSegment + 1));
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) CRenderedTextSubtitle::GetNext(POSITION pos)
{
    int iSegment{ static_cast<int>(reinterpret_cast<INT_PTR>(pos)) };
    const STSSegment* stss{ GetSegment(iSegment) };
    while (stss && (stss->subs.GetCount() == 0))
    {
        ++iSegment;
        stss = GetSegment(iSegment);
    }
    return (stss ? reinterpret_cast<POSITION>(static_cast<INT_PTR>(iSegment + 1)) : nullptr);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) CRenderedTextSubtitle::GetStart(POSITION pos, const double fps)
{
    return TranslateSegmentStart(static_cast<int>(reinterpret_cast<INT_PTR>(pos)) - 1, fps);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) CRenderedTextSubtitle::GetStop(POSITION pos, const double fps)
{
    return TranslateSegmentEnd(static_cast<int>(reinterpret_cast<INT_PTR>(pos)) - 1, fps);
}

//@start, @stop: -1 if segment not found; @stop may < @start if subIndex exceed uppper bound
DECLSPEC_NOTHROW STDMETHODIMP_(VOID) CRenderedTextSubtitle::GetStartStop(POSITION pos, const double fps, /*out*/ REFERENCE_TIME& start, /*out*/ REFERENCE_TIME& stop)
{
    const int iSegment{ static_cast<int>(reinterpret_cast<INT_PTR>(pos)) - 1 };
    REFERENCE_TIME tempStart, tempEnd;
    TranslateSegmentStartEnd(iSegment, fps, tempStart, tempEnd);
    start = tempStart;
    stop = tempEnd;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CRenderedTextSubtitle::IsAnimated(POSITION pos)
{
    const unsigned int iSegment{ static_cast<unsigned int>(static_cast<int>(reinterpret_cast<INT_PTR>(pos)) - 1) };
    if (iSegment < m_segments.GetCount())
    {
        return m_segments[iSegment].animated;
    }
    else
    {
        return false;
    }
    // return(true);
}

struct LSub
{
    int idx, layer, readorder;
};

[[nodiscard]] static int lscomp(const void* const ls1, const void* const ls2)

{
    int ret{ (reinterpret_cast<const LSub*>(ls1))->layer - (reinterpret_cast<const LSub*>(ls2))->layer };
    if (!ret)
    {
        ret = (reinterpret_cast<const LSub*>(ls1))->readorder - (reinterpret_cast<const LSub*>(ls2))->readorder;
    }
    return (ret);
}

[[nodiscard]] HRESULT CRenderedTextSubtitle::ParseScript(const REFERENCE_TIME rt, const double fps, CSubtitle2List* const outputSub2List)
{
    TRACE_RENDERER_REQUEST("Begin search subtitle segment");
    // fix me: check input and log error
    int segment;
    // const
    STSSegment* const stss{ SearchSubs2(rt, fps, &segment) };
    if (!stss)
    {
        return S_FALSE;
    }
    // clear any cached subs that has been passed
    {
        TRACE_RENDERER_REQUEST("Begin clear parsed subtitle cache. m_subtitleCache.size:" << m_subtitleCacheEntry.GetCount());
        POSITION pos{ m_subtitleCacheEntry.GetHeadPosition() };
        while (pos)
        {
            const POSITION pos_old{ pos };
            const int key{ m_subtitleCacheEntry.GetNext(pos) };
            const STSEntry& stse{ m_entries.GetAt(key) };
            if (stse.end <= rt)
            {
                delete m_subtitleCache.GetAt(key);
                static_cast<void>(m_subtitleCache.SetAt(key, nullptr));
                m_subtitleCacheEntry.RemoveAt(pos_old);
            }
        }
    }
    m_sla.AdvanceToSegment(segment, stss->subs);
    TRACE_RENDERER_REQUEST("Begin copy LSub. subs.size:" << stss->subs.GetCount());
    CAtlArray<LSub> subs;
    for (int i{ 0 }, j{ static_cast<int>(stss->subs.GetCount()) }; i < j; ++i)
    {
        LSub ls;
        ls.idx = stss->subs[i];
        ls.layer = m_entries.GetAt(stss->subs[i]).layer;
        ls.readorder = m_entries.GetAt(stss->subs[i]).readorder;
        subs.Add(ls);
    }
    TRACE_RENDERER_REQUEST("Begin sort LSub.");
    std::qsort(subs.GetData(), subs.GetCount(), sizeof(LSub), lscomp);
    TRACE_RENDERER_REQUEST("Begin parse subs.");
    for (int i{ 0 }, j{ static_cast<int>(subs.GetCount()) }; i < j; ++i)
    {
        const int entry{ subs[i].idx };
        const STSEntry stse{ m_entries.GetAt(entry) };
        {
            const REFERENCE_TIME start{ TranslateStart(entry, fps) };
            m_time = static_cast<int>(RT2MS(rt - start));
            m_delay = static_cast<int>(RT2MS(TranslateEnd(entry, fps) - start));
        }
        CSubtitle* const s{ GetSubtitle(entry) };
        if (!s)
        {
            continue;
        }
        stss->animated |= s->m_fAnimated2;
        CRect clipRect{ s->m_clip & CRect(0, 0, (m_size.cx >> 3), (m_size.cy >> 3)) };
        CRect r{ s->m_rect };
        const CSize spaceNeeded{ r.Size() };
        // apply the effects
        bool fPosOverride{ false }, fOrgOverride{ false };
        int alpha{ 0x00 };
        CPoint org2;
        for (int k{ 0 }; k < EF_NUMBEROFEFFECTS; ++k)
        {
            if (!s->m_effects[k])
            {
                continue;
            }
            switch (k)
            {
            case EF_MOVE: // {\move(x1=param[0], y1=param[1], x2=param[2], y2=param[3], t1=t[0], t2=t[1])}
            {
                CPoint p;
                const CPoint p1{ s->m_effects[k]->param[0U], s->m_effects[k]->param[1U] };
                const CPoint p2{ s->m_effects[k]->param[2U], s->m_effects[k]->param[3U] };
                int t1{ s->m_effects[k]->t[0U] };
                int t2{ s->m_effects[k]->t[1U] };
                if (t2 < t1)
                {
                    const int t{ t1 };
                    t1 = t2;
                    t2 = t;
                }
                if ((t1 <= 0) && (t2 <= 0))
                {
                    t1 = 0;
                    t2 = m_delay;
                }
                if (m_time <= t1)
                {
                    p = p1;
                }
                else if (p1 == p2)
                {
                    p = p1;
                }
                else if ((t1 < m_time) && (m_time < t2))
                {
                    const double t{ 1.0 * (m_time - t1) / (t2 - t1) };
                    p.x = static_cast<int>(((1 - t) * p1.x + t * p2.x));
                    p.y = static_cast<int>(((1 - t) * p1.y + t * p2.y));
                }
                else
                {
                    p = p2;
                }
                const int x{ (s->m_scrAlignment % 3) == 1 ? p.x : (s->m_scrAlignment % 3) == 0 ? p.x - spaceNeeded.cx
                                                                                         : p.x - (spaceNeeded.cx + 1) / 2 };
                const int y{ s->m_scrAlignment <= 3 ? p.y - spaceNeeded.cy : s->m_scrAlignment <= 6 ? p.y - (spaceNeeded.cy + 1) / 2
                                                                                              : p.y };
                r = CRect(CPoint(x, y), spaceNeeded);
                fPosOverride = true;
            }
            break;
            case EF_ORG: // {\org(x=param[0], y=param[1])}
            {
                org2 = CPoint(s->m_effects[k]->param[0U], s->m_effects[k]->param[1U]);
                fOrgOverride = true;
            }
            break;
            case EF_FADE: // {\fade(a1=param[0], a2=param[1], a3=param[2], t1=t[0], t2=t[1], t3=t[2], t4=t[3]) or {\fad(t1=t[1], t2=t[2])
            {
                int t1{ s->m_effects[k]->t[0U] };
                const int t2{ s->m_effects[k]->t[1U] };
                int t3{ s->m_effects[k]->t[2U] };
                int t4{ s->m_effects[k]->t[3U] };
                if ((t1 == -1) && (t4 == -1))
                {
                    t1 = 0;
                    t3 = m_delay - t3;
                    t4 = m_delay;
                }
                if (m_time < t1)
                {
                    alpha = s->m_effects[k]->param[0U];
                }
                else if ((m_time >= t1) && (m_time < t2))
                {
                    const double t{ 1.0 * (m_time - t1) / (t2 - t1) };
                    alpha = static_cast<int>((s->m_effects[k]->param[0U] * (1 - t) + s->m_effects[k]->param[1U] * t));
                }
                else if ((m_time >= t2) && (m_time < t3))
                {
                    alpha = s->m_effects[k]->param[1U];
                }
                else if ((m_time >= t3) && (m_time < t4))
                {
                    const double t{ 1.0 * (m_time - t3) / (t4 - t3) };
                    alpha = static_cast<int>((s->m_effects[k]->param[1U] * (1 - t) + s->m_effects[k]->param[2U] * t));
                }
                else if (m_time >= t4)
                {
                    alpha = s->m_effects[k]->param[2U];
                }
            }
            break;
            case EF_BANNER: // Banner;delay=param[0][;leftoright=param[1];fadeawaywidth=param[2]]
            {
                const int left{ 0 };
                const int right{ m_size.cx };
                r.left = !!s->m_effects[k]->param[1U]
                             ? (left /*marginRect.left*/ - spaceNeeded.cx) + static_cast<int>((m_time * MAX_SUB_PIXEL_F / s->m_effects[k]->param[0U]))
                             : (right /*marginRect.right*/) - static_cast<int>((m_time * MAX_SUB_PIXEL_F / s->m_effects[k]->param[0U]));
                r.right = r.left + spaceNeeded.cx;
                clipRect &= CRect(left >> 3, clipRect.top, right >> 3, clipRect.bottom);
                fPosOverride = true;
            }
            break;
            case EF_SCROLL: // Scroll up/down(toptobottom=param[3]);top=param[0];bottom=param[1];delay=param[2][;fadeawayheight=param[4]]
            {
                r.top = !!s->m_effects[k]->param[3U]
                            ? s->m_effects[k]->param[0U] + static_cast<int>((m_time * MAX_SUB_PIXEL_F / s->m_effects[k]->param[2U])) - spaceNeeded.cy
                            : s->m_effects[k]->param[1U] - static_cast<int>((m_time * MAX_SUB_PIXEL_F / s->m_effects[k]->param[2U]));
                r.bottom = r.top + spaceNeeded.cy;
                const CRect cr{ 0, (s->m_effects[k]->param[0U] + 4) >> 3, (m_size.cx >> 3), (s->m_effects[k]->param[1U] + 4) >> 3 };
                clipRect &= cr;
                fPosOverride = true;
            }
            break;
            default:
                break;
            }
        }
        if (!fPosOverride && !fOrgOverride && !s->m_fAnimated)
        {
            r = m_sla.AllocRect(s, segment, entry, stse.layer, m_collisions);
        }
        CPoint org;
        org.x = (s->m_scrAlignment % 3) == 1 ? r.left : (s->m_scrAlignment % 3) == 2 ? r.CenterPoint().x
                                                                                     : r.right;
        org.y = s->m_scrAlignment <= 3 ? r.bottom : s->m_scrAlignment <= 6 ? r.CenterPoint().y
                                                                           : r.top;
        if (!fOrgOverride)
        {
            org2 = org;
        }
        const CPoint p2{ 0, r.top };
        // Rectangles for inverse clip

        CRectCoor2 clipRect_coor2;
        clipRect_coor2.left = clipRect.left * m_target_scale_x;
        clipRect_coor2.right = clipRect.right * m_target_scale_x;
        clipRect_coor2.top = clipRect.top * m_target_scale_y;
        clipRect_coor2.bottom = clipRect.bottom * m_target_scale_y;
        outputSub2List->AddTail(CSubtitle2(s, clipRect_coor2, org, org2, p2, alpha, m_time));
    }

    return (subs.GetCount()) ? S_OK : S_FALSE;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::RenderEx(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, CAtlList<CRectCoor2>& rectList)
{
    const CSize output_size{ CSize(spd.w, spd.h) };
    const CRectCoor2 video_rect{ CRect(0, 0, spd.w, spd.h) };
    rectList.RemoveAll();
    if ((spd.vidrect.left != 0) || (spd.vidrect.top != 0) || (spd.vidrect.right != spd.w) || (spd.vidrect.bottom != spd.h))
    {
        XY_LOG_WARN("Video rectangle is different from window. But support for relative to video rectangle has been removed.");
    }

    CComPtr<IXySubRenderFrame> sub_render_frame;
    HRESULT hr{ RenderEx(&sub_render_frame, spd.type, video_rect, video_rect, output_size, rt, fps) };
    if (SUCCEEDED(hr) && sub_render_frame)
    {
        int count{ 0 };
        hr = sub_render_frame->GetBitmapCount(&count);
        if (FAILED(hr))
        {
            return hr;
        }
        int color_space;
        hr = sub_render_frame->GetXyColorSpace(&color_space);
        if (FAILED(hr))
        {
            return hr;
        }
        for (int i{ 0 }; i < count; ++i)
        {
            POINT pos;
            SIZE size;
            LPCVOID pixels;
            int pitch;
            hr = sub_render_frame->GetBitmap(i, nullptr, &pos, &size, &pixels, &pitch);
            if (FAILED(hr))
            {
                return hr;
            }
            rectList.AddTail(CRect(pos, size));
            if (color_space == XY_CS_AYUV_PLANAR)
            {
                XyPlannerFormatExtra plans;
                hr = sub_render_frame->GetBitmapExtra(i, &plans);
                if (FAILED(hr))
                {
                    return hr;
                }
                XyBitmap::AlphaBltPlannar(spd, pos, size, plans, pitch);
            }
            else
            {
                XyBitmap::AlphaBltPack(spd, pos, size, pixels, pitch);
            }
        }
    }
    return (!rectList.IsEmpty()) ? S_OK : S_FALSE;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::RenderEx(IXySubRenderFrame** subRenderFrame, const int spd_type,
                                                                            const RECT& video_rect, const RECT& subtitle_target_rect,
                                                                            const SIZE& original_video_size,
                                                                            const REFERENCE_TIME rt, const double fps)
{
    TRACE_RENDERER_REQUEST("Begin RenderEx rt" << rt);
    if (!subRenderFrame)
    {
        return S_FALSE;
    }
    *subRenderFrame = nullptr;
    CRect cvideo_rect{ video_rect };

    cvideo_rect &= subtitle_target_rect;
    if (cvideo_rect != video_rect)
    {
        XY_LOG_WARN("NOT supported yet!");
        return E_NOTIMPL;
    }

    // Consumers may report rects in window coordinates. Rendering is relative to
    // the video's top-left. Frames report consumer rects, and
    // XySubRenderFrame::GetBitmap adds the output rect's top-left back.
    const CPoint video_origin{ cvideo_rect.TopLeft() };
    const CRect render_video_rect{ cvideo_rect - video_origin };
    const CRect render_target_rect{ CRect(subtitle_target_rect) - video_origin };

    SIZE layout_size{ original_video_size };
    if ((m_layout_size.cx > 0) && (m_layout_size.cy > 0))
    {
        layout_size.cx = m_layout_size.cx;
        layout_size.cy = m_layout_size.cy;
    }

    XyColorSpace color_space{ XY_CS_ARGB };
    switch (spd_type)
    {
    case MSP_AYUV_PLANAR:
        color_space = XY_CS_AYUV_PLANAR;
        break;
    case MSP_XY_AUYV:
        color_space = XY_CS_AUYV;
        break;
    case MSP_AYUV:
        color_space = XY_CS_AYUV;
        break;
    case MSP_RGBA_F:
        color_space = XY_CS_ARGB_F;
        break;
    default:
        color_space = XY_CS_ARGB;
        break;
    }

    XySubRenderFrameCreater* const render_frame_creater{ XySubRenderFrameCreater::GetDefaultCreater() };
    static_cast<void>(render_frame_creater->SetColorSpace(color_space));

    if ((m_video_rect != CRect(render_video_rect.left * MAX_SUB_PIXEL,
                               render_video_rect.top * MAX_SUB_PIXEL,
                               render_video_rect.right * MAX_SUB_PIXEL,
                               render_video_rect.bottom * MAX_SUB_PIXEL)) ||
        (m_subtitle_target_rect != CRect(render_target_rect.left * MAX_SUB_PIXEL,
                                         render_target_rect.top * MAX_SUB_PIXEL,
                                         render_target_rect.right * MAX_SUB_PIXEL,
                                         render_target_rect.bottom * MAX_SUB_PIXEL)) ||
        (m_size != CSize(layout_size.cx * MAX_SUB_PIXEL, layout_size.cy * MAX_SUB_PIXEL)))
    {
        if (!Init(render_video_rect, render_target_rect, layout_size))
        {
            XY_LOG_FATAL("Failed to Init.");
            return E_FAIL;
        }

        static_cast<void>(render_frame_creater->SetOutputRect(video_rect));
        static_cast<void>(render_frame_creater->SetClipRect(subtitle_target_rect));
    }

    TRACE_RENDERER_REQUEST("Begin ParseScript");
    CSubtitle2List sub2List;
    const HRESULT hr{ ParseScript(rt, fps, &sub2List) };
    if (hr != S_OK)
    {
        return hr;
    }

    if (!m_simple)
    {
        bool newMovable{ true };
        POSITION pos{ sub2List.GetHeadPosition() };
        while (pos != nullptr)
        {
            const CSubtitle2& sub2{ sub2List.GetNext(pos) };
            if (sub2.s->m_hard_position_level > POS_LVL_NONE)
            {
                newMovable = false;
                break;
            }
        }
        m_movable = newMovable;
    }

    TRACE_RENDERER_REQUEST("Begin build draw item tree");
    const CRectCoor2 margin_rect{
        m_video_rect.left - m_subtitle_target_rect.left,
        m_video_rect.top - m_subtitle_target_rect.top,
        m_subtitle_target_rect.right - m_video_rect.right,
        m_subtitle_target_rect.bottom - m_video_rect.bottom
    };
    CompositeDrawItemListList compDrawItemListList;
    DoRender(m_video_rect.Size(), m_video_rect.TopLeft(), margin_rect, sub2List, &compDrawItemListList);
    ClearUnCachedSubtitle(sub2List);

    TRACE_RENDERER_REQUEST("Begin Draw");
    XySubRenderFrame* sub_render_frame;
    CompositeDrawItem::Draw(&sub_render_frame, compDrawItemListList);
    // Legacy rendering can move unpositioned lines into the target's black bars.
    sub_render_frame->m_output_rect = video_rect;
    sub_render_frame->m_clip_rect = subtitle_target_rect;
    (*subRenderFrame = sub_render_frame)->AddRef();

    ShrinkCache();

    TRACE_RENDERER_REQUEST("Finished");
    return hr;
}

void CRenderedTextSubtitle::DoRender(const SIZECoor2& output_size,
                                     const POINTCoor2& video_org,
                                     const RECTCoor2& margin_rect,
                                     const CSubtitle2List& sub2List,
                                     CompositeDrawItemListList* compDrawItemListList /*output*/)
{
    // check input and log error
    POSITION pos{ sub2List.GetHeadPosition() };
    while (pos != nullptr)
    {
        const CSubtitle2& sub2{ sub2List.GetNext(pos) };
        CompositeDrawItemList& compDrawItemList{ compDrawItemListList->GetAt(compDrawItemListList->AddTail()) };
        RenderOneSubtitle(output_size, video_org, margin_rect, sub2, &compDrawItemList);
    }
}

void CRenderedTextSubtitle::RenderOneSubtitle(const SIZECoor2& output_size,
                                              const POINTCoor2& video_org, const RECTCoor2& margin_rect,
                                              const CSubtitle2& sub2,
                                              CompositeDrawItemList* const compDrawItemList /*output*/)
{
    CSubtitle* const s{ sub2.s };
    CRect clipRect{ sub2.clipRect };
    const CPoint& org{ sub2.org };
    const CPoint& org2{ sub2.org2 };
    const CPoint& p2{ sub2.p };
    const int alpha{ sub2.alpha };
    const int time{ sub2.time };
    if (!s)
    {
        return;
    }

    CPointCoor2 margin;
    if (s->m_hard_position_level > POS_LVL_NONE)
    {
        margin = video_org;
    }
    else
    {
        // set margin to move subtitles to black bars (numpad alignment: 1-3 is the bottom row)
        switch (s->m_scrAlignment % 3)
        {
        case 1:
            margin.x = video_org.x - margin_rect.left;
            break; // move to left
        case 2:
            margin.x = video_org.x;
            break; // do not move so that it aligns with the middle of the video
        case 0:
            margin.x = video_org.x + margin_rect.right;
            break; // move to right
        }
        switch ((s->m_scrAlignment - 1) / 3)
        {
        case 0:
            margin.y = video_org.y + margin_rect.bottom;
            break; // move to bottom
        case 1:
            margin.y = video_org.y;
            break; // do not move so that it aligns with the middle of the video
        case 2:
            margin.y = video_org.y - margin_rect.top;
            break; // move to top
        }
        ASSERT(((clipRect.Width() * MAX_SUB_PIXEL == output_size.cx) &&
                ((clipRect.Height() * MAX_SUB_PIXEL == output_size.cy) ||
                 (((clipRect.Height() + 1) & ~1) * MAX_SUB_PIXEL == ((output_size.cy + 1) & ~1)))));
        // Do not assert when height is e.g. 413*8 instead of 414*8. YV12 SubSampling? FIXME to check
        // The whole target, which starts left of and above the video when it has bars there.
        clipRect.SetRect(
            (video_org.x - margin_rect.left) >> 3,
            (video_org.y - margin_rect.top) >> 3,
            (video_org.x + output_size.cx + margin_rect.right) >> 3,
            (video_org.y + output_size.cy + margin_rect.bottom) >> 3);
    }

    const SharedPtrCClipperPaintMachine clipper(DEBUG_NEW CClipperPaintMachine(s->m_pClipper));

    std::array<CRect, 4U> iclipRect{};
    iclipRect[0U] = CRect(0, 0, output_size.cx >> 3, clipRect.top);
    iclipRect[1U] = CRect(0, clipRect.top, clipRect.left, clipRect.bottom);
    iclipRect[2U] = CRect(clipRect.right, clipRect.top, output_size.cx >> 3, clipRect.bottom);
    iclipRect[3U] = CRect(0, clipRect.bottom, output_size.cx >> 3, output_size.cy >> 3);
    CRect bbox2{ 0, 0, 0, 0 };
    POSITION pos{ s->GetHeadLinePosition() };
    CPoint p{ p2 };
    while (pos)
    {
        CLine* const l{ s->GetNextLine(pos) };
        p.x = (s->m_scrAlignment % 3) == 1 ? org.x : (s->m_scrAlignment % 3) == 0 ? org.x - l->m_width
                                                                                  : org.x - (l->m_width / 2);

        CompositeDrawItemList tmpCompDrawItemList;
        if (s->m_clipInverse)
        {
            CompositeDrawItemList tmp1, tmp2, tmp3, tmp4;
            for (int i{ 0 }; i < l->GetWordCount(); ++i)
            {
                tmp1.AddTail();
                tmp2.AddTail();
                tmp3.AddTail();
                tmp4.AddTail();
            }
            bbox2 |= l->PaintAll(&tmp1, iclipRect[0U], margin, clipper, p, org2, time, alpha);
            bbox2 |= l->PaintAll(&tmp2, iclipRect[1U], margin, clipper, p, org2, time, alpha);
            bbox2 |= l->PaintAll(&tmp3, iclipRect[2U], margin, clipper, p, org2, time, alpha);
            bbox2 |= l->PaintAll(&tmp4, iclipRect[3U], margin, clipper, p, org2, time, alpha);
            tmpCompDrawItemList.AddTailList(&tmp1);
            tmpCompDrawItemList.AddTailList(&tmp2);
            tmpCompDrawItemList.AddTailList(&tmp3);
            tmpCompDrawItemList.AddTailList(&tmp4);
        }
        else
        {
            for (int i{ 0 }; i < l->GetWordCount(); ++i)
            {
                tmpCompDrawItemList.AddTail();
            }
            bbox2 |= l->PaintAll(&tmpCompDrawItemList, clipRect, margin, clipper, p, org2, time, alpha);
        }
        compDrawItemList->AddTailList(&tmpCompDrawItemList);
        p.y += l->m_ascent + l->m_descent;
    }
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECTCoor2& bbox)
{
    CAtlList<CRect> rectList;
    const HRESULT result{ RenderEx(spd, rt, fps, rectList) };
    POSITION pos{ rectList.GetHeadPosition() };
    CRect bbox2{ 0, 0, 0, 0 };
    while (pos != nullptr)
    {
        bbox2 |= rectList.GetNext(pos);
    }
    bbox = bbox2;
    return result;
}

// IPersist

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::GetClassID(CLSID* pClassID)
{
    return pClassID ? *pClassID = __uuidof(this), S_OK : E_POINTER;
}

// ISubStream

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) CRenderedTextSubtitle::GetStreamCount()
{
    return m_samiClasses.empty() ? 1 : static_cast<int>(m_samiClasses.size());
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::GetStreamInfo(const int iStream, WCHAR** ppName, LCID* pLCID)
{
    if ((iStream < 0) || (iStream >= GetStreamCount()))
    {
        return E_INVALIDARG;
    }
    if (ppName)
    {
        CStringW name(m_name);
        if (m_samiClasses.size() > 1)
        {
            name += L" [" + m_samiClasses[static_cast<std::size_t>(iStream)] + L"]";
        }
        *ppName = reinterpret_cast<WCHAR*>(CoTaskMemAlloc((name.GetLength() + 1) * sizeof(WCHAR)));
        if (!(*ppName))
        {
            return E_OUTOFMEMORY;
        }
        std::wcscpy(*ppName, name);
    }
    if (pLCID)
    {
        *pLCID = 0; // TODO
    }
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) CRenderedTextSubtitle::GetStream()
{
    return m_samiStream;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::SetStream(const int iStream)
{
    if ((iStream < 0) || (iStream >= GetStreamCount()))
    {
        return E_INVALIDARG;
    }
    if (iStream != m_samiStream)
    {
        CAutoLock lock(m_pLock);
        m_samiStream = iStream;
        CreateSegments();
    }
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::Reload()
{
    CFileStatus s;
    if (!CFile::GetStatus(m_path, s))
    {
        return E_FAIL;
    }
    const CStringW selected{ m_samiClasses.empty() ? CStringW() : m_samiClasses[static_cast<std::size_t>(m_samiStream)] };
    if (m_path.IsEmpty() || !Open(m_path, DEFAULT_CHARSET))
    {
        return E_FAIL;
    }
    const auto it{ std::find(m_samiClasses.begin(), m_samiClasses.end(), selected) };
    return it == m_samiClasses.end() ? S_OK : SetStream(static_cast<int>(it - m_samiClasses.begin()));
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CRenderedTextSubtitle::IsColorTypeSupported(const int type)

{
    return (type == MSP_AYUV_PLANAR) ||
           (type == MSP_AYUV) ||
           (type == MSP_XY_AUYV) ||
           (type == MSP_RGBA);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CRenderedTextSubtitle::IsMovable()

{
    return m_movable;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CRenderedTextSubtitle::IsSimple()

{
    return m_simple;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::Lock()
{
    return CSubPicProviderImpl::Lock();
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CRenderedTextSubtitle::Unlock()
{
    return CSubPicProviderImpl::Unlock();
}
