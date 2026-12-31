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
#include "SSF.h"
#include "VobSubFile.h"
#include "RTS.h"
#include "RenderedHdmvSubtitle.h"
#include "SubtitleInputPin.h"

#include <initguid.h>
#include "..\..\include\moreuuids.h"
#include <array>
#include <cstring>
#include <vector>

// our first format id
#define __GAB1__ "GAB1"

// our tags for __GAB1__ (ushort) + size (ushort)

// "lang" + '0'
#define __GAB1_LANGUAGE__ 0
// (int)start+(int)stop+(char*)line+'0'
#define __GAB1_ENTRY__ 1
// L"lang" + '0'
#define __GAB1_LANGUAGE_UNICODE__ 2
// (int)start+(int)stop+(WCHAR*)line+'0'
#define __GAB1_ENTRY_UNICODE__ 3

// same as __GAB1__, but the size is (uint) and only __GAB1_LANGUAGE_UNICODE__ is valid
#define __GAB2__ "GAB2"

// (BYTE*)
#define __GAB1_RAWTEXTSUBTITLE__ 4

#if ENABLE_XY_LOG_EMBEDDED_SAMPLE
#define TRACE_SAMPLE(msg) XY_LOG_TRACE(msg)
#define TRACE_SAMPLE_TIMING(msg) XY_AUTO_TIMING(msg)
#else
#define TRACE_SAMPLE(msg)
#define TRACE_SAMPLE_TIMING(msg)
#endif

//
// CSubtitleInputPinHelperImpl
//
DECLSPEC_NOTHROW STDMETHODIMP CSubtitleInputPinHelperImpl::NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate)
{
    m_tStart = tStart;
    m_tStop = tStop;
    m_dRate = dRate;
    return S_OK;
}

//
// CTextSubtitleInputPinImpl
//
class CTextSubtitleInputPinHepler : public CSubtitleInputPinHelperImpl
{
public:
    CTextSubtitleInputPinHepler(CRenderedTextSubtitle* const pRTS, const CMediaType& mt);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom);

private:
    CRenderedTextSubtitle* m_pRTS;
    const CMediaType& m_mt;
};

//
// CSSFInputPinHepler
//
class CSSFInputPinHepler : public CSubtitleInputPinHelperImpl
{
public:
    CSSFInputPinHepler(ssf::CRenderer* const pSSF, const CMediaType& mt);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom);

private:
    ssf::CRenderer* m_pSSF;
    const CMediaType& m_mt;
};

//
// CVobsubInputPinHepler
//
class CVobsubInputPinHepler : public CSubtitleInputPinHelperImpl
{
public:
    CVobsubInputPinHepler(CVobSubStream* const pVSS, const CMediaType& mt);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom);

private:
    CVobSubStream* m_pVSS;
    const CMediaType& m_mt;
};

//
// CHdmvInputPinHepler
//
class CHdmvInputPinHepler : public CSubtitleInputPinHelperImpl
{
public:
    CHdmvInputPinHepler(CRenderedHdmvSubtitle* const pHdmvSubtitle, const CMediaType& mt);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP EndOfStream(void);

private:
    CRenderedHdmvSubtitle* m_pHdmvSubtitle;
};


//
// CTextSubtitleInputPinHepler
//

CTextSubtitleInputPinHepler::CTextSubtitleInputPinHepler(CRenderedTextSubtitle* const pRTS, const CMediaType& mt)
    : CSubtitleInputPinHelperImpl(pRTS), m_pRTS(pRTS), m_mt(mt)
{
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CTextSubtitleInputPinHepler::NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate)
{
    if (m_mt.subtype != MEDIASUBTYPE_WEBVTT)
    {
        // WebVTT can be read as one big blob of data during pin connection, instead of as samples during playback.
        // This depends on how it is being demuxed. So both situations need to be handled.
        // Don't remove existing data in case of WebVTT. Instead we check for duplicates in CSimpleTextSubtitle::Add()
        m_pRTS->RemoveAllEntries();
        m_pRTS->CreateSegments();
    }
    return __super::NewSegment(tStart, tStop, dRate);
}

// The five-byte signature leaves tags, times and UTF-16 strings unaligned.
static void ReadGabSample(CRenderedTextSubtitle& subtitles, BYTE* const pData, const int len, const bool gab1)
{
    auto readUnicode = [](const BYTE* data, const int bytes) {
        CStringW text;
        std::memcpy(text.GetBufferSetLength(bytes / static_cast<int>(sizeof(WCHAR))), data, static_cast<std::size_t>(bytes));
        text.ReleaseBuffer();
        return text;
    };

    const std::size_t sizeBytes{ gab1 ? sizeof(WORD) : sizeof(DWORD) };
    BYTE* ptr{ pData + sizeof(__GAB1__) };
    const BYTE* const end{ pData + len };
    while (static_cast<std::size_t>(end - ptr) >= (sizeof(WORD) + sizeBytes))
    {
        WORD tag{ 0U };
        DWORD size{ 0U };
        std::memcpy(&tag, ptr, sizeof(tag));
        ptr += sizeof(tag);
        std::memcpy(&size, ptr, sizeBytes);
        ptr += sizeBytes;
        if (size > static_cast<std::size_t>(end - ptr))
        {
            break;
        }
        const int bytes{ static_cast<int>(size) };

        if ((tag == __GAB1_LANGUAGE_UNICODE__) && ((size % sizeof(WCHAR)) == 0))
        {
            subtitles.m_name = readUnicode(ptr, bytes);
        }
        else if (!gab1 && (tag == __GAB1_RAWTEXTSUBTITLE__))
        {
            static_cast<void>(subtitles.Open(ptr, bytes, DEFAULT_CHARSET, subtitles.m_name));
        }
        else if (gab1 && (tag == __GAB1_LANGUAGE__))
        {
            const CStringA name(reinterpret_cast<LPCSTR>(ptr), bytes);
            subtitles.m_name = CString(name.GetString());
        }
        else if (gab1 && ((tag == __GAB1_ENTRY__) || (tag == __GAB1_ENTRY_UNICODE__)) && (size >= 8))
        {
            std::array<int, 2U> times{};
            std::memcpy(times.data(), ptr, sizeof(times));
            const int textBytes{ bytes - static_cast<int>(sizeof(times)) };
            if (tag == __GAB1_ENTRY__)
            {
                const CStringA text(reinterpret_cast<LPCSTR>(ptr) + sizeof(times), textBytes);
                subtitles.Add(static_cast<LPWSTR>(CA2WEX<>(text)), false, MS2RT(times[0]), MS2RT(times[1]));
            }
            else if ((textBytes % static_cast<int>(sizeof(WCHAR))) == 0)
            {
                subtitles.Add(readUnicode(ptr + sizeof(times), textBytes), true, MS2RT(times[0]), MS2RT(times[1]));
            }
        }
        ptr += size;
    }
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CTextSubtitleInputPinHepler::Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom)
{
    BYTE* pData{ nullptr };
    const HRESULT hr{ pSample->GetPointer(&pData) };
    if (FAILED(hr) || (pData == nullptr))
    {
        return hr;
    }

    const int len{ pSample->GetActualDataLength() };
    if (len <= 0)
    {
        return S_FALSE;
    }

    // GAB carries its own entry times or a complete subtitle file.
    if ((m_mt.majortype == MEDIATYPE_Text) && (len >= static_cast<int>(sizeof(__GAB1__))))
    {
        const bool gab1{ !std::memcmp(pData, __GAB1__, sizeof(__GAB1__)) };
        const bool gab2{ !std::memcmp(pData, __GAB2__, sizeof(__GAB2__)) };
        if (gab1 || gab2)
        {
            ReadGabSample(*m_pRTS, pData, len, gab1);
            invalidateFrom = -1;
            return S_OK;
        }
    }

    REFERENCE_TIME tStart, tStop;
    if (FAILED(pSample->GetTime(&tStart, &tStop)))
    {
        return S_FALSE;
    }
    tStart += m_tStart;
    tStop += m_tStart;
    invalidateFrom = tStart;

    if (m_mt.majortype == MEDIATYPE_Text)
    {
        if ((len > 1) && (*pData != 0))
        {
            CStringA str(reinterpret_cast<char*>(pData), len);

            str.Replace("\r\n", "\n");
            str.Trim();

            if (!str.IsEmpty())
            {
                m_pRTS->Add(static_cast<LPWSTR>(CA2WEX<>(str)), false, tStart, tStop);
            }
        }
        else
        {
            XY_LOG_WARN("Unexpected data");
        }
    }
    else if (m_mt.majortype == MEDIATYPE_Subtitle)
    {
        if ((m_mt.subtype == MEDIASUBTYPE_UTF8) || (m_mt.subtype == MEDIASUBTYPE_WEBVTT))
        {
            const CStringW str{ UTF8To16(CStringA(reinterpret_cast<LPCSTR>(pData), len)).Trim() };
            if (!str.IsEmpty())
            {
                m_pRTS->Add(str, true, tStart, tStop);
            }
            else
            {
                XY_LOG_WARN("Empty data");
            }
        }
        else if ((m_mt.subtype == MEDIASUBTYPE_SSA) || (m_mt.subtype == MEDIASUBTYPE_ASS) || (m_mt.subtype == MEDIASUBTYPE_ASS2))
        {
            const CStringW str{ UTF8To16(CStringA(reinterpret_cast<LPCSTR>(pData), len)).Trim() };
            if (!str.IsEmpty())
            {
                STSEntry stse;

                const int fields{ m_mt.subtype == MEDIASUBTYPE_ASS2 ? 10 : 9 };

                CAtlList<CStringW> sl;
                ExplodeNoTrim(str, sl, ',', fields);
                if (sl.GetCount() == static_cast<std::size_t>(fields))
                {
                    stse.readorder = std::wcstol(sl.RemoveHead(), nullptr, 10);
                    stse.layer = std::wcstol(sl.RemoveHead(), nullptr, 10);
                    stse.style = sl.RemoveHead(); // no trim, its value is a lookup key
                    stse.actor = sl.RemoveHead().Trim();
                    stse.marginRect.left = std::wcstol(sl.RemoveHead(), nullptr, 10);
                    stse.marginRect.right = std::wcstol(sl.RemoveHead(), nullptr, 10);
                    stse.marginRect.top = stse.marginRect.bottom = std::wcstol(sl.RemoveHead(), nullptr, 10);
                    if (fields == 10)
                    {
                        stse.marginRect.bottom = std::wcstol(sl.RemoveHead(), nullptr, 10);
                    }
                    stse.effect = sl.RemoveHead().Trim();
                    stse.str = sl.RemoveHead().Trim();
                }

                if (!stse.str.IsEmpty())
                {
                    m_pRTS->Add(stse.str, true, tStart, tStop,
                                stse.style, stse.actor, stse.effect, stse.marginRect, stse.layer, stse.readorder);
                }
            }
            else
            {
                XY_LOG_WARN("Empty data");
            }
        }
        else
        {
            XY_LOG_WARN("Unsupported media type " << XyUuidToString(m_mt.subtype));
        }
    }
    else
    {
        XY_LOG_WARN("Unsupported media type " << XyUuidToString(m_mt.majortype));
    }
    return S_OK;
}

//
// CSSFInputPinHepler
//

CSSFInputPinHepler::CSSFInputPinHepler(ssf::CRenderer* const pSSF, const CMediaType& mt)
    : CSubtitleInputPinHelperImpl(pSSF), m_pSSF(pSSF), m_mt(mt)
{
}

[[nodiscard]] HRESULT CSSFInputPinHepler::NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate)
{
    // LAME, implement RemoveSubtitles
    const DWORD dwOffset{ (reinterpret_cast<SUBTITLEINFO*>(m_mt.pbFormat))->dwOffset };
    ssf::MemoryInputStream stream(m_mt.pbFormat + dwOffset, m_mt.cbFormat - dwOffset, false, false);
    static_cast<void>(m_pSSF->Open(stream, _T("")));
    // pSSF->RemoveSubtitles();
    return __super::NewSegment(tStart, tStop, dRate);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSSFInputPinHepler::Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom)
{
    REFERENCE_TIME tStart, tStop;
    HRESULT hr{ pSample->GetTime(&tStart, &tStop) };
    if (FAILED(hr))
    {
        return S_FALSE;
    }
    tStart += m_tStart;
    tStop += m_tStart;
    invalidateFrom = tStart;

    BYTE* pData{ nullptr };
    hr = pSample->GetPointer(&pData);
    if (FAILED(hr) || (pData == nullptr))
    {
        return hr;
    }

    const int len{ pSample->GetActualDataLength() };

    if (m_mt.majortype == MEDIATYPE_Subtitle)
    {
        if (m_mt.subtype == MEDIASUBTYPE_SSF)
        {
            const CStringW str{ UTF8To16(CStringA(reinterpret_cast<LPCSTR>(pData), len)).Trim() };
            if (!str.IsEmpty())
            {
                m_pSSF->Append(tStart, tStop, str);
            }
            else
            {
                XY_LOG_WARN("Empty data");
            }
        }
    }
    return S_OK;
}

//
// CVobsubInputPinHepler
//

CVobsubInputPinHepler::CVobsubInputPinHepler(CVobSubStream* const pVSS, const CMediaType& mt)
    : CSubtitleInputPinHelperImpl(pVSS), m_pVSS(pVSS), m_mt(mt)
{
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CVobsubInputPinHepler::NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate)
{
    m_pVSS->RemoveAll();
    return __super::NewSegment(tStart, tStop, dRate);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CVobsubInputPinHepler::Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom)
{
    REFERENCE_TIME tStart, tStop;
    HRESULT hr{ pSample->GetTime(&tStart, &tStop) };
    if (FAILED(hr))
    {
        return S_FALSE;
    }
    tStart += m_tStart;
    tStop += m_tStart;

    BYTE* pData{ nullptr };
    hr = pSample->GetPointer(&pData);
    if (FAILED(hr) || (pData == nullptr))
    {
        return hr;
    }

    const int len{ pSample->GetActualDataLength() };

    if (m_mt.majortype == MEDIATYPE_Subtitle)
    {
        if (m_mt.subtype == MEDIASUBTYPE_VOBSUB)
        {
            m_pVSS->Add(tStart, tStop, pData, len);
        }
    }
    invalidateFrom = tStart;
    return S_OK;
}

//
// CHdmvInputPinHepler
//

CHdmvInputPinHepler::CHdmvInputPinHepler(CRenderedHdmvSubtitle* const pHdmvSubtitle, [[maybe_unused]] const CMediaType& mt)
    : CSubtitleInputPinHelperImpl(pHdmvSubtitle), m_pHdmvSubtitle(pHdmvSubtitle)
{
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CHdmvInputPinHepler::NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate)
{
    return m_pHdmvSubtitle->NewSegment(tStart, tStop, dRate);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CHdmvInputPinHepler::Receive(IMediaSample* pSample, REFERENCE_TIME& invalidateFrom)
{
    // Fragmented HDMV/DVB segments may continue across untimed samples.
    return m_pHdmvSubtitle->ParseSample(pSample, &invalidateFrom);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CHdmvInputPinHepler::EndOfStream()
{
    m_pHdmvSubtitle->EndOfStream();
    return S_OK;
}

CSubtitleInputPin::CSubtitleInputPin(CBaseFilter* const pFilter, CCritSec* const pLock, CCritSec* const pSubLock, HRESULT* const phr)
    : CBaseInputPin(NAME("CSubtitleInputPin"), pFilter, pLock, phr, L"Input"), m_pSubLock(pSubLock), m_helper(nullptr)
{
    m_bCanReconnectWhenActive = TRUE;
}

[[nodiscard]] HRESULT CSubtitleInputPin::CheckMediaType(const CMediaType* pmt)
{
    XY_LOG_DEBUG(XY_LOG_VAR_2_STR(pmt));
    return ((pmt->majortype == MEDIATYPE_Text) && ((pmt->subtype == MEDIASUBTYPE_NULL) || (pmt->subtype == FOURCCMap(static_cast<DWORD>(0))))) || ((pmt->majortype == MEDIATYPE_Subtitle) && (pmt->subtype == MEDIASUBTYPE_UTF8)) || ((pmt->majortype == MEDIATYPE_Subtitle) && ((pmt->subtype == MEDIASUBTYPE_SSA) || (pmt->subtype == MEDIASUBTYPE_ASS) || (pmt->subtype == MEDIASUBTYPE_ASS2))) || ((pmt->majortype == MEDIATYPE_Subtitle) && (pmt->subtype == MEDIASUBTYPE_SSF)) || ((pmt->majortype == MEDIATYPE_Subtitle) && (pmt->subtype == MEDIASUBTYPE_VOBSUB)) || ((pmt->majortype == MEDIATYPE_Subtitle) && (pmt->subtype == MEDIASUBTYPE_WEBVTT)) || IsHdmvSub(pmt)
               ? S_OK
               : E_FAIL;
}

[[nodiscard]] HRESULT CSubtitleInputPin::CompleteConnect(IPin* pReceivePin)
{
    CAutoLock cAutoLock{ m_pSubLock };
    XY_LOG_DEBUG(XY_LOG_VAR_2_STR(pReceivePin));
    delete m_helper;
    m_helper = nullptr;
    m_helper = CreateHelper(m_mt, pReceivePin);
    if (!m_helper)
    {
        XY_LOG_ERROR("Failed to Create helper. ");
        return E_FAIL;
    }
    AddSubStream(m_helper->GetSubStream());

    return __super::CompleteConnect(pReceivePin);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(CSubtitleInputPinHelper*) CSubtitleInputPin::CreateHelper(const CMediaType& mt, IPin* pReceivePin)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(pReceivePin));
    CSubtitleInputPinHelper* ret{ nullptr };
    if (mt.majortype == MEDIATYPE_Text)
    {
        XY_LOG_INFO("Create CTextSubtitleInputPinHepler");
        CRenderedTextSubtitle* const pRTS{ DEBUG_NEW CRenderedTextSubtitle(m_pSubLock) };
        pRTS->m_name = CString(GetPinName(pReceivePin)) + _T(" (embeded)");
        pRTS->m_dstScreenSize = CSize(384, 288);
        ret = DEBUG_NEW CTextSubtitleInputPinHepler{ pRTS, m_mt };
    }
    else if (mt.majortype == MEDIATYPE_Subtitle)
    {
        SUBTITLEINFO* const psi{ reinterpret_cast<SUBTITLEINFO*>(mt.pbFormat) };
        DWORD dwOffset{ 0U };
        CString name;
        LCID lcid{ 0 };

        if (psi != nullptr)
        {
            dwOffset = psi->dwOffset;

            name = ISO6392ToLanguage(psi->IsoLang);
            lcid = ISO6392ToLcid(psi->IsoLang);

            CString trackName(psi->TrackName);
            trackName.Trim();
            if (!trackName.IsEmpty())
            {
                if (!name.IsEmpty())
                {
                    if ((trackName[0U] != _T('(')) && (trackName[0U] != _T('[')))
                    {
                        name += _T(",");
                    }
                    name += _T(" ");
                }
                name += trackName;
            }
            if (name.IsEmpty())
            {
                name = _T("Unknown");
            }
        }

        name.Replace(_T(""), _T("")); // CAUTION: VS may show name.Replace(_T(""),_T("")), however there is a character in the first _T("")
        name.Replace(_T(""), _T("")); // CAUTION: VS may show name.Replace(_T(""),_T("")), however there is a character in the first _T("")

        if ((mt.subtype == MEDIASUBTYPE_UTF8)
            /*|| m_mt.subtype == MEDIASUBTYPE_USF*/
            || (mt.subtype == MEDIASUBTYPE_WEBVTT) || (mt.subtype == MEDIASUBTYPE_SSA) || (mt.subtype == MEDIASUBTYPE_ASS) || (mt.subtype == MEDIASUBTYPE_ASS2))
        {
            XY_LOG_INFO("Create CTextSubtitleInputPinHepler");
            CRenderedTextSubtitle* const pRTS{ DEBUG_NEW CRenderedTextSubtitle(m_pSubLock) };
            pRTS->m_name = name;
            pRTS->m_lcid = lcid;
            pRTS->m_dstScreenSize = CSize(384, 288);

            if (m_mt.subtype == MEDIASUBTYPE_WEBVTT)
            {
                pRTS->m_subtitleType = EXTVTT;
            }

            if ((dwOffset > 0) && (mt.cbFormat > dwOffset))
            {
                BYTE* const header{ mt.pbFormat + dwOffset };
                const int length{ static_cast<int>(mt.cbFormat - dwOffset) };
                static const constexpr std::array<BYTE, 3U> bom{ 0xef, 0xbb, 0xbf };
                if ((length >= 3) && (std::memcmp(header, bom.data(), bom.size()) == 0))
                {
                    static_cast<void>(pRTS->Open(header, length, DEFAULT_CHARSET, pRTS->m_name));
                }
                else if (length <= (INT_MAX - 3))
                {
                    std::vector<BYTE> utf8(bom.size() + static_cast<std::size_t>(length));
                    std::memcpy(utf8.data(), bom.data(), bom.size());
                    std::memcpy(utf8.data() + bom.size(), header, static_cast<std::size_t>(length));
                    static_cast<void>(pRTS->Open(utf8.data(), static_cast<int>(utf8.size()), DEFAULT_CHARSET, pRTS->m_name));
                }
            }
            ret = DEBUG_NEW CTextSubtitleInputPinHepler{ pRTS, m_mt };
        }
        else if (mt.subtype == MEDIASUBTYPE_SSF)
        {
            XY_LOG_INFO("Create CSSFInputPinHepler");
            ssf::CRenderer* const pSSF{ DEBUG_NEW ssf::CRenderer(m_pSubLock) };
            ssf::MemoryInputStream stream(mt.pbFormat + dwOffset, mt.cbFormat - dwOffset, false, false);
            static_cast<void>(pSSF->Open(stream, name));
            ret = DEBUG_NEW CSSFInputPinHepler{ pSSF, m_mt };
        }
        else if (mt.subtype == MEDIASUBTYPE_VOBSUB)
        {
            XY_LOG_INFO("Create CVobsubInputPinHepler");
            if ((!mt.pbFormat && mt.cbFormat) || (dwOffset > mt.cbFormat) || ((mt.cbFormat - dwOffset) > static_cast<ULONG>(INT_MAX)))
            {
                return nullptr;
            }
            CVobSubStream* const pVSS{ DEBUG_NEW CVobSubStream(m_pSubLock) };
            pVSS->Open(name, mt.pbFormat ? mt.pbFormat + dwOffset : nullptr, mt.cbFormat - dwOffset);
            ret = DEBUG_NEW CVobsubInputPinHepler{ pVSS, m_mt };
        }
        else if (IsHdmvSub(&mt))
        {
            XY_LOG_INFO("Create CHdmvInputPinHepler");
            CRenderedHdmvSubtitle* const hdmv_sub{ DEBUG_NEW CRenderedHdmvSubtitle(m_pSubLock,
                                                                             (mt.subtype == MEDIASUBTYPE_DVB_SUBTITLES) ? ST_DVB : ST_HDMV, name, lcid) };
            ret = DEBUG_NEW CHdmvInputPinHepler{ hdmv_sub, m_mt };
        }
    }
    return ret;
}

[[nodiscard]] HRESULT CSubtitleInputPin::BreakConnect()
{
    CAutoLock cAutoLock{ m_pSubLock };
    XY_LOG_DEBUG("");
    if (m_helper)
    {
        RemoveSubStream(m_helper->GetSubStream());
        delete m_helper;
        m_helper = nullptr;
    }
    ASSERT(IsStopped());

    return __super::BreakConnect();
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubtitleInputPin::ReceiveConnection(IPin* pConnector, const AM_MEDIA_TYPE* pmt)
{
    CAutoLock cAutoLock{ m_pSubLock };
    XY_LOG_DEBUG(XY_LOG_VAR_2_STR(pConnector) << XY_LOG_VAR_2_STR(pmt));
    if (m_Connected)
    {
        RemoveSubStream(m_helper->GetSubStream());
        delete m_helper;
        m_helper = nullptr;

        m_Connected->Release();
        m_Connected = nullptr;
    }

    return __super::ReceiveConnection(pConnector, pmt);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubtitleInputPin::NewSegment(REFERENCE_TIME tStart, REFERENCE_TIME tStop, double dRate)
{
    TRACE_SAMPLE_TIMING(XY_LOG_VAR_2_STR(tStart) << XY_LOG_VAR_2_STR(tStop) << XY_LOG_VAR_2_STR(dRate));
    CAutoLock cAutoLock{ m_pSubLock };
    if (m_helper)
    {
        m_helper->NewSegment(tStart, tStop, dRate);
    }
    else
    {
        XY_LOG_WARN("Helper was NOT created yet");
    }
    return __super::NewSegment(tStart, tStop, dRate);
}

interface __declspec(uuid("D3D92BC3-713B-451B-9122-320095D51EA5"))
IMpeg2DemultiplexerTesting : public IUnknown
{
    STDMETHOD(GetMpeg2StreamType)(ULONG * plType) = 0;
    STDMETHOD(toto)() = 0;
};

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubtitleInputPin::Receive(IMediaSample* pSample)
{
    TRACE_SAMPLE_TIMING(__FUNCTIONW__);
    HRESULT hr{ __super::Receive(pSample) };
    if (hr != S_OK)
    {
        return hr;
    }

    CAutoLock cAutoLock{ m_pSubLock };
    if (m_helper)
    {
        REFERENCE_TIME invalidateFrom{ -1 };
        hr = m_helper->Receive(pSample, invalidateFrom);
        if ((hr == S_FALSE) && (m_mt.majortype == MEDIATYPE_Text))
        {
            return S_OK;
        }
        if (hr == S_OK)
        {
            TRACE_SAMPLE("InvalidateSubtitle :" << ReftimeToCString(invalidateFrom));
            InvalidateSubtitle(invalidateFrom, m_helper->GetSubStream());
        }
    }

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubtitleInputPin::EndOfStream()
{
    const HRESULT hr{ __super::EndOfStream() };

    if (SUCCEEDED(hr))
    {
        CAutoLock cAutoLock{ m_pSubLock };
        if (m_helper)
        {
            m_helper->EndOfStream();
        }
        else
        {
            ASSERT(0);
        }
    }

    return hr;
}

[[nodiscard]] bool CSubtitleInputPin::IsHdmvSub(const CMediaType* const pmt)

{
    return (pmt->majortype == MEDIATYPE_Subtitle) && ((pmt->subtype == MEDIASUBTYPE_HDMVSUB) ||                                            // Blu ray presentation graphics
                                                      (pmt->subtype == MEDIASUBTYPE_DVB_SUBTITLES) ||                                      // DVB subtitles
                                                      (((pmt->subtype == MEDIASUBTYPE_NULL) && (pmt->formattype == FORMAT_SubtitleInfo)))) // Workaround : support for Haali PGS
               ? true
               : false;
}

[[nodiscard]] ISubStream* CSubtitleInputPin::GetSubStream()
{
    CAutoLock cAutoLock{ m_pSubLock };
    return m_helper ? m_helper->GetSubStream() : nullptr;
}
