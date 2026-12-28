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

#include "stdafx.h"
#include <mmintrin.h>
#include "BaseVideoFilter.h"
#include "MediaSideData.h"
#include "..\..\..\dsutil\DSUtil.h"
#include "..\..\..\dsutil\MediaTypes.h"

#pragma warning(push)
#pragma warning(disable : 4995)

#include <initguid.h>
#include "..\..\..\..\include\moreuuids.h"
#include <algorithm>
#include "xy_logger.h"
#include <array>

#pragma warning(pop)

namespace
{
    constexpr DWORD kControlFlagsMask{
        AMCONTROL_USED | AMCONTROL_PAD_TO_4x3 | AMCONTROL_PAD_TO_16x9 | AMCONTROL_COLORINFO_PRESENT
    };
    constexpr DWORD kColorInfoPresentMask{ AMCONTROL_COLORINFO_PRESENT };
    constexpr DWORD kChromaSubsamplingMask{ 0x00000f00U };
    constexpr DWORD kTransferMatrixMask{ 0x00038000U };
    constexpr DWORD kRgbColorInfoMask{
        0x00007000 | 0x003c0000 | 0x07c00000 | 0xf8000000
    };

    [[nodiscard]] const VIDEOINFOHEADER2* GetVideoInfoHeader2(const CMediaType& mt)
    {
        if ((mt.formattype != FORMAT_VideoInfo2) || (mt.FormatLength() < sizeof(VIDEOINFOHEADER2)) || (mt.Format() == nullptr))
        {
            return nullptr;
        }
        return reinterpret_cast<const VIDEOINFOHEADER2*>(mt.Format());
    }

    [[nodiscard]] bool IsPlanar422(const GUID& subtype)
    {
        return (subtype == MEDIASUBTYPE_P210) || (subtype == MEDIASUBTYPE_P216);
    }

    [[nodiscard]] bool IsPacked444(const GUID& subtype)
    {
        return (subtype == MEDIASUBTYPE_Y410) || (subtype == MEDIASUBTYPE_Y416);
    }

    [[nodiscard]] bool IsHighDepthYuv(const GUID& subtype)
    {
        return (subtype == MEDIASUBTYPE_P010) || (subtype == MEDIASUBTYPE_P016) || (IsPlanar422(subtype)) || (IsPacked444(subtype));
    }

    // These formats have a fixed number of bytes per pixel, including chroma.
    // Verify renderer-proposed types as well as decoder input before copying rows.
    [[nodiscard]] bool ValidHighDepthLayout(const CMediaType& mt, const LONG capacity = LONG_MAX)
    {
        if ((!IsPlanar422(mt.subtype)) && (!IsPacked444(mt.subtype)))
        {
            return true;
        }
        if ((GetVideoInfoHeader2(mt) == nullptr) && ((mt.formattype != FORMAT_VideoInfo) || (mt.Format() == nullptr) || (mt.FormatLength() < sizeof(VIDEOINFOHEADER))))
        {
            return false;
        }

        BITMAPINFOHEADER bmi;
        if (!ExtractBIH(&mt, &bmi))
        {
            return false;
        }
        const int bytes{ (mt.subtype == MEDIASUBTYPE_Y416) ? 8 : 4 };
        const LONGLONG height{ std::abs(static_cast<LONGLONG>(bmi.biHeight)) };
        if ((bmi.biWidth <= 0) || (height == 0) || (bmi.biCompression != mt.subtype.Data1) || (bmi.biBitCount != (bytes * 8)) || ((IsPlanar422(mt.subtype)) && ((bmi.biWidth & 1) != 0)) || (bmi.biWidth > (capacity / bytes / height)))
        {
            return false;
        }

        return (bmi.biSizeImage == 0U) || (bmi.biSizeImage >= static_cast<DWORD>(bmi.biWidth * height * bytes));
    }

    [[nodiscard]] bool IsYuvSubtype(const GUID& subtype)
    {
        return IsHighDepthYuv(subtype) || (subtype == MEDIASUBTYPE_NV12) || (subtype == MEDIASUBTYPE_NV21) || (subtype == MEDIASUBTYPE_YV12) || (subtype == MEDIASUBTYPE_YV16) || (subtype == MEDIASUBTYPE_YV24) || (subtype == MEDIASUBTYPE_I420) || (subtype == MEDIASUBTYPE_IYUV) || (subtype == MEDIASUBTYPE_YUY2) || (subtype == MEDIASUBTYPE_AYUV);
    }

    [[nodiscard]] DWORD ColorControlFlagsForOutput(const CMediaType& input, const CMediaType& output)
    {
        const VIDEOINFOHEADER2* const input_vih2{ GetVideoInfoHeader2(input) };
        const VIDEOINFOHEADER2* const output_vih2{ GetVideoInfoHeader2(output) };
        if ((input_vih2 == nullptr) || (output_vih2 == nullptr) || ((input_vih2->dwControlFlags & AMCONTROL_USED) == 0U))
        {
            return 0U;
        }

        const DWORD input_flags{ input_vih2->dwControlFlags };
        const DWORD output_flags{ input_flags & kControlFlagsMask };
        const bool has_color_info{ (input_flags & kColorInfoPresentMask) != 0U };
        if (!has_color_info)
        {
            return output_flags;
        }

        if (input.subtype == output.subtype)
        {
            return output_flags | (input_flags & 0xffffff00);
        }

        if (IsYuvSubtype(input.subtype) && IsYuvSubtype(output.subtype))
        {
            return output_flags | (input_flags & 0xffffff00 & ~kChromaSubsamplingMask);
        }

        if (!IsYuvSubtype(output.subtype))
        {
            return output_flags | (input_flags & 0xffffff00 & ~kTransferMatrixMask & ~kChromaSubsamplingMask & kRgbColorInfoMask);
        }

        return output_flags;
    }
}

std::array<const GUID*, 19U> InputFmts{
    &MEDIASUBTYPE_P010,
    &MEDIASUBTYPE_P016,
    &MEDIASUBTYPE_P210,
    &MEDIASUBTYPE_P216,
    &MEDIASUBTYPE_NV12,
    &MEDIASUBTYPE_NV21,
    &MEDIASUBTYPE_YV12,
    &MEDIASUBTYPE_I420,
    &MEDIASUBTYPE_YV16,
    &MEDIASUBTYPE_YV24,
    &MEDIASUBTYPE_IYUV,
    &MEDIASUBTYPE_YUY2,
    &MEDIASUBTYPE_AYUV,
    &MEDIASUBTYPE_ARGB32,
    &MEDIASUBTYPE_RGB32,
    &MEDIASUBTYPE_RGB24,
    &MEDIASUBTYPE_RGB565,
    //&MEDIASUBTYPE_RGB555
    // Format IDs are persisted in Colors. Append new entries in both tables.
    &MEDIASUBTYPE_Y410,
    &MEDIASUBTYPE_Y416,
};

const std::array<OutputFormatBase, 23U> OutputFmts{{
    {   &MEDIASUBTYPE_P210, 2, 32,       '012P' },
    {   &MEDIASUBTYPE_P216, 2, 32,       '612P' },
    {   &MEDIASUBTYPE_P010, 2, 24,       '010P' },
    {   &MEDIASUBTYPE_P016, 2, 24,       '610P' },
    {   &MEDIASUBTYPE_NV12, 2, 12,       '21VN' },
    {   &MEDIASUBTYPE_NV21, 2, 12,       '12VN' },
    {   &MEDIASUBTYPE_YV12, 3, 12,       '21VY' },
    {   &MEDIASUBTYPE_YV12, 3, 16,       '61VY' },
    {   &MEDIASUBTYPE_YV12, 3, 24,       '42VY' },
    {   &MEDIASUBTYPE_I420, 3, 12,       '024I' },
    {   &MEDIASUBTYPE_IYUV, 3, 12,       'VUYI' },
    {   &MEDIASUBTYPE_YUY2, 1, 16,       '2YUY' },
    {   &MEDIASUBTYPE_AYUV, 1, 32,       'VUYA' },
    { &MEDIASUBTYPE_ARGB32, 1, 32,       BI_RGB },
    {  &MEDIASUBTYPE_RGB32, 1, 32,       BI_RGB },
    {  &MEDIASUBTYPE_RGB24, 1, 24,       BI_RGB },
    { &MEDIASUBTYPE_RGB565, 1, 16,       BI_RGB },
    //{&MEDIASUBTYPE_RGB555, 1, 16, BI_RGB},
    { &MEDIASUBTYPE_ARGB32, 1, 32, BI_BITFIELDS },
    {  &MEDIASUBTYPE_RGB32, 1, 32, BI_BITFIELDS },
    {  &MEDIASUBTYPE_RGB24, 1, 24, BI_BITFIELDS },
    { &MEDIASUBTYPE_RGB565, 1, 16, BI_BITFIELDS },
    //{&MEDIASUBTYPE_RGB555, 1, 16, BI_BITFIELDS},
    {   &MEDIASUBTYPE_Y410, 1, 32,       '014Y' },
    {   &MEDIASUBTYPE_Y416, 1, 64,       '614Y' },
}};

// fixme: use the same function for by input and output
[[nodiscard]] CString OutputFmt2String(const OutputFormatBase& fmt)
{
    CString ret{ CString(GuidNames[*fmt.subtype]) };
    if (!ret.Left(13).CompareNoCase(_T("MEDIASUBTYPE_")))
    {
        ret = ret.Mid(13);
    }
    if (fmt.biCompression == BI_BITFIELDS)
    {
        ret += _T(" BITF");
    }
    if (*fmt.subtype == MEDIASUBTYPE_I420)
    {
        ret = _T("I420");
    } // FIXME
    else if (*fmt.subtype == MEDIASUBTYPE_NV21)
    {
        ret = _T("NV21");
    } // FIXME
    return (ret);
}

[[nodiscard]] CString GetColorSpaceName(const ColorSpaceId colorSpace, const ColorSpaceDir inputOrOutput)
{
    if (inputOrOutput == INPUT_COLOR_SPACE)
    {
        return Subtype2String(*InputFmts[colorSpace]);
    }
    else
    {
        return OutputFmt2String(OutputFmts[colorSpace]);
    }
}

[[nodiscard]] UINT GetOutputColorSpaceNumber()
{
    return static_cast<UINT>(OutputFmts.size());
}

[[nodiscard]] UINT GetInputColorSpaceNumber()
{
    return static_cast<UINT>(InputFmts.size());
}

[[nodiscard]] ColorSpaceId Subtype2OutputColorSpaceId(const GUID& subtype, const ColorSpaceId startId /*=0 */)
{
    ColorSpaceId i{ startId };
    const int num{ static_cast<int>(GetOutputColorSpaceNumber()) };
    for (i = startId; i < num; ++i)
    {
        if (*(OutputFmts[i].subtype) == subtype)
        {
            break;
        }
    }
    return i < num ? i : -1;
}

//
// CBaseVideoFilter
//

CBaseVideoFilter::CBaseVideoFilter(TCHAR* const pName, const LPUNKNOWN lpunk, HRESULT* phr, REFCLSID clsid, const long cBuffers)
    : CTransformFilter(pName, lpunk, clsid), m_cBuffers(cBuffers), m_donot_follow_upstream_preferred_order(false), m_checkColorInfo(false), m_inputFmtCount(-1), m_outputFmtCount(-1)
{
    if (phr)
    {
        *phr = S_OK;
    }
    HRESULT hr{ S_OK };
    m_pInput = new CBaseVideoInputPin(NAME("CBaseVideoInputPin"), this, &hr, L"Video");
    if (!m_pInput)
    {
        if (phr)
        {
            *phr = E_OUTOFMEMORY;
        }
        return;
    }
    if (FAILED(hr))
    {
        if (phr)
        {
            *phr = hr;
        }
        return;
    }
    m_pOutput = new CBaseVideoOutputPin(NAME("CBaseVideoOutputPin"), this, &hr, L"Output");
    if (!m_pOutput)
    {
        delete m_pInput, m_pInput = nullptr;
        if (phr)
        {
            *phr = E_OUTOFMEMORY;
        }
        return;
    }
    if (FAILED(hr))
    {
        delete m_pInput, m_pInput = nullptr;
        if (phr)
        {
            *phr = hr;
        }
        return;
    }

    m_wout = m_win = m_w = 0;
    m_hout = m_hin = m_h = 0;
    m_arxout = m_arxin = m_arx = 0;
    m_aryout = m_aryin = m_ary = 0;
}

CBaseVideoFilter::~CBaseVideoFilter()

{
}

[[nodiscard]] int CBaseVideoFilter::GetPinCount()
{
    return 2;
}

[[nodiscard]] CBasePin* CBaseVideoFilter::GetPin(const int n)
{
    switch (n)
    {
    case 0:
        return m_pInput;
    case 1:
        return m_pOutput;
    }
    return nullptr;
}

[[nodiscard]] HRESULT CBaseVideoFilter::Receive(IMediaSample* pIn)
{
#ifndef _WIN64
    // TODOX64 : fixme!
    _mm_empty(); // just for safety
#endif

    CAutoLock cAutoLock(&m_csReceive);

    HRESULT hr;

    AM_SAMPLE2_PROPERTIES* const pProps{ m_pInput->SampleProps() };
    if (pProps->dwStreamId != AM_STREAM_MEDIA)
    {
        return m_pOutput->Deliver(pIn);
    }

    AM_MEDIA_TYPE* pmt;
    if (SUCCEEDED(pIn->GetMediaType(&pmt)) && pmt)
    {
        const CMediaType mt(*pmt);
        m_pInput->SetMediaType(&mt);
        DeleteMediaType(pmt);
    }

    if (FAILED(hr = Transform(pIn)))
    {
        return hr;
    }

    return S_OK;
}

[[nodiscard]] HRESULT CBaseVideoFilter::GetDeliveryBuffer(const int w, const int h, IMediaSample** ppOut)
{
    CheckPointer(ppOut, E_POINTER);

    HRESULT hr;

    if (FAILED(hr = ReconnectOutput(w, h)))
    {
        return hr;
    }

    if (FAILED(hr = m_pOutput->GetDeliveryBuffer(ppOut, nullptr, nullptr, 0)))
    {
        return hr;
    }

    AM_MEDIA_TYPE* pmt;
    if (SUCCEEDED((*ppOut)->GetMediaType(&pmt)) && pmt)
    {
        const CMediaType mt{ *pmt };
        if (!ValidHighDepthLayout(mt, (*ppOut)->GetSize()))
        {
            DeleteMediaType(pmt);
            return VFW_E_BUFFER_OVERFLOW;
        }
        m_pOutput->SetMediaType(&mt);
        DeleteMediaType(pmt);
    }
    else if (!ValidHighDepthLayout(m_pOutput->CurrentMediaType(), (*ppOut)->GetSize()))
    {
        return VFW_E_BUFFER_OVERFLOW;
    }

    if (m_checkColorInfo)
    {
        hr = UpdateColorInfo(*ppOut);
        if (FAILED(hr))
        {
            return hr;
        }
        m_checkColorInfo = false;
    }

    (*ppOut)->SetDiscontinuity(FALSE);
    (*ppOut)->SetSyncPoint(TRUE);

    // FIXME: hell knows why but without this the overlay mixer starts very skippy
    // (don't enable this for other renderers, the old for example will go crazy if you do)
    if (GetCLSID(m_pOutput->GetConnected()) == CLSID_OverlayMixer)
    {
        (*ppOut)->SetDiscontinuity(TRUE);
    }

    return S_OK;
}

[[nodiscard]] HRESULT CBaseVideoFilter::UpdateColorInfo(IMediaSample* sample)
{
    const CMediaType& input{ m_pInput->CurrentMediaType() };
    const CMediaType& output{ m_pOutput->CurrentMediaType() };
    const VIDEOINFOHEADER2* const header{ GetVideoInfoHeader2(output) };
    if ((header == nullptr) || (GetVideoInfoHeader2(input) == nullptr))
    {
        return S_OK;
    }

    const DWORD flags{ ColorControlFlagsForOutput(input, output) };
    if (header->dwControlFlags == flags)
    {
        return S_OK;
    }

    // Color changes do not alter the buffer layout. Send the new type on the
    // first affected sample, keeping the negotiated type if the renderer declines.
    CMediaType updated;
    HRESULT hr{ updated.Set(output) };
    if (FAILED(hr))
    {
        return hr;
    }
    reinterpret_cast<VIDEOINFOHEADER2*>(updated.Format())->dwControlFlags = flags;
    hr = m_pOutput->GetConnected()->QueryAccept(&updated);
    if (hr != S_OK)
    {
        XY_LOG_DEBUG("Renderer declined VideoInfo2 color change: " << hr);
        return S_FALSE;
    }

    hr = sample->SetMediaType(&updated);
    if (FAILED(hr))
    {
        return hr;
    }
    return m_pOutput->SetMediaType(&updated);
}

[[nodiscard]] HRESULT CBaseVideoFilter::ReconnectOutput(const int w, const int h)
{
    CMediaType& mt{ m_pOutput->CurrentMediaType() };

    [[maybe_unused]] HRESULT hr{ S_OK };

    if ((w != m_w) || (h != m_h) || (static_cast<DWORD>(w) != m_wout) || (static_cast<DWORD>(h) != m_hout) || (static_cast<DWORD>(m_arx) != m_arxout) || (static_cast<DWORD>(m_ary) != m_aryout))
    {
        if (GetCLSID(m_pOutput->GetConnected()) == CLSID_VideoRenderer)
        {
            NotifyEvent(EC_ERRORABORT, 0, 0);
            return E_FAIL;
        }

        BITMAPINFOHEADER* bmi{ nullptr };

        if (mt.formattype == FORMAT_VideoInfo)
        {
            VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(mt.Format()) };
            SetRect(&vih->rcSource, 0, 0, w, h);
            SetRect(&vih->rcTarget, 0, 0, w, h);
            bmi = &vih->bmiHeader;
            bmi->biXPelsPerMeter = w * m_ary;
            bmi->biYPelsPerMeter = h * m_arx;
        }
        else if (mt.formattype == FORMAT_VideoInfo2)
        {
            VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(mt.Format()) };
            SetRect(&vih->rcSource, 0, 0, w, h);
            SetRect(&vih->rcTarget, 0, 0, w, h);
            bmi = &vih->bmiHeader;
            vih->dwPictAspectRatioX = m_arx;
            vih->dwPictAspectRatioY = m_ary;
        }

        bmi->biWidth = w;
        bmi->biHeight = h;
        bmi->biSizeImage = static_cast<DWORD>((static_cast<LONGLONG>(w) * h * bmi->biBitCount) >> 3);

        hr = m_pOutput->GetConnected()->QueryAccept(&mt);
        ASSERT(SUCCEEDED(hr)); // should better not fail, after all "mt" is the current media type, just with a different resolution
        HRESULT hr1{ 0 }, hr2{ 0 };
        CComPtr<IMediaSample> pOut;
        if (SUCCEEDED(hr1 = m_pOutput->GetConnected()->ReceiveConnection(m_pOutput, &mt)) && SUCCEEDED(hr2 = m_pOutput->GetDeliveryBuffer(&pOut, nullptr, nullptr, 0)))
        {
            AM_MEDIA_TYPE* pmt;
            if (SUCCEEDED(pOut->GetMediaType(&pmt)) && pmt)
            {
                const CMediaType sampleType{ *pmt };
                m_pOutput->SetMediaType(&sampleType);
                DeleteMediaType(pmt);
            }
            else // stupid overlay mixer won't let us know the new pitch...
            {
                const long size{ pOut->GetSize() };
                bmi->biWidth = size / std::abs(bmi->biHeight) * 8 / bmi->biBitCount;
            }
        }
        else
        {
            return E_FAIL;
        }

        m_w = w;
        m_h = h;
        m_wout = m_w;
        m_hout = m_h;
        m_arxout = m_arx;
        m_aryout = m_ary;

        // some renderers don't send this
        NotifyEvent(EC_VIDEO_SIZE_CHANGED, MAKELPARAM(m_w, m_h), 0);

        return S_OK;
    }

    return S_FALSE;
}

[[nodiscard]] HRESULT CBaseVideoFilter::CopyBuffer(BYTE* const pOut, BYTE* const pIn, const int w, const int h, const int pitchIn, const GUID& subtype, const bool fInterlaced)
{
    const int abs_h{ std::abs(h) };
    std::array<BYTE*, 3U> pInYUV{ pIn, pIn + pitchIn * abs_h, pIn + pitchIn * abs_h + (pitchIn >> 1) * (abs_h >> 1) };
    return CopyBuffer(pOut, pInYUV.data(), w, h, pitchIn, subtype, fInterlaced);
}

[[nodiscard]] HRESULT CBaseVideoFilter::CopyBuffer(BYTE* pOut, BYTE** const ppIn, const int w, int h, int pitchIn, const GUID& subtype, const bool fInterlaced)
{
    BITMAPINFOHEADER bihOut;
    static_cast<void>(ExtractBIH(&m_pOutput->CurrentMediaType(), &bihOut));

    int pitchOut{ 0 };

    if ((bihOut.biCompression == BI_RGB) || (bihOut.biCompression == BI_BITFIELDS))
    {
        pitchOut = bihOut.biWidth * bihOut.biBitCount >> 3;

        if (bihOut.biHeight > 0)
        {
            if (h < 0)
            {
                h = -h; // bottom-up source into bottom-up output: rows already in place
            }
            else
            {
                pOut += pitchOut * (h - 1);
                pitchOut = -pitchOut;
            }
        }
    }
    if (bihOut.biCompression == 'VUYA')
    {
        pitchOut = bihOut.biWidth * bihOut.biBitCount >> 3;
    }
    if (h < 0)
    {
        h = -h;
        ppIn[0U] += pitchIn * (h - 1);

        if ((subtype == MEDIASUBTYPE_I420) || (subtype == MEDIASUBTYPE_IYUV) || (subtype == MEDIASUBTYPE_YV12))
        {
            ppIn[1U] += (pitchIn >> 1) * ((h >> 1) - 1);
            ppIn[2U] += (pitchIn >> 1) * ((h >> 1) - 1);
        }
        else if (subtype == MEDIASUBTYPE_YV16)
        {
            ppIn[1U] += (pitchIn >> 1) * (h - 1);
            ppIn[2U] += (pitchIn >> 1) * (h - 1);
        }
        else if (subtype == MEDIASUBTYPE_YV24)
        {
            ppIn[1U] += pitchIn * (h - 1);
            ppIn[2U] += pitchIn * (h - 1);
        }
        else if ((subtype == MEDIASUBTYPE_P010) || (subtype == MEDIASUBTYPE_P016) || (subtype == MEDIASUBTYPE_NV12) || (subtype == MEDIASUBTYPE_NV21))
        {
            ppIn[1U] += pitchIn * ((h >> 1) - 1);
        }
        else if ((subtype == MEDIASUBTYPE_P210) || (subtype == MEDIASUBTYPE_P216))
        {
            ppIn[1U] += pitchIn * (h - 1);
        }
        pitchIn = -pitchIn;
    }

    if (IsPacked444(subtype))
    {
        BITMAPINFOHEADER out;
        if ((!ExtractBIH(&m_pOutput->CurrentMediaType(), &out)) || (out.biCompression != subtype.Data1) || (out.biWidth < w) || (std::abs(out.biHeight) != h))
        {
            return VFW_E_TYPE_NOT_ACCEPTED;
        }
        const int bytes{ (subtype == MEDIASUBTYPE_Y416) ? 8 : 4 };
        const int packedPitchOut{ out.biWidth * bytes };
        BYTE* src{ ppIn[0U] };
        for (int y{ 0 }; y < h; ++y, src += pitchIn)
        {
            std::memcpy(pOut + y * packedPitchOut, src, static_cast<std::size_t>(w) * static_cast<std::size_t>(bytes));
        }
        return S_OK;
    }

    if ((subtype == MEDIASUBTYPE_I420) || (subtype == MEDIASUBTYPE_IYUV) || (subtype == MEDIASUBTYPE_YV12))
    {
        BYTE* const pIn{ ppIn[0U] };
        BYTE* pInU{ ppIn[1U] };
        BYTE* pInV{ ppIn[2U] };

        if (subtype == MEDIASUBTYPE_YV12)
        {
            BYTE* const tmp{ pInU };
            pInU = pInV;
            pInV = tmp;
        }

        BYTE* pOutU{ pOut + bihOut.biWidth * h };
        BYTE* pOutV{ pOut + bihOut.biWidth * h * 5U / 4U };

        if (bihOut.biCompression == '21VY')
        {
            BYTE* const tmp{ pOutU };
            pOutU = pOutV;
            pOutV = tmp;
        }

        ASSERT(w <= std::abs(pitchIn));

        if (bihOut.biCompression == '2YUY')
        {
            if (!fInterlaced)
            {
                static_cast<void>(BitBltFromI420ToYUY2(w, h, pOut, bihOut.biWidth * 2, pIn, pInU, pInV, pitchIn));
            }
            else
            {
                static_cast<void>(BitBltFromI420ToYUY2Interlaced(w, h, pOut, bihOut.biWidth * 2, pIn, pInU, pInV, pitchIn));
            }
        }
        else if ((bihOut.biCompression == '024I') || (bihOut.biCompression == 'VUYI') || (bihOut.biCompression == '21VY'))
        {
            static_cast<void>(BitBltFromI420ToI420(w, h, pOut, pOutU, pOutV, bihOut.biWidth, pIn, pInU, pInV, pitchIn));
        }
        else if ((bihOut.biCompression == BI_RGB) || (bihOut.biCompression == BI_BITFIELDS))
        {
            if (!BitBltFromI420ToRGB(w, h, pOut, pitchOut, bihOut.biBitCount, pIn, pInU, pInV, pitchIn))
            {
                for (int y{ 0 }; y < h; ++y, pOut += pitchOut)
                {
                    std::memset(pOut, 0, pitchOut);
                }
            }
        }
    }
    else if ((subtype == MEDIASUBTYPE_P010) || (subtype == MEDIASUBTYPE_P016))
    {
        if (bihOut.biCompression != subtype.Data1)
        {
            return VFW_E_TYPE_NOT_ACCEPTED;
        }
        static_cast<void>(BitBltFromP010ToP010(w, h, pOut, bihOut.biWidth * 2, ppIn[0U], pitchIn));
    }
    else if ((subtype == MEDIASUBTYPE_P210) || (subtype == MEDIASUBTYPE_P216))
    {
        if (bihOut.biCompression != subtype.Data1)
        {
            return VFW_E_TYPE_NOT_ACCEPTED;
        }
        static_cast<void>(BitBltFromP210ToP210(w, h, pOut, bihOut.biWidth * 2, ppIn[0U], pitchIn));
    }
    else if ((subtype == MEDIASUBTYPE_NV12) || (subtype == MEDIASUBTYPE_NV21))
    {
        if (bihOut.biCompression != subtype.Data1)
        {
            return VFW_E_TYPE_NOT_ACCEPTED;
        }
        static_cast<void>(BitBltFromNV12ToNV12(w, h, pOut, bihOut.biWidth, ppIn[0U], pitchIn));
    }
    else if (subtype == MEDIASUBTYPE_YUY2)
    {
        if (bihOut.biCompression == '2YUY')
        {
            static_cast<void>(BitBltFromYUY2ToYUY2(w, h, pOut, bihOut.biWidth * 2, ppIn[0U], pitchIn));
        }
        else if ((bihOut.biCompression == BI_RGB) || (bihOut.biCompression == BI_BITFIELDS))
        {
            if (!BitBltFromYUY2ToRGB(w, h, pOut, pitchOut, bihOut.biBitCount, ppIn[0U], pitchIn))
            {
                for (int y{ 0 }; y < h; ++y, pOut += pitchOut)
                {
                    std::memset(pOut, 0, pitchOut);
                }
            }
        }
    }
    else if ((subtype == MEDIASUBTYPE_ARGB32) || (subtype == MEDIASUBTYPE_RGB32) || (subtype == MEDIASUBTYPE_RGB24) || (subtype == MEDIASUBTYPE_RGB565) || (subtype == MEDIASUBTYPE_AYUV))
    {
        const int sbpp{ (subtype == MEDIASUBTYPE_ARGB32) || (subtype == MEDIASUBTYPE_RGB32) || (subtype == MEDIASUBTYPE_AYUV) ? 32 : subtype == MEDIASUBTYPE_RGB24 ? 24
                                                                                                                           : subtype == MEDIASUBTYPE_RGB565  ? 16
                                                                                                                                                             : 0 };

        if (bihOut.biCompression == '2YUY')
        {
            // TODO
            // BitBltFromRGBToYUY2();
        }
        else if ((bihOut.biCompression == BI_RGB) || (bihOut.biCompression == BI_BITFIELDS) ||
                 (bihOut.biCompression == 'VUYA'))
        {
            if (!BitBltFromRGBToRGB(w, h, pOut, pitchOut, bihOut.biBitCount, ppIn[0U], pitchIn, sbpp))
            {
                for (int y{ 0 }; y < h; ++y, pOut += pitchOut)
                {
                    std::memset(pOut, 0, pitchOut);
                }
            }
        }
    }
    else
    {
        return VFW_E_TYPE_NOT_ACCEPTED;
    }

    return S_OK;
}

[[nodiscard]] HRESULT CBaseVideoFilter::CheckInputType(const CMediaType* mtIn)
{
    BITMAPINFOHEADER bih;
    static_cast<void>(ExtractBIH(mtIn, &bih));

    return (mtIn->majortype == MEDIATYPE_Video) && (GetInputSubtypePosition(mtIn->subtype) != -1) && ((mtIn->formattype == FORMAT_VideoInfo) || (mtIn->formattype == FORMAT_VideoInfo2)) && (bih.biWidth > 0) && (bih.biHeight != 0) && (ValidHighDepthLayout(*mtIn))
               ? S_OK
               : VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CBaseVideoFilter::CheckTransform(const CMediaType* mtIn, const CMediaType* mtOut)
{
    if ((GetInputSubtypePosition(mtIn->subtype) < 0) || (GetOutputSubtypePosition(mtOut->subtype) < 0) || (!ValidHighDepthLayout(*mtIn)) || (!ValidHighDepthLayout(*mtOut)))
    {
        return VFW_E_TYPE_NOT_ACCEPTED;
    }
    bool can_transform{ true };
    if ((mtIn->subtype == MEDIASUBTYPE_YV12) || (mtIn->subtype == MEDIASUBTYPE_I420) || (mtIn->subtype == MEDIASUBTYPE_IYUV))
    {
        if ((mtOut->subtype != MEDIASUBTYPE_YV12) && (mtOut->subtype != MEDIASUBTYPE_I420) && (mtOut->subtype != MEDIASUBTYPE_IYUV) && (mtOut->subtype != MEDIASUBTYPE_YUY2) && (mtOut->subtype != MEDIASUBTYPE_ARGB32) && (mtOut->subtype != MEDIASUBTYPE_RGB32) && (mtOut->subtype != MEDIASUBTYPE_RGB24) && (mtOut->subtype != MEDIASUBTYPE_RGB565))
        {
            can_transform = false;
        }
    }
    else if (mtIn->subtype == MEDIASUBTYPE_YUY2)
    {
        if ((mtOut->subtype != MEDIASUBTYPE_YUY2) && (mtOut->subtype != MEDIASUBTYPE_ARGB32) && (mtOut->subtype != MEDIASUBTYPE_RGB32) && (mtOut->subtype != MEDIASUBTYPE_RGB24) && (mtOut->subtype != MEDIASUBTYPE_RGB565))
        {
            can_transform = false;
        }
    }
    else if ((mtIn->subtype == MEDIASUBTYPE_ARGB32) || (mtIn->subtype == MEDIASUBTYPE_RGB32) || (mtIn->subtype == MEDIASUBTYPE_RGB24) || (mtIn->subtype == MEDIASUBTYPE_RGB565))
    {
        if ((mtOut->subtype != MEDIASUBTYPE_ARGB32) && (mtOut->subtype != MEDIASUBTYPE_RGB32) && (mtOut->subtype != MEDIASUBTYPE_RGB24) && (mtOut->subtype != MEDIASUBTYPE_RGB565))
        {
            can_transform = false;
        }
    }
    else
    {
        can_transform = ((mtOut->subtype == mtIn->subtype) == TRUE);
    }
    if (can_transform)
    {
        return S_OK;
    }
    return VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CBaseVideoFilter::CheckReconnect(const CMediaType* const mtIn, const CMediaType* const mtOut)
{
    bool can_reconnect{ false };
    CMediaType desiredMt;
    int position{ 0 };
    HRESULT hr;

    position = GetOutputSubtypePosition(mtOut->subtype);
    if (position >= 0)
    {
        hr = GetMediaType(position, &desiredMt);
        if (hr != S_OK)
        {
            XY_LOG_ERROR(_T("Unexpected error when GetMediaType.") << XY_LOG_VAR_2_STR(position));
        }
        else
        {
            hr = CheckTransform(&desiredMt, mtOut);
            if (hr != S_OK)
            {
                XY_LOG_DEBUG(_T("Transform not accept.") << XY_LOG_VAR_2_STR(GuidNames[desiredMt.subtype])
                                                         << XY_LOG_VAR_2_STR(GuidNames[mtOut->subtype]));
            }
            else
            {
                hr = m_pInput->GetConnected()->QueryAccept(&desiredMt);
                if (hr != S_OK)
                {
                    XY_LOG_DEBUG(_T("Upstream not accept.") << XY_LOG_VAR_2_STR(GuidNames[desiredMt.subtype]));
                }
                else
                {
                    can_reconnect = true;
                }
            }
        }
    }

    if (can_reconnect)
    {
        return S_OK;
    }
    return VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CBaseVideoFilter::CheckOutputType(const CMediaType& mtOut)
{
    int wout{ 0 }, hout{ 0 }, arxout{ 0 }, aryout{ 0 };
    const CMediaType& mt{ m_pOutput->CurrentMediaType() };
    return ExtractDim(&mtOut, wout, hout, arxout, aryout) && (m_h == std::abs(static_cast<int>(hout))) && (mtOut.subtype != MEDIASUBTYPE_ARGB32) && (mtOut.subtype == mt.subtype) && (GetOutputSubtypePosition(mtOut.subtype) != -1)
               ? S_OK
               : VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CBaseVideoFilter::DecideBufferSize(IMemAllocator* pAllocator, ALLOCATOR_PROPERTIES* pProperties)
{
    if (m_pInput->IsConnected() == FALSE)
    {
        return E_UNEXPECTED;
    }

    BITMAPINFOHEADER bih;
    static_cast<void>(ExtractBIH(&m_pOutput->CurrentMediaType(), &bih));

    pProperties->cBuffers = m_cBuffers;
    pProperties->cbBuffer = bih.biSizeImage;
    pProperties->cbAlign = 1;
    pProperties->cbPrefix = 0;

    HRESULT hr;
    ALLOCATOR_PROPERTIES Actual;
    if (FAILED(hr = pAllocator->SetProperties(pProperties, &Actual)))
    {
        return hr;
    }

    return (pProperties->cBuffers > Actual.cBuffers) || (pProperties->cbBuffer > Actual.cbBuffer)
               ? E_FAIL
               : NOERROR;
}

[[nodiscard]] HRESULT CBaseVideoFilter::GetMediaType(int iPosition, CMediaType* pmt)
{
    if (m_outputFmtCount < 0)
    {
        InitOutputColorSpaces();
    }
    if (m_pInput->IsConnected() == FALSE)
    {
        return E_UNEXPECTED;
    }

    // this will make sure we won't connect to the old renderer in dvd mode
    // that renderer can't switch the format dynamically

    bool fFoundDVDNavigator{ false };
    CComPtr<IBaseFilter> pBF{ this };
    CComPtr<IPin> pPin{ m_pInput };
    for (; !fFoundDVDNavigator && (pBF = GetUpStreamFilter(pBF, pPin)); pPin = GetFirstPin(pBF))
    {
        fFoundDVDNavigator = ((GetCLSID(pBF) == CLSID_DVDNavigator) == TRUE);
    }

    if (fFoundDVDNavigator || (m_pInput->CurrentMediaType().formattype == FORMAT_VideoInfo2))
    {
        iPosition = iPosition * 2;
    }

    //

    if (iPosition < 0)
    {
        return E_INVALIDARG;
    }
    if (iPosition >= 2 * m_outputFmtCount)
    {
        return VFW_S_NO_MORE_ITEMS;
    }

    pmt->majortype = MEDIATYPE_Video;
    pmt->subtype = *m_outputFmt[iPosition / 2]->subtype;

    int w{ static_cast<int>(m_win) }, h{ static_cast<int>(m_hin) }, arx{ static_cast<int>(m_arxin) }, ary{ static_cast<int>(m_aryin) };
    GetOutputSize(w, h, arx, ary);

    BITMAPINFOHEADER bihOut;
    std::memset(&bihOut, 0, sizeof(bihOut));
    bihOut.biSize = sizeof(bihOut);
    bihOut.biWidth = w;
    bihOut.biHeight = h;
    bihOut.biPlanes = m_outputFmt[iPosition / 2]->biPlanes;
    bihOut.biBitCount = m_outputFmt[iPosition / 2]->biBitCount;
    bihOut.biCompression = m_outputFmt[iPosition / 2]->biCompression;
    bihOut.biSizeImage = w * h * bihOut.biBitCount >> 3;

    if (iPosition & 1)
    {
        pmt->formattype = FORMAT_VideoInfo;
        VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(pmt->AllocFormatBuffer(sizeof(VIDEOINFOHEADER))) };
        std::memset(vih, 0, sizeof(VIDEOINFOHEADER));
        vih->bmiHeader = bihOut;
        vih->bmiHeader.biXPelsPerMeter = vih->bmiHeader.biWidth * ary;
        vih->bmiHeader.biYPelsPerMeter = vih->bmiHeader.biHeight * arx;
    }
    else
    {
        pmt->formattype = FORMAT_VideoInfo2;
        VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(pmt->AllocFormatBuffer(sizeof(VIDEOINFOHEADER2))) };
        std::memset(vih, 0, sizeof(VIDEOINFOHEADER2));
        vih->bmiHeader = bihOut;
        vih->dwPictAspectRatioX = arx;
        vih->dwPictAspectRatioY = ary;
        if (IsVideoInterlaced())
        {
            vih->dwInterlaceFlags = AMINTERLACE_IsInterlaced;
        }
    }

    const CMediaType& mt{ m_pInput->CurrentMediaType() };

    // these fields have the same field offset in all four structs
    (reinterpret_cast<VIDEOINFOHEADER*>(pmt->Format()))->AvgTimePerFrame = (reinterpret_cast<VIDEOINFOHEADER*>(mt.Format()))->AvgTimePerFrame;
    (reinterpret_cast<VIDEOINFOHEADER*>(pmt->Format()))->dwBitRate = (reinterpret_cast<VIDEOINFOHEADER*>(mt.Format()))->dwBitRate;
    (reinterpret_cast<VIDEOINFOHEADER*>(pmt->Format()))->dwBitErrorRate = (reinterpret_cast<VIDEOINFOHEADER*>(mt.Format()))->dwBitErrorRate;
    if ((pmt->formattype == FORMAT_VideoInfo2) && (mt.formattype == FORMAT_VideoInfo2))
    {
        reinterpret_cast<VIDEOINFOHEADER2*>(pmt->Format())->dwControlFlags =
            ColorControlFlagsForOutput(mt, *pmt);
    }

    CorrectMediaType(pmt);

    return S_OK;
}

[[nodiscard]] int CBaseVideoFilter::GetInputSubtypePosition(const GUID& subtype)
{
    if (m_inputFmtCount < 0)
    {
        InitInputColorSpaces();
    }

    int i{ 0 };
    for (i = 0; i < m_inputFmtCount; ++i)
    {
        if (*m_inputFmt[i] == subtype)
        {
            break;
        }
    }
    return i < m_inputFmtCount ? i : -1;
}

[[nodiscard]] int CBaseVideoFilter::GetOutputSubtypePosition(const GUID& subtype, const int startPos /*=0*/)
{
    if (m_outputFmtCount < 0)
    {
        InitOutputColorSpaces();
    }
    int i{ startPos };
    for (i = startPos; i < m_outputFmtCount; ++i)
    {
        if (*(m_outputFmt[i]->subtype) == subtype)
        {
            break;
        }
    }
    return i < m_outputFmtCount ? i : -1;
}

[[nodiscard]] HRESULT CBaseVideoFilter::SetMediaType(const PIN_DIRECTION dir, const CMediaType* pmt)
{
    if (dir == PINDIR_INPUT)
    {
        m_w = m_h = m_arx = m_ary = 0;
        static_cast<void>(ExtractDim(pmt, m_w, m_h, m_arx, m_ary));
        m_win = m_w;
        m_hin = m_h;
        m_arxin = m_arx;
        m_aryin = m_ary;
        GetOutputSize(m_w, m_h, m_arx, m_ary);

        DWORD a{ static_cast<DWORD>(m_arx) }, b{ static_cast<DWORD>(m_ary) };
        while (a)
        {
            const int tmp{ static_cast<int>(a) };
            a = b % tmp;
            b = tmp;
        }
        if (b)
        {
            m_arx /= b, m_ary /= b;
        }
    }
    else if (dir == PINDIR_OUTPUT)
    {
        int wout{ 0 }, hout{ 0 }, arxout{ 0 }, aryout{ 0 };
        static_cast<void>(ExtractDim(pmt, wout, hout, arxout, aryout));
        if ((m_w == wout) && (m_h == hout) && (m_arx == arxout) && (m_ary == aryout))
        {
            m_wout = wout;
            m_hout = hout;
            m_arxout = arxout;
            m_aryout = aryout;
        }
    }

    m_checkColorInfo = true;
    return __super::SetMediaType(dir, pmt);
}

void CBaseVideoFilter::InitInputColorSpaces()
{
    std::array<ColorSpaceId, MAX_COLOR_SPACE_NUM> preferredOrder{};
    UINT count{ 0U };
    GetInputColorspaces(preferredOrder.data(), &count);
    m_inputFmtCount = count;
    for (UINT i{ 0U }; i < count; ++i)
    {
        m_inputFmt[i] = InputFmts[preferredOrder[i]];
    }
}

void CBaseVideoFilter::InitOutputColorSpaces()
{
    std::array<ColorSpaceId, MAX_COLOR_SPACE_NUM> preferredOrder{};
    UINT count{ 0U };
    GetOutputColorspaces(preferredOrder.data(), &count);
    if (CombineOutputPriority(preferredOrder.data(), &count) == S_OK)
    {
        // log
    }
    m_outputFmtCount = count;
    XY_LOG_DEBUG(XY_LOG_VAR_2_STR(m_outputFmtCount));
    for (UINT i{ 0U }; i < count; ++i)
    {
        m_outputFmt[i] = OutputFmts.data() + preferredOrder[i];
        XY_LOG_DEBUG(i << " " << CStringA(OutputFmt2String(*m_outputFmt[i])));
    }
}

void CBaseVideoFilter::GetInputColorspaces(ColorSpaceId* preferredOrder, UINT* count)
{
    *count = GetInputColorSpaceNumber();
    for (UINT i{ 0U }; i < *count; ++i)
    {
        preferredOrder[i] = i;
    }
}

void CBaseVideoFilter::GetOutputColorspaces(ColorSpaceId* preferredOrder, UINT* count)
{
    *count = GetOutputColorSpaceNumber();
    for (UINT i{ 0U }; i < *count; ++i)
    {
        preferredOrder[i] = i;
    }
}

[[nodiscard]] HRESULT CBaseVideoFilter::GetUpstreamOutputPriority(int* const priorities, const UINT count)
{
    std::memset(priorities, 0, count * sizeof(priorities[0U]));

    if (!m_pInput->IsConnected())
    {
        return VFW_E_ALREADY_CONNECTED;
    }

    int priority{ static_cast<int>(count) };
    CComPtr<IEnumMediaTypes> pEnumMediaTypes{ nullptr };
    HRESULT hr;
    hr = m_pInput->GetConnected()->EnumMediaTypes(&pEnumMediaTypes);
    if (FAILED(hr))
    {
        return hr;
    }
    ASSERT(pEnumMediaTypes);

    hr = pEnumMediaTypes->Reset();
    if (FAILED(hr))
    {
        return hr;
    }
    CMediaType* pMediaType{ nullptr };
    ULONG ulMediaCount{ 0U };

    // attempt to remember a specific error code if there is one
    HRESULT hrFailure{ S_OK };

    for (;;)
    {

        /* Retrieve the next media type NOTE each time round the loop the
           enumerator interface will allocate another AM_MEDIA_TYPE structure
           If we are successful then we copy it into our output object, if
           not then we must delete the memory allocated before returning */

        hr = pEnumMediaTypes->Next(1, reinterpret_cast<AM_MEDIA_TYPE**>(&pMediaType), &ulMediaCount);
        if (hr != S_OK)
        {
            if (S_OK == hrFailure)
            {
                hrFailure = VFW_E_NO_ACCEPTABLE_TYPES;
            }
            return hrFailure;
        }
        ASSERT(ulMediaCount == 1);
        ASSERT(pMediaType);

        ColorSpaceId pos{ Subtype2OutputColorSpaceId(pMediaType->subtype, 0) };
        while ((pos >= 0) && (static_cast<UINT>(pos) < count))
        {
            priorities[pos] = priority;
            --priority;
            pos = Subtype2OutputColorSpaceId(pMediaType->subtype, pos + 1);
        }

        DeleteMediaType(pMediaType);
    }
    return S_OK;
}

[[nodiscard]] HRESULT CBaseVideoFilter::CombineOutputPriority(ColorSpaceId* const preferredOrder, UINT* count)
{
    std::array<int, MAX_COLOR_SPACE_NUM> priorities1{};
    const UINT total_count{ GetOutputColorSpaceNumber() };

    if (GetUpstreamOutputPriority(priorities1.data(), total_count) == VFW_E_ALREADY_CONNECTED)
    {
        return VFW_E_ALREADY_CONNECTED;
    }
    if (!m_donot_follow_upstream_preferred_order)
    {
        for (UINT i{ 0U }; i < *count; ++i)
        {
            const int c{ static_cast<int>(preferredOrder[i]) };
            priorities1[c] = (priorities1[c] << 16) + c;
        }
        std::sort(priorities1.data(), priorities1.data() + total_count);
        int i{ static_cast<int>(total_count - 1) };
        for (; i >= 0; --i)
        {
            if (priorities1[i] >= (1 << 16)) // enabled
            {
                preferredOrder[total_count - 1 - i] = (priorities1[i] & 0xffff);
            }
            else
            {
                break;
            }
        }
        *count = total_count - 1 - i;
    }
    else
    {
        int j{ 0 };
        for (UINT i{ 0U }; i < *count; ++i)
        {
            const int c{ static_cast<int>(preferredOrder[i]) };
            if (priorities1[c] > 0)
            {
                preferredOrder[j++] = c;
            }
        }
        *count = j;
    }
    return S_OK;
}

//
// CBaseVideoInputAllocator
//

CBaseVideoInputAllocator::CBaseVideoInputAllocator(HRESULT* phr)
    : CMemAllocator(NAME("CBaseVideoInputAllocator"), nullptr, phr)
{
    if (phr)
    {
        *phr = S_OK;
    }
}

[[nodiscard]] HRESULT CBaseVideoInputAllocator::Alloc()
{
    CAutoLock lock{ this };

    HRESULT hr{ CBaseAllocator::Alloc() };
    if (FAILED(hr))
    {
        return hr;
    }

    if (hr == S_FALSE)
    {
        ASSERT(m_pBuffer);
        return S_OK;
    }

    if (m_pBuffer != nullptr)
    {
        ReallyFree();
    }

    LONG aligned_size{ m_lSize + m_lPrefix };
    if (m_lAlignment > 1)
    {
        const LONG remainder{ aligned_size % m_lAlignment };
        if (remainder != 0)
        {
            aligned_size += m_lAlignment - remainder;
        }
    }

    ASSERT(aligned_size % m_lAlignment == 0);
    m_pBuffer = static_cast<PBYTE>(VirtualAlloc(
        nullptr,
        static_cast<SIZE_T>(m_lCount) * static_cast<SIZE_T>(aligned_size),
        MEM_COMMIT,
        PAGE_READWRITE));
    if (m_pBuffer == nullptr)
    {
        return E_OUTOFMEMORY;
    }

    LPBYTE next_buffer{ m_pBuffer };
    ASSERT(m_lAllocated == 0);
    for (; m_lAllocated < m_lCount; ++m_lAllocated, next_buffer += aligned_size)
    {
        CMediaSample* const sample{ CreateMediaSampleWithSideData(
            NAME("CBaseVideoInputAllocator media sample"),
            this,
            &hr,
            next_buffer + m_lPrefix,
            m_lSize) };
        if ((sample == nullptr) || FAILED(hr))
        {
            delete sample;
            return E_OUTOFMEMORY;
        }
        m_lFree.Add(sample);
    }

    m_bChanged = FALSE;
    return S_OK;
}

void CBaseVideoInputAllocator::SetMediaType(const CMediaType& mt)
{
    m_mt = mt;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CBaseVideoInputAllocator::GetBuffer(IMediaSample** ppBuffer, REFERENCE_TIME* pStartTime, REFERENCE_TIME* pEndTime, const DWORD dwFlags)
{
    if (!m_bCommitted)
    {
        return VFW_E_NOT_COMMITTED;
    }

    const HRESULT hr{ __super::GetBuffer(ppBuffer, pStartTime, pEndTime, dwFlags) };

    if (SUCCEEDED(hr) && (m_mt.majortype != GUID_NULL))
    {
        (*ppBuffer)->SetMediaType(&m_mt);
        m_mt.majortype = GUID_NULL;
    }

    return hr;
}

//
// CBaseVideoInputPin
//

CBaseVideoInputPin::CBaseVideoInputPin(TCHAR* const pObjectName, CBaseVideoFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName)
    : CTransformInputPin(pObjectName, pFilter, phr, pName), m_pAllocator(nullptr)
{
}

CBaseVideoInputPin::~CBaseVideoInputPin()

{
    delete m_pAllocator;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CBaseVideoInputPin::GetAllocator(IMemAllocator** ppAllocator)
{
    CheckPointer(ppAllocator, E_POINTER);

    if (m_pAllocator == nullptr)
    {
        HRESULT hr{ S_OK };
        m_pAllocator = new CBaseVideoInputAllocator(&hr);
        m_pAllocator->AddRef();
    }

    (*ppAllocator = m_pAllocator)->AddRef();

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CBaseVideoInputPin::ReceiveConnection(IPin* pConnector, const AM_MEDIA_TYPE* pmt)
{
    CAutoLock cObjectLock{ m_pLock };

    if (m_Connected)
    {
        const CMediaType mt(*pmt);

        if (FAILED(CheckMediaType(&mt)))
        {
            return VFW_E_TYPE_NOT_ACCEPTED;
        }

        ALLOCATOR_PROPERTIES props, actual;

        CComPtr<IMemAllocator> pMemAllocator;
        if (FAILED(GetAllocator(&pMemAllocator)) || FAILED(pMemAllocator->Decommit()) || FAILED(pMemAllocator->GetProperties(&props)))
        {
            return E_FAIL;
        }

        BITMAPINFOHEADER bih;
        if (ExtractBIH(pmt, &bih) && bih.biSizeImage)
        {
            props.cbBuffer = bih.biSizeImage;
        }

        if (FAILED(pMemAllocator->SetProperties(&props, &actual)) || FAILED(pMemAllocator->Commit()) || (props.cbBuffer != actual.cbBuffer))
        {
            return E_FAIL;
        }

        if (m_pAllocator)
        {
            m_pAllocator->SetMediaType(mt);
        }

        return SetMediaType(&mt) == S_OK
                   ? S_OK
                   : VFW_E_TYPE_NOT_ACCEPTED;
    }

    return __super::ReceiveConnection(pConnector, pmt);
}

//
// CBaseVideoOutputPin
//

CBaseVideoOutputPin::CBaseVideoOutputPin(TCHAR* const pObjectName, CBaseVideoFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName)
    : CTransformOutputPin(pObjectName, pFilter, phr, pName), m_pFilter(pFilter)
{
}

[[nodiscard]] HRESULT CBaseVideoOutputPin::CheckMediaType(const CMediaType* mtOut)
{
    HRESULT hr{ S_OK };
    if (IsConnected())
    {
        hr = (reinterpret_cast<CBaseVideoFilter*>(m_pFilter))->CheckOutputType(*mtOut);
        if (FAILED(hr))
        {
            return hr;
        }
    }

    ASSERT(m_pFilter->m_pInput != nullptr);
    if ((m_pFilter->m_pInput->IsConnected() == FALSE))
    {
        return E_INVALIDARG;
    }

    hr = m_pFilter->CheckTransform(
        &m_pFilter->m_pInput->CurrentMediaType(),
        mtOut);
    if (FAILED(hr))
    {
        hr = m_pFilter->CheckReconnect(&m_pFilter->m_pInput->CurrentMediaType(), mtOut);
    }
    return hr;
}

// CBaseVideoOutputPin::CompleteConnect() calls CBaseOutputPin::CompleteConnect()
// and then calls CTransInPlaceFilter::CompleteConnect().  It does this because
// CBaseVideoOutputPin::CompleteConnect() can reconnect a pin and we do not want to
// reconnect a pin if CBaseOutputPin::CompleteConnect() fails.
// CBaseOutputPin::CompleteConnect() often fails when our output pin is being connected
// to the Video Mixing Renderer.
[[nodiscard]] HRESULT CBaseVideoOutputPin::CompleteConnect(IPin* pReceivePin)
{
    const HRESULT hr{ CBaseOutputPin::CompleteConnect(pReceivePin) };
    if (FAILED(hr))
    {
        return hr;
    }

    return m_pFilter->CompleteConnect(PINDIR_OUTPUT, pReceivePin);
}

//// EnumMediaTypes
//// - pass through to our upstream filter
// DECLSPEC_NOTHROW STDMETHODIMP CBaseVideoOutputPin::EnumMediaTypes( IEnumMediaTypes **ppEnum )
//{
//     // Can only pass through if connected.
//     if( ! reinterpret_cast<CBaseVideoFilter*>(m_pFilter)->m_pInput->IsConnected() )
//         return VFW_E_NOT_CONNECTED;
//
//     return reinterpret_cast<CBaseVideoFilter*>(m_pFilter)->m_pInput->GetConnected()->EnumMediaTypes( ppEnum );
//
// } // EnumMediaTypes
