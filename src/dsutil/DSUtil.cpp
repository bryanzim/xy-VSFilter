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
#include <Vfw.h>
#include "..\..\include\winddk\devioctl.h"
#include "..\..\include\winddk\ntddcdrm.h"
#include "DSUtil.h"
#include "Mpeg2Def.h"
#include "vd.h"
#include "..\..\..\include\moreuuids.h"
#include <emmintrin.h>
#include <cmath>
#include <InitGuid.h>
#include <d3d9types.h>
#include <array>

void DumpStreamConfig(TCHAR* const fn, IAMStreamConfig* const pAMVSCCap)
{
    CString s, ss;
    CStdioFile f;
    if (!f.Open(fn, CFile::modeCreate | CFile::modeWrite | CFile::typeText))
    {
        return;
    }

    int cnt{ 0 }, size{ 0 };
    if (FAILED(pAMVSCCap->GetNumberOfCapabilities(&cnt, &size)))
    {
        return;
    }

    s.Empty();
    s.Format(_T("cnt %d, size %d\n"), cnt, size);
    f.WriteString(s);

    if (size == sizeof(VIDEO_STREAM_CONFIG_CAPS))
    {
        for (int i{ 0 }; i < cnt; ++i)
        {
            AM_MEDIA_TYPE* pmt{ nullptr };

            VIDEO_STREAM_CONFIG_CAPS caps;
            std::memset(&caps, 0, sizeof(caps));

            s.Empty();
            ss.Format(_T("%d\n"), i);
            s += ss;
            f.WriteString(s);

            if (FAILED(pAMVSCCap->GetStreamCaps(i, &pmt, reinterpret_cast<BYTE*>(&caps))))
            {
                continue;
            }

            {
                s.Empty();
                ss.Format(_T("VIDEO_STREAM_CONFIG_CAPS\n"));
                s += ss;
                ss.Format(_T("\tVideoStandard 0x%08x\n"), caps.VideoStandard);
                s += ss;
                ss.Format(_T("\tInputSize %dx%d\n"), caps.InputSize);
                s += ss;
                ss.Format(_T("\tCroppingSize %dx%d - %dx%d\n"), caps.MinCroppingSize, caps.MaxCroppingSize);
                s += ss;
                ss.Format(_T("\tCropGranularity %d, %d\n"), caps.CropGranularityX, caps.CropGranularityY);
                s += ss;
                ss.Format(_T("\tCropAlign %d, %d\n"), caps.CropAlignX, caps.CropAlignY);
                s += ss;
                ss.Format(_T("\tOutputSize %dx%d - %dx%d\n"), caps.MinOutputSize, caps.MaxOutputSize);
                s += ss;
                ss.Format(_T("\tOutputGranularity %d, %d\n"), caps.OutputGranularityX, caps.OutputGranularityY);
                s += ss;
                ss.Format(_T("\tStretchTaps %d, %d\n"), caps.StretchTapsX, caps.StretchTapsY);
                s += ss;
                ss.Format(_T("\tShrinkTaps %d, %d\n"), caps.ShrinkTapsX, caps.ShrinkTapsY);
                s += ss;
                ss.Format(_T("\tFrameInterval %I64d, %I64d (%.4f, %.4f)\n"),
                          caps.MinFrameInterval, caps.MaxFrameInterval,
                          static_cast<float>(10000000) / caps.MinFrameInterval, static_cast<float>(10000000) / caps.MaxFrameInterval);
                s += ss;
                ss.Format(_T("\tBitsPerSecond %d - %d\n"), caps.MinBitsPerSecond, caps.MaxBitsPerSecond);
                s += ss;
                f.WriteString(s);
            }

            BITMAPINFOHEADER* pbh;
            if (pmt->formattype == FORMAT_VideoInfo)
            {
                VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(pmt->pbFormat) };
                pbh = &vih->bmiHeader;

                s.Empty();
                ss.Format(_T("FORMAT_VideoInfo\n"));
                s += ss;
                ss.Format(_T("\tAvgTimePerFrame %I64d, %.4f\n"), vih->AvgTimePerFrame, static_cast<float>(10000000) / vih->AvgTimePerFrame);
                s += ss;
                ss.Format(_T("\trcSource %d,%d,%d,%d\n"), vih->rcSource);
                s += ss;
                ss.Format(_T("\trcTarget %d,%d,%d,%d\n"), vih->rcTarget);
                s += ss;
                f.WriteString(s);
            }
            else if (pmt->formattype == FORMAT_VideoInfo2)
            {
                VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(pmt->pbFormat) };
                pbh = &vih->bmiHeader;

                s.Empty();
                ss.Format(_T("FORMAT_VideoInfo2\n"));
                s += ss;
                ss.Format(_T("\tAvgTimePerFrame %I64d, %.4f\n"), vih->AvgTimePerFrame, static_cast<float>(10000000) / vih->AvgTimePerFrame);
                s += ss;
                ss.Format(_T("\trcSource %d,%d,%d,%d\n"), vih->rcSource);
                s += ss;
                ss.Format(_T("\trcTarget %d,%d,%d,%d\n"), vih->rcTarget);
                s += ss;
                ss.Format(_T("\tdwInterlaceFlags 0x%x\n"), vih->dwInterlaceFlags);
                s += ss;
                ss.Format(_T("\tdwPictAspectRatio %d:%d\n"), vih->dwPictAspectRatioX, vih->dwPictAspectRatioY);
                s += ss;
                f.WriteString(s);
            }
            else
            {
                DeleteMediaType(pmt);
                continue;
            }

            s.Empty();
            ss.Format(_T("BITMAPINFOHEADER\n"));
            s += ss;
            ss.Format(_T("\tbiCompression %x\n"), pbh->biCompression);
            s += ss;
            ss.Format(_T("\tbiWidth %d\n"), pbh->biWidth);
            s += ss;
            ss.Format(_T("\tbiHeight %d\n"), pbh->biHeight);
            s += ss;
            ss.Format(_T("\tbiBitCount %d\n"), pbh->biBitCount);
            s += ss;
            ss.Format(_T("\tbiPlanes %d\n"), pbh->biPlanes);
            s += ss;
            ss.Format(_T("\tbiSizeImage %d\n"), pbh->biSizeImage);
            s += ss;
            f.WriteString(s);

            DeleteMediaType(pmt);
        }
    }
    else if (size == sizeof(AUDIO_STREAM_CONFIG_CAPS))
    {
        // TODO
    }
}

[[nodiscard]] int CountPins(IBaseFilter* const pBF, int& nIn, int& nOut, int& nInC, int& nOutC)
{
    nIn = nOut = 0;
    nInC = nOutC = 0;

    BeginEnumPins(pBF, pEP, pPin)
    {
        PIN_DIRECTION dir;
        if (SUCCEEDED(pPin->QueryDirection(&dir)))
        {
            CComPtr<IPin> pPinConnectedTo;
            pPin->ConnectedTo(&pPinConnectedTo);

            if (dir == PINDIR_INPUT)
            {
                ++nIn;
                if (pPinConnectedTo)
                {
                    ++nInC;
                }
            }
            else if (dir == PINDIR_OUTPUT)
            {
                ++nOut;
                if (pPinConnectedTo)
                {
                    ++nOutC;
                }
            }
        }
    }
    EndEnumPins

        return nIn +
        nOut;
}

[[nodiscard]] bool IsSplitter(IBaseFilter* const pBF, const bool fCountConnectedOnly)
{
    int nIn, nOut, nInC, nOutC;
    static_cast<void>(CountPins(pBF, nIn, nOut, nInC, nOutC));
    return (fCountConnectedOnly ? nOutC > 1 : nOut > 1);
}

[[nodiscard]] bool IsMultiplexer(IBaseFilter* const pBF, const bool fCountConnectedOnly)
{
    int nIn, nOut, nInC, nOutC;
    static_cast<void>(CountPins(pBF, nIn, nOut, nInC, nOutC));
    return (fCountConnectedOnly ? nInC > 1 : nIn > 1);
}

[[nodiscard]] bool IsStreamStart(IBaseFilter* const pBF)
{
    const CComQIPtr<IAMFilterMiscFlags> pAMMF(pBF);
    if (pAMMF && (pAMMF->GetMiscFlags() & AM_FILTER_MISC_FLAGS_IS_SOURCE))
    {
        return (true);
    }

    int nIn, nOut, nInC, nOutC;
    static_cast<void>(CountPins(pBF, nIn, nOut, nInC, nOutC));
    AM_MEDIA_TYPE mt;
    const CComPtr<IPin> pIn{ GetFirstPin(pBF) };
    return ((nOut > 1) || ((nOut > 0) && (nIn == 1) && pIn && SUCCEEDED(pIn->ConnectionMediaType(&mt)) && (mt.majortype == MEDIATYPE_Stream)));
}

[[nodiscard]] bool IsStreamEnd(IBaseFilter* const pBF)
{
    int nIn, nOut, nInC, nOutC;
    static_cast<void>(CountPins(pBF, nIn, nOut, nInC, nOutC));
    return (nOut == 0);
}

[[nodiscard]] bool IsVideoRenderer(IBaseFilter* const pBF)
{
    int nIn, nOut, nInC, nOutC;
    static_cast<void>(CountPins(pBF, nIn, nOut, nInC, nOutC));

    if ((nInC > 0) && (nOut == 0))
    {
        BeginEnumPins(pBF, pEP, pPin)
        {
            AM_MEDIA_TYPE mt;
            if (S_OK != pPin->ConnectionMediaType(&mt))
            {
                continue;
            }

            FreeMediaType(mt);

            return (!!(mt.majortype == MEDIATYPE_Video));
            /*&& (mt.formattype == FORMAT_VideoInfo || mt.formattype == FORMAT_VideoInfo2));*/
        }
        EndEnumPins
    }

    CLSID clsid;
    std::memcpy(&clsid, &GUID_NULL, sizeof(clsid));
    pBF->GetClassID(&clsid);

    return ((clsid == CLSID_VideoRenderer) || (clsid == CLSID_VideoRendererDefault));
}

#include <initguid.h>

[[nodiscard]] bool IsAudioWaveRenderer(IBaseFilter* const pBF)
{
    int nIn, nOut, nInC, nOutC;
    static_cast<void>(CountPins(pBF, nIn, nOut, nInC, nOutC));

    if ((nInC > 0) && (nOut == 0) && (CComQIPtr<IBasicAudio>(pBF)))
    {
        BeginEnumPins(pBF, pEP, pPin)
        {
            AM_MEDIA_TYPE mt;
            if (S_OK != pPin->ConnectionMediaType(&mt))
            {
                continue;
            }

            FreeMediaType(mt);

            return (!!(mt.majortype == MEDIATYPE_Audio)
                    /*&& mt.formattype == FORMAT_WaveFormatEx*/);
        }
        EndEnumPins
    }

    CLSID clsid;
    std::memcpy(&clsid, &GUID_NULL, sizeof(clsid));
    pBF->GetClassID(&clsid);

    return ((clsid == CLSID_DSoundRender) || (clsid == CLSID_AudioRender) || (clsid == CLSID_ReClock) || (clsid == __uuidof(CNullAudioRenderer)) || (clsid == __uuidof(CNullUAudioRenderer)));
}

[[nodiscard]] IBaseFilter* GetUpStreamFilter(IBaseFilter* const pBF, IPin* const pInputPin)
{
    return GetFilterFromPin(GetUpStreamPin(pBF, pInputPin));
}

[[nodiscard]] IPin* GetUpStreamPin(IBaseFilter* const pBF, IPin* const pInputPin)
{
    BeginEnumPins(pBF, pEP, pPin)
    {
        if (pInputPin && (pInputPin != pPin))
        {
            continue;
        }

        PIN_DIRECTION dir;
        CComPtr<IPin> pPinConnectedTo;
        if (SUCCEEDED(pPin->QueryDirection(&dir)) && (dir == PINDIR_INPUT) && SUCCEEDED(pPin->ConnectedTo(&pPinConnectedTo)))
        {
            IPin* const pRet{ pPinConnectedTo.Detach() };
            pRet->Release();
            return (pRet);
        }
    }
    EndEnumPins

        return (nullptr);
}

[[nodiscard]] IPin* GetFirstPin(IBaseFilter* const pBF, const PIN_DIRECTION dir)
{
    if (!pBF)
    {
        return (nullptr);
    }

    BeginEnumPins(pBF, pEP, pPin)
    {
        PIN_DIRECTION dir2;
        pPin->QueryDirection(&dir2);
        if (dir == dir2)
        {
            IPin* const pRet{ pPin.Detach() };
            pRet->Release();
            return (pRet);
        }
    }
    EndEnumPins

        return (nullptr);
}

[[nodiscard]] IPin* GetFirstDisconnectedPin(IBaseFilter* const pBF, const PIN_DIRECTION dir)
{
    if (!pBF)
    {
        return (nullptr);
    }

    BeginEnumPins(pBF, pEP, pPin)
    {
        PIN_DIRECTION dir2;
        pPin->QueryDirection(&dir2);
        CComPtr<IPin> pPinTo;
        if ((dir == dir2) && (S_OK != pPin->ConnectedTo(&pPinTo)))
        {
            IPin* const pRet{ pPin.Detach() };
            pRet->Release();
            return (pRet);
        }
    }
    EndEnumPins

        return (nullptr);
}

[[nodiscard]] IBaseFilter* FindFilter(const LPCWSTR clsid, IFilterGraph* const pFG)
{
    CLSID clsid2;
    CLSIDFromString(CComBSTR(clsid), &clsid2);
    return (FindFilter(clsid2, pFG));
}

[[nodiscard]] IBaseFilter* FindFilter(const CLSID& clsid, IFilterGraph* const pFG)
{
    BeginEnumFilters(pFG, pEF, pBF)
    {
        CLSID clsid2;
        if (SUCCEEDED(pBF->GetClassID(&clsid2)) && (clsid == clsid2))
        {
            return (pBF);
        }
    }
    EndEnumFilters

        return nullptr;
}

[[nodiscard]] CStringW GetFilterName(IBaseFilter* const pBF)
{
    CStringW name;
    CFilterInfo fi;
    if (pBF && SUCCEEDED(pBF->QueryFilterInfo(&fi)))
    {
        name = fi.achName;
    }
    return (name);
}

[[nodiscard]] CStringW GetPinName(IPin* const pPin)
{
    CStringW name;
    CPinInfo pi;
    if (pPin && SUCCEEDED(pPin->QueryPinInfo(&pi)))
    {
        name = pi.achName;
    }
    return (name);
}

[[nodiscard]] IFilterGraph* GetGraphFromFilter(IBaseFilter* const pBF)
{
    if (!pBF)
    {
        return nullptr;
    }
    IFilterGraph* pGraph{ nullptr };
    CFilterInfo fi;
    if (pBF && SUCCEEDED(pBF->QueryFilterInfo(&fi)))
    {
        pGraph = fi.pGraph;
    }
    return (pGraph);
}

[[nodiscard]] IBaseFilter* GetFilterFromPin(IPin* const pPin)
{
    if (!pPin)
    {
        return nullptr;
    }
    IBaseFilter* pBF{ nullptr };
    CPinInfo pi;
    if (pPin && SUCCEEDED(pPin->QueryPinInfo(&pi)))
    {
        pBF = pi.pFilter;
    }
    return (pBF);
}

[[nodiscard]] IPin* AppendFilter(IPin* const pPin, const CString DisplayName, IGraphBuilder* const pGB)
{
    IPin* pRet{ pPin };

    CInterfaceList<IBaseFilter> pFilters;

    do
    {
        if (!pPin || DisplayName.IsEmpty() || !pGB)
        {
            break;
        }

        CComPtr<IPin> pPinTo;
        PIN_DIRECTION dir;
        if (FAILED(pPin->QueryDirection(&dir)) || (dir != PINDIR_OUTPUT) || SUCCEEDED(pPin->ConnectedTo(&pPinTo)))
        {
            break;
        }

        CComPtr<IBindCtx> pBindCtx;
        CreateBindCtx(0, &pBindCtx);

        CComPtr<IMoniker> pMoniker;
        ULONG chEaten;
        if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker))
        {
            break;
        }

        CComPtr<IBaseFilter> pBF;
        if (FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(&pBF))) || !pBF)
        {
            break;
        }

        CComPtr<IPropertyBag> pPB;
        if (FAILED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(&pPB))))
        {
            break;
        }

        CComVariant var;
        if (FAILED(pPB->Read(CComBSTR(_T("FriendlyName")), &var, nullptr)))
        {
            break;
        }

        pFilters.AddTail(pBF);
        BeginEnumFilters(pGB, pEnum, pBF2)
            pFilters.AddTail(pBF2);
        EndEnumFilters

            if (FAILED(pGB->AddFilter(pBF, CStringW(var.bstrVal))))
        {
            break;
        }

        BeginEnumFilters(pGB, pEnum, pBF2) if (!pFilters.Find(pBF2) && SUCCEEDED(pGB->RemoveFilter(pBF2)))
        {
            pEnum->Reset();
        }
        EndEnumFilters

            pPinTo = GetFirstPin(pBF, PINDIR_INPUT);
        if (!pPinTo)
        {
            pGB->RemoveFilter(pBF);
            break;
        }

        HRESULT hr;
        if (FAILED(hr = pGB->ConnectDirect(pPin, pPinTo, nullptr)))
        {
            hr = pGB->Connect(pPin, pPinTo);
            pGB->RemoveFilter(pBF);
            break;
        }

        BeginEnumFilters(pGB, pEnum, pBF2) if (!pFilters.Find(pBF2) && SUCCEEDED(pGB->RemoveFilter(pBF2)))
        {
            pEnum->Reset();
        }
        EndEnumFilters

            pRet = GetFirstPin(pBF, PINDIR_OUTPUT);
        if (!pRet)
        {
            pRet = pPin;
            pGB->RemoveFilter(pBF);
            break;
        }
    } while (false);

    return (pRet);
}

[[nodiscard]] IPin* InsertFilter(IPin* pPin, const CString DisplayName, IGraphBuilder* const pGB)
{
    do
    {
        if (!pPin || DisplayName.IsEmpty() || !pGB)
        {
            break;
        }

        PIN_DIRECTION dir;
        if (FAILED(pPin->QueryDirection(&dir)))
        {
            break;
        }

        CComPtr<IPin> pFrom, pTo;

        if (dir == PINDIR_INPUT)
        {
            pPin->ConnectedTo(&pFrom);
            pTo = pPin;
        }
        else if (dir == PINDIR_OUTPUT)
        {
            pFrom = pPin;
            pPin->ConnectedTo(&pTo);
        }

        if (!pFrom || !pTo)
        {
            break;
        }

        CComPtr<IBindCtx> pBindCtx;
        CreateBindCtx(0, &pBindCtx);

        CComPtr<IMoniker> pMoniker;
        ULONG chEaten;
        if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker))
        {
            break;
        }

        CComPtr<IBaseFilter> pBF;
        if (FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(&pBF))) || !pBF)
        {
            break;
        }

        CComPtr<IPropertyBag> pPB;
        if (FAILED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(&pPB))))
        {
            break;
        }

        CComVariant var;
        if (FAILED(pPB->Read(CComBSTR(_T("FriendlyName")), &var, nullptr)))
        {
            break;
        }

        if (FAILED(pGB->AddFilter(pBF, CStringW(var.bstrVal))))
        {
            break;
        }

        const CComPtr<IPin> pFromTo{ GetFirstPin(pBF, PINDIR_INPUT) };
        if (!pFromTo)
        {
            pGB->RemoveFilter(pBF);
            break;
        }

        if (FAILED(pGB->Disconnect(pFrom)) || FAILED(pGB->Disconnect(pTo)))
        {
            pGB->RemoveFilter(pBF);
            pGB->ConnectDirect(pFrom, pTo, nullptr);
            break;
        }

        HRESULT hr;
        if (FAILED(hr = pGB->ConnectDirect(pFrom, pFromTo, nullptr)))
        {
            pGB->RemoveFilter(pBF);
            pGB->ConnectDirect(pFrom, pTo, nullptr);
            break;
        }

        const CComPtr<IPin> pToFrom{ GetFirstPin(pBF, PINDIR_OUTPUT) };
        if (!pToFrom)
        {
            pGB->RemoveFilter(pBF);
            pGB->ConnectDirect(pFrom, pTo, nullptr);
            break;
        }

        if (FAILED(pGB->ConnectDirect(pToFrom, pTo, nullptr)))
        {
            pGB->RemoveFilter(pBF);
            pGB->ConnectDirect(pFrom, pTo, nullptr);
            break;
        }

        pPin = pToFrom;
    } while (false);

    return (pPin);
}

void ExtractMediaTypes(IPin* const pPin, CAtlArray<GUID>& types)
{
    types.RemoveAll();

    BeginEnumMediaTypes(pPin, pEM, pmt)
    {
        bool fFound{ false };

        for (int i{ 0 }; !fFound && (i < static_cast<int>(types.GetCount())); i += 2)
        {
            if ((types[i] == pmt->majortype) && (types[i + 1] == pmt->subtype))
            {
                fFound = true;
            }
        }

        if (!fFound)
        {
            types.Add(pmt->majortype);
            types.Add(pmt->subtype);
        }
    }
    EndEnumMediaTypes(pmt)
}

void ExtractMediaTypes(IPin* const pPin, CAtlList<CMediaType>& mts)
{
    mts.RemoveAll();

    BeginEnumMediaTypes(pPin, pEM, pmt)
    {
        bool fFound{ false };

        POSITION pos{ mts.GetHeadPosition() };
        while (!fFound && pos)
        {
            const CMediaType& mt{ mts.GetNext(pos) };
            if ((mt.majortype == pmt->majortype) && (mt.subtype == pmt->subtype))
            {
                fFound = true;
            }
        }

        if (!fFound)
        {
            mts.AddTail(CMediaType(*pmt));
        }
    }
    EndEnumMediaTypes(pmt)
}

[[nodiscard]] int Eval_Exception(const int n_except)
{
    if (static_cast<DWORD>(n_except) == STATUS_ACCESS_VIOLATION)
    {
        AfxMessageBox(_T("The property page of this filter has just caused a\nmemory access violation. The application will gently die now :)"));
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

void MyOleCreatePropertyFrame(const HWND hwndOwner, const UINT x, const UINT y, const LPCOLESTR lpszCaption, const ULONG cObjects, LPUNKNOWN FAR* const lplpUnk, const ULONG cPages, const LPCLSID lpPageClsID, const LCID lcid, const DWORD dwReserved, const LPVOID lpvReserved)
{
    __try
    {
        OleCreatePropertyFrame(hwndOwner, x, y, lpszCaption, cObjects, lplpUnk, cPages, lpPageClsID, lcid, dwReserved, lpvReserved);
    }
    __except (Eval_Exception(GetExceptionCode()))
    {
        // No code; this block never executed.
    }
}

void ShowPPage(const CString DisplayName, const HWND hParentWnd)
{
    CComPtr<IBindCtx> pBindCtx;
    CreateBindCtx(0, &pBindCtx);

    CComPtr<IMoniker> pMoniker;
    ULONG chEaten;
    if (S_OK != MkParseDisplayName(pBindCtx, CStringW(DisplayName), &chEaten, &pMoniker))
    {
        return;
    }

    CComPtr<IBaseFilter> pBF;
    if (FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(&pBF))) || !pBF)
    {
        return;
    }

    ShowPPage(pBF, hParentWnd);
}

void ShowPPage(IUnknown* const pUnk, const HWND hParentWnd)
{
    const CComQIPtr<ISpecifyPropertyPages> pSPP{ pUnk };
    if (!pSPP)
    {
        return;
    }

    CString str;

    const CComQIPtr<IBaseFilter> pBF{ pUnk };
    CFilterInfo fi;
    const CComQIPtr<IPin> pPin{ pUnk };
    CPinInfo pi;
    if (pBF && SUCCEEDED(pBF->QueryFilterInfo(&fi)))
    {
        str = fi.achName;
    }
    else if (pPin && SUCCEEDED(pPin->QueryPinInfo(&pi)))
    {
        str = pi.achName;
    }

    CAUUID caGUID;
    caGUID.pElems = nullptr;
    if (SUCCEEDED(pSPP->GetPages(&caGUID)))
    {
        IUnknown* lpUnk{ nullptr };
        pSPP.QueryInterface(&lpUnk);
        MyOleCreatePropertyFrame(
            hParentWnd, 0, 0, CStringW(str),
            1, reinterpret_cast<IUnknown**>(&lpUnk),
            caGUID.cElems, caGUID.pElems,
            0, 0, nullptr);
        lpUnk->Release();

        if (caGUID.pElems)
        {
            CoTaskMemFree(caGUID.pElems);
        }
    }
}

[[nodiscard]] CLSID GetCLSID(IBaseFilter* const pBF)
{
    CLSID clsid{ GUID_NULL };
    if (pBF)
    {
        pBF->GetClassID(&clsid);
    }
    return (clsid);
}

[[nodiscard]] CLSID GetCLSID(IPin* const pPin)
{
    return (GetCLSID(GetFilterFromPin(pPin)));
}

[[nodiscard]] bool IsCLSIDRegistered(const LPCTSTR clsid)
{
    const CString rootkey1{ _T("CLSID\\") };
    const CString rootkey2{ _T("CLSID\\{083863F1-70DE-11d0-BD40-00A0C911CE86}\\Instance\\") };

    return (ERROR_SUCCESS == CRegKey().Open(HKEY_CLASSES_ROOT, rootkey1 + clsid, KEY_READ)) || (ERROR_SUCCESS == CRegKey().Open(HKEY_CLASSES_ROOT, rootkey2 + clsid, KEY_READ));
}

[[nodiscard]] bool IsCLSIDRegistered(const CLSID& clsid)
{
    bool fRet{ false };

    LPOLESTR pStr{ nullptr };
    if ((S_OK == StringFromCLSID(clsid, &pStr)) && pStr)
    {
        fRet = IsCLSIDRegistered(CString(pStr));
        CoTaskMemFree(pStr);
    }

    return (fRet);
}

void CStringToBin(CString str, CAtlArray<BYTE>& data)
{
    str.Trim();
    ASSERT((str.GetLength() & 1) == 0);
    data.SetCount(str.GetLength() / 2);

    BYTE b{ 0U };

    str.MakeUpper();
    for (int i{ 0 }, j{ str.GetLength() }; i < j; ++i)
    {
        const TCHAR c{ str[i] };
        if ((c >= '0') && (c <= '9'))
        {
            if (!(i & 1))
            {
                b = ((static_cast<char>(c - '0') << 4) & 0xf0) | (b & 0x0f);
            }
            else
            {
                b = (static_cast<char>(c - '0') & 0x0f) | (b & 0xf0);
            }
        }
        else if ((c >= 'A') && (c <= 'F'))
        {
            if (!(i & 1))
            {
                b = ((static_cast<char>(c - 'A' + 10) << 4) & 0xf0) | (b & 0x0f);
            }
            else
            {
                b = (static_cast<char>(c - 'A' + 10) & 0x0f) | (b & 0xf0);
            }
        }
        else
        {
            break;
        }

        if (i & 1)
        {
            data[i >> 1] = b;
            b = 0;
        }
    }
}

[[nodiscard]] CString BinToCString(BYTE* ptr, int len)
{
    CString ret;

    while (len-- > 0)
    {
        TCHAR high, low;
        high = (*ptr >> 4) >= 10 ? (*ptr >> 4) - 10 + 'A' : (*ptr >> 4) + '0';
        low = (*ptr & 0xf) >= 10 ? (*ptr & 0xf) - 10 + 'A' : (*ptr & 0xf) + '0';

        CString str;
        str.Format(_T("%c%c"), high, low);
        ret += str;

        ++ptr;
    }

    return (ret);
}

static void FindFiles(const CString fn, CAtlList<CString>& files)
{
    CString path{ fn };
    path.Replace('/', '\\');
    path = path.Left(path.ReverseFind('\\') + 1);

    WIN32_FIND_DATA findData;
    const HANDLE h{ FindFirstFile(fn, &findData) };
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            files.AddTail(path + findData.cFileName);
        } while (FindNextFile(h, &findData));

        FindClose(h);
    }
}

[[nodiscard]] cdrom_t GetCDROMType(const TCHAR drive, CAtlList<CString>& files)
{
    files.RemoveAll();

    CString path;
    path.Format(_T("%c:"), drive);

    if (GetDriveType(path + _T("\\")) == DRIVE_CDROM)
    {
        // CDROM_VideoCD
        FindFiles(path + _T("\\mpegav\\avseq??.dat"), files);
        FindFiles(path + _T("\\mpegav\\avseq??.mpg"), files);
        FindFiles(path + _T("\\mpeg2\\avseq??.dat"), files);
        FindFiles(path + _T("\\mpeg2\\avseq??.mpg"), files);
        FindFiles(path + _T("\\mpegav\\music??.dat"), files);
        FindFiles(path + _T("\\mpegav\\music??.mpg"), files);
        FindFiles(path + _T("\\mpeg2\\music??.dat"), files);
        FindFiles(path + _T("\\mpeg2\\music??.mpg"), files);
        if (files.GetCount() > 0)
        {
            return CDROM_VideoCD;
        }

        // CDROM_DVDVideo
        FindFiles(path + _T("\\VIDEO_TS\\video_ts.ifo"), files);
        if (files.GetCount() > 0)
        {
            return CDROM_DVDVideo;
        }

        // CDROM_Audio
        {
            const HANDLE hDrive{ CreateFile(CString(_T("\\\\.\\")) + path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, static_cast<HANDLE>(nullptr)) };
            if (hDrive != INVALID_HANDLE_VALUE)
            {
                DWORD BytesReturned;
                CDROM_TOC TOC;
                if (DeviceIoControl(hDrive, IOCTL_CDROM_READ_TOC, nullptr, 0, &TOC, sizeof(TOC), &BytesReturned, 0))
                {
                    for (int i{ TOC.FirstTrack }; i <= TOC.LastTrack; ++i)
                    {
                        // MMC-3 Draft Revision 10g: Table 222 ?Q Sub-channel control field
                        TOC.TrackData[i - 1].Control &= 5;
                        if ((TOC.TrackData[i - 1].Control == 0) || (TOC.TrackData[i - 1].Control == 1))
                        {
                            CString fn;
                            fn.Format(_T("%s\\track%02d.cda"), path.GetString(), i);
                            files.AddTail(fn);
                        }
                    }
                }

                CloseHandle(hDrive);
            }
        }
        if (files.GetCount() > 0)
        {
            return CDROM_Audio;
        }

        // it is a cdrom but nothing special
        return CDROM_Unknown;
    }

    return CDROM_NotFound;
}

[[nodiscard]] CString GetDriveLabel(const TCHAR drive)
{
    CString label;

    CString path;
    path.Format(_T("%c:\\"), drive);
    std::array<TCHAR, MAX_PATH> VolumeNameBuffer{};
    std::array<TCHAR, MAX_PATH> FileSystemNameBuffer{};
    DWORD VolumeSerialNumber, MaximumComponentLength, FileSystemFlags;
    if (GetVolumeInformation(path,
                             VolumeNameBuffer.data(), MAX_PATH, &VolumeSerialNumber, &MaximumComponentLength,
                             &FileSystemFlags, FileSystemNameBuffer.data(), MAX_PATH))
    {
        label = VolumeNameBuffer.data();
    }

    return (label);
}

[[nodiscard]] bool GetKeyFrames(const CString fn, CUIntArray& kfs)
{
    kfs.RemoveAll();

    const CString fn2{ CString(fn).MakeLower() };
    if (fn2.Mid(fn2.ReverseFind('.') + 1) == _T("avi"))
    {
        AVIFileInit();

        PAVIFILE pfile;
        if (AVIFileOpen(&pfile, fn, OF_SHARE_DENY_WRITE, 0L) == 0)
        {
            AVIFILEINFO afi;
            std::memset(&afi, 0, sizeof(afi));
            AVIFileInfo(pfile, &afi, sizeof(AVIFILEINFO));

            CComPtr<IAVIStream> pavi;
            if (AVIFileGetStream(pfile, &pavi, streamtypeVIDEO, 0) == AVIERR_OK)
            {
                AVISTREAMINFO si;
                AVIStreamInfo(pavi, &si, sizeof(si));

                if (afi.dwCaps & AVIFILECAPS_ALLKEYFRAMES)
                {
                    kfs.SetSize(si.dwLength);
                    for (DWORD kf{ 0U }; kf < si.dwLength; ++kf)
                    {
                        kfs[kf] = kf;
                    }
                }
                else
                {
                    for (int kf{ 0 };; ++kf)
                    {
                        kf = pavi->FindSample(kf, FIND_KEY | FIND_NEXT);
                        if ((kf < 0) || ((kfs.GetCount() > 0) && (kfs[kfs.GetCount() - 1] >= static_cast<UINT>(kf))))
                        {
                            break;
                        }
                        kfs.Add(kf);
                    }

                    if ((kfs.GetCount() > 0) && (kfs[kfs.GetCount() - 1] < si.dwLength - 1))
                    {
                        kfs.Add(si.dwLength - 1);
                    }
                }
            }

            AVIFileRelease(pfile);
        }

        AVIFileExit();
    }

    return (kfs.GetCount() > 0);
}

[[nodiscard]] DVD_HMSF_TIMECODE RT2HMSF(const REFERENCE_TIME rt, const double fps)

{
    DVD_HMSF_TIMECODE hmsf{
        static_cast<BYTE>(((rt / 10000000 / 60 / 60))),
        static_cast<BYTE>(((rt / 10000000 / 60) % 60)),
        static_cast<BYTE>(((rt / 10000000) % 60)),
        static_cast<BYTE>((1.0 * ((rt / 10000) % 1000) * fps / 1000))
    };

    return hmsf;
}

[[nodiscard]] REFERENCE_TIME HMSF2RT(DVD_HMSF_TIMECODE hmsf, double fps)

{
    if (fps == 0)
    {
        hmsf.bFrames = 0;
        fps = 1;
    }
    return static_cast<REFERENCE_TIME>((((static_cast<REFERENCE_TIME>(hmsf.bHours) * 60 + hmsf.bMinutes) * 60 + hmsf.bSeconds) * 1000 + 1.0 * hmsf.bFrames * 1000 / fps)) * 10000;
}

void memsetd(void* const dst, const unsigned int c, const std::size_t nbytes)
{
#ifndef _WIN64
    if (!(g_cpuid.m_flags & g_cpuid.sse2))
    {
        __asm {
			mov eax, c
			mov ecx, nbytes
			shr ecx, 2
			mov edi, dst
			cld
			rep stosd
        }
        return;
    }
#endif
    const std::size_t n{ nbytes / 4U };
    const std::size_t o{ n - (n % 4) };

    __m128i val{ _mm_set1_epi32(static_cast<int>(c)) };
    if ((reinterpret_cast<std::uintptr_t>(dst) & 0x0F) == 0)
    { // 16-byte aligned
        for (std::size_t i{ 0U }; i < o; i += 4)
        {
            _mm_store_si128(reinterpret_cast<__m128i*>(&((reinterpret_cast<DWORD*>(dst))[i])), val);
        }
    }
    else
    {
        for (std::size_t i{ 0U }; i < o; i += 4)
        {
            _mm_storeu_si128(reinterpret_cast<__m128i*>(&((reinterpret_cast<DWORD*>(dst))[i])), val);
        }
    }

    switch (n - o)
    {
    case 3:
        (reinterpret_cast<DWORD*>(dst))[o + 2] = c;
#if defined(__clang__)
        [[clang::fallthrough]];
#endif
    case 2:
        (reinterpret_cast<DWORD*>(dst))[o + 1] = c;
#if defined(__clang__)
        [[clang::fallthrough]];
#endif
    case 1:
        (reinterpret_cast<DWORD*>(dst))[o + 0] = c;
    }
}

void memsetw(void* const dst, const unsigned short c, const std::size_t nbytes)
{
    memsetd(dst, c << 16 | c, nbytes);

    const std::size_t n{ nbytes / 2U };
    const std::size_t o{ (n / 2) * 2 };
    if ((n - o) == 1)
    {
        (reinterpret_cast<WORD*>(dst))[o] = c;
    }
}

[[nodiscard]] bool ExtractBIH(const AM_MEDIA_TYPE* const pmt, BITMAPINFOHEADER* const bih)
{
    if (pmt && bih)
    {
        std::memset(bih, 0, sizeof(*bih));

        if (pmt->formattype == FORMAT_VideoInfo)
        {
            VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(pmt->pbFormat) };
            std::memcpy(bih, &vih->bmiHeader, sizeof(BITMAPINFOHEADER));
            return true;
        }
        else if (pmt->formattype == FORMAT_VideoInfo2)
        {
            VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(pmt->pbFormat) };
            std::memcpy(bih, &vih->bmiHeader, sizeof(BITMAPINFOHEADER));
            return true;
        }
        else if (pmt->formattype == FORMAT_MPEGVideo)
        {
            VIDEOINFOHEADER* const vih{ &(reinterpret_cast<MPEG1VIDEOINFO*>(pmt->pbFormat))->hdr };
            std::memcpy(bih, &vih->bmiHeader, sizeof(BITMAPINFOHEADER));
            return true;
        }
        else if (pmt->formattype == FORMAT_MPEG2_VIDEO)
        {
            VIDEOINFOHEADER2* const vih{ &(reinterpret_cast<MPEG2VIDEOINFO*>(pmt->pbFormat))->hdr };
            std::memcpy(bih, &vih->bmiHeader, sizeof(BITMAPINFOHEADER));
            return true;
        }
        else if (pmt->formattype == FORMAT_DiracVideoInfo)
        {
            VIDEOINFOHEADER2* const vih{ &(reinterpret_cast<DIRACINFOHEADER*>(pmt->pbFormat))->hdr };
            std::memcpy(bih, &vih->bmiHeader, sizeof(BITMAPINFOHEADER));
            return true;
        }
    }

    return false;
}

[[nodiscard]] bool ExtractBIH(IMediaSample* const pMS, BITMAPINFOHEADER* const bih)
{
    AM_MEDIA_TYPE* pmt{ nullptr };
    pMS->GetMediaType(&pmt);
    if (pmt)
    {
        const bool fRet{ ExtractBIH(pmt, bih) };
        DeleteMediaType(pmt);
        return (fRet);
    }

    return (false);
}

[[nodiscard]] bool ExtractDim(const AM_MEDIA_TYPE* const pmt, int& w, int& h, int& arx, int& ary)

{
    w = h = arx = ary = 0;

    if ((pmt->formattype == FORMAT_VideoInfo) || (pmt->formattype == FORMAT_MPEGVideo))
    {
        VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(pmt->pbFormat) };
        w = vih->bmiHeader.biWidth;
        h = std::abs(vih->bmiHeader.biHeight);
        arx = w * vih->bmiHeader.biYPelsPerMeter;
        ary = h * vih->bmiHeader.biXPelsPerMeter;
    }
    else if ((pmt->formattype == FORMAT_VideoInfo2) || (pmt->formattype == FORMAT_MPEG2_VIDEO) || (pmt->formattype == FORMAT_DiracVideoInfo))
    {
        VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(pmt->pbFormat) };
        w = vih->bmiHeader.biWidth;
        h = std::abs(vih->bmiHeader.biHeight);
        arx = vih->dwPictAspectRatioX;
        ary = vih->dwPictAspectRatioY;
    }
    else
    {
        return (false);
    }

    if (!arx || !ary)
    {
        arx = w;
        ary = h;
    }

    BYTE* ptr{ nullptr };
    DWORD len{ 0U };

    if (pmt->formattype == FORMAT_MPEGVideo)
    {
        ptr = (reinterpret_cast<MPEG1VIDEOINFO*>(pmt->pbFormat))->bSequenceHeader;
        len = (reinterpret_cast<MPEG1VIDEOINFO*>(pmt->pbFormat))->cbSequenceHeader;

        if (ptr && (len >= 8) && (*reinterpret_cast<DWORD*>(ptr) == 0xb3010000))
        {
            w = (ptr[4U] << 4) | (ptr[5U] >> 4);
            h = ((ptr[5U] & 0xf) << 8) | ptr[6U];
            std::array<float, 16U> ar{
                1.0000f,
                1.0000f,
                0.6735f,
                0.7031f,
                0.7615f,
                0.8055f,
                0.8437f,
                0.8935f,
                0.9157f,
                0.9815f,
                1.0255f,
                1.0695f,
                1.0950f,
                1.1575f,
                1.2015f,
                1.0000f,
            };
            arx = static_cast<int>((static_cast<float>(w) / ar[ptr[7U] >> 4] + 0.5));
            ary = h;
        }
    }
    else if (pmt->formattype == FORMAT_MPEG2_VIDEO)
    {
        ptr = reinterpret_cast<BYTE*>((reinterpret_cast<MPEG2VIDEOINFO*>(pmt->pbFormat))->dwSequenceHeader);
        len = (reinterpret_cast<MPEG2VIDEOINFO*>(pmt->pbFormat))->cbSequenceHeader;

        if (ptr && (len >= 8) && (*reinterpret_cast<DWORD*>(ptr) == 0xb3010000))
        {
            w = (ptr[4U] << 4) | (ptr[5U] >> 4);
            h = ((ptr[5U] & 0xf) << 8) | ptr[6U];
            struct AspectRatio
            {
                int x, y;
            };
            std::array<AspectRatio, 5U> ar{{
                {   w,   h },
                {   4,   3 },
                {  16,   9 },
                { 221, 100 },
                {   w,   h }
            }};
            const int i{ min(max(ptr[7U] >> 4, 1), 5) - 1 };
            arx = ar[i].x;
            ary = ar[i].y;
        }
    }

    if (ptr && (len >= 8))
    {
    }

    DWORD a{ static_cast<DWORD>(arx) }, b{ static_cast<DWORD>(ary) };
    while (a)
    {
        const int tmp{ static_cast<int>(a) };
        a = b % tmp;
        b = tmp;
    }
    if (b)
    {
        arx /= b, ary /= b;
    }

    return (true);
}

[[nodiscard]] bool MakeMPEG2MediaType(CMediaType& mt, BYTE* const seqhdr, DWORD len, const int w, const int h)
{
    if ((len < 4) || (*reinterpret_cast<DWORD*>(seqhdr) != 0xb3010000))
    {
        return false;
    }

    BYTE* seqhdr_ext{ nullptr };

    BYTE* seqhdr_end{ seqhdr + 11U };
    if (static_cast<DWORD>(seqhdr_end - seqhdr) > len)
    {
        return false;
    }
    if (*seqhdr_end & 0x02)
    {
        seqhdr_end += 64;
    }
    if (static_cast<DWORD>(seqhdr_end - seqhdr) > len)
    {
        return false;
    }
    if (*seqhdr_end & 0x01)
    {
        seqhdr_end += 64;
    }
    if (static_cast<DWORD>(seqhdr_end - seqhdr) > len)
    {
        return false;
    }
    ++seqhdr_end;
    if (static_cast<DWORD>(seqhdr_end - seqhdr) > len)
    {
        return false;
    }
    if ((len - (seqhdr_end - seqhdr) > 4) && (*reinterpret_cast<DWORD*>(seqhdr_end) == 0xb5010000))
    {
        seqhdr_ext = seqhdr_end;
        seqhdr_end += 10;
    }
    if (static_cast<DWORD>(seqhdr_end - seqhdr) > len)
    {
        return false;
    }

    len = seqhdr_end - seqhdr;

    mt = CMediaType();

    mt.majortype = MEDIATYPE_Video;
    mt.subtype = MEDIASUBTYPE_MPEG2_VIDEO;
    mt.formattype = FORMAT_MPEG2Video;

    MPEG2VIDEOINFO* const vih{ reinterpret_cast<MPEG2VIDEOINFO*>(mt.AllocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + len)) };
    std::memset(mt.Format(), 0, mt.FormatLength());
    vih->hdr.bmiHeader.biSize = sizeof(vih->hdr.bmiHeader);
    vih->hdr.bmiHeader.biWidth = w;
    vih->hdr.bmiHeader.biHeight = h;

    BYTE* const pSequenceHeader{ reinterpret_cast<BYTE*>(vih->dwSequenceHeader) };
    std::memcpy(pSequenceHeader, seqhdr, len);
    vih->cbSequenceHeader = len;

    static std::array<char, 8U> profile{
        0, AM_MPEG2Profile_High, AM_MPEG2Profile_SpatiallyScalable, AM_MPEG2Profile_SNRScalable,
        AM_MPEG2Profile_Main, AM_MPEG2Profile_Simple, 0, 0
    };

    static std::array<char, 16U> level{
        0, 0, 0, 0,
        AM_MPEG2Level_High, 0, AM_MPEG2Level_High1440, 0,
        AM_MPEG2Level_Main, 0, AM_MPEG2Level_Low, 0,
        0, 0, 0, 0
    };

    if (seqhdr_ext && ((seqhdr_ext[4U] & 0xf0) == 0x10))
    {
        vih->dwProfile = profile[seqhdr_ext[4U] & 0x07];
        vih->dwLevel = level[seqhdr_ext[5U] >> 4];
    }

    return true;
}

[[nodiscard]] unsigned __int64 GetFileVersion(const LPCTSTR fn)
{
    unsigned __int64 ret{ 0U };

    std::array<DWORD, 4U> buff{};
    VS_FIXEDFILEINFO* pvsf{ reinterpret_cast<VS_FIXEDFILEINFO*>(buff.data()) };
    DWORD d; // a variable that GetFileVersionInfoSize sets to zero (but why is it needed ?????????????????????????????? :)
    const DWORD len{ GetFileVersionInfoSize(const_cast<TCHAR*>(fn), &d) };

    if (len)
    {
        TCHAR* const b1{ new TCHAR[len] };
        if (b1)
        {
            UINT uLen;
            if (GetFileVersionInfo(const_cast<TCHAR*>(fn), 0, len, b1) && VerQueryValue(b1, _T("\\"), reinterpret_cast<void**>(&pvsf), &uLen))
            {
                ret = (static_cast<unsigned __int64>(pvsf->dwFileVersionMS) << 32) | pvsf->dwFileVersionLS;
            }

            delete[] b1;
        }
    }

    return ret;
}

[[nodiscard]] bool CreateFilter(const CStringW DisplayName, IBaseFilter** ppBF, CStringW& FriendlyName)
{
    if (!ppBF)
    {
        return (false);
    }

    *ppBF = nullptr;
    FriendlyName.Empty();

    CComPtr<IBindCtx> pBindCtx;
    CreateBindCtx(0, &pBindCtx);

    CComPtr<IMoniker> pMoniker;
    ULONG chEaten;
    if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker))
    {
        return (false);
    }

    if (FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(ppBF))) || !*ppBF)
    {
        return (false);
    }

    CComPtr<IPropertyBag> pPB;
    CComVariant var;
    if (SUCCEEDED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(&pPB))) && SUCCEEDED(pPB->Read(CComBSTR(_T("FriendlyName")), &var, nullptr)))
    {
        FriendlyName = var.bstrVal;
    }

    return (true);
}

[[nodiscard]] IBaseFilter* AppendFilter(IPin* const pPin, IMoniker* const pMoniker, IGraphBuilder* const pGB)
{
    do
    {
        if (!pPin || !pMoniker || !pGB)
        {
            break;
        }

        CComPtr<IPin> pPinTo;
        PIN_DIRECTION dir;
        if (FAILED(pPin->QueryDirection(&dir)) || (dir != PINDIR_OUTPUT) || SUCCEEDED(pPin->ConnectedTo(&pPinTo)))
        {
            break;
        }

        CComPtr<IBindCtx> pBindCtx;
        CreateBindCtx(0, &pBindCtx);

        CComPtr<IPropertyBag> pPB;
        if (FAILED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(&pPB))))
        {
            break;
        }

        CComVariant var;
        if (FAILED(pPB->Read(CComBSTR(_T("FriendlyName")), &var, nullptr)))
        {
            break;
        }

        CComPtr<IBaseFilter> pBF;
        if (FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(&pBF))) || !pBF)
        {
            break;
        }

        if (FAILED(pGB->AddFilter(pBF, CStringW(var.bstrVal))))
        {
            break;
        }

        BeginEnumPins(pBF, pEP, pInputPin)
        {
            PIN_DIRECTION inputDir;
            if (FAILED(pInputPin->QueryDirection(&inputDir)) || (inputDir != PINDIR_INPUT))
            {
                continue;
            }

            if (SUCCEEDED(pGB->ConnectDirect(pPin, pInputPin, nullptr)))
            {
                return (pBF);
            }
        }
        EndEnumFilters

            pGB->RemoveFilter(pBF);
    } while (false);

    return (nullptr);
}

[[nodiscard]] CStringW GetFriendlyName(const CStringW DisplayName)
{
    CStringW FriendlyName;

    CComPtr<IBindCtx> pBindCtx;
    CreateBindCtx(0, &pBindCtx);

    CComPtr<IMoniker> pMoniker;
    ULONG chEaten;
    if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker))
    {
        return CStringW();
    }

    CComPtr<IPropertyBag> pPB;
    CComVariant var;
    if (SUCCEEDED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(&pPB))) && SUCCEEDED(pPB->Read(CComBSTR(_T("FriendlyName")), &var, nullptr)))
    {
        FriendlyName = var.bstrVal;
    }

    return FriendlyName;
}

using ExternalObject = struct
{
    CString path;
    HINSTANCE hInst;
    CLSID clsid;
};

static CAtlList<ExternalObject> s_extobjs;

[[nodiscard]] HRESULT LoadExternalObject(const LPCTSTR path, REFCLSID clsid, REFIID iid, void** const ppv)
{
    CheckPointer(ppv, E_POINTER);

    const CString fullpath{ MakeFullPath(path) };

    HINSTANCE hInst{ nullptr };
    bool fFound{ false };

    POSITION pos{ s_extobjs.GetHeadPosition() };
    while (pos)
    {
        const ExternalObject& eo{ s_extobjs.GetNext(pos) };
        if (!eo.path.CompareNoCase(fullpath))
        {
            hInst = eo.hInst;
            fFound = true;
            break;
        }
    }

    HRESULT hr{ E_FAIL };

    if (hInst || (hInst = CoLoadLibrary(CComBSTR(fullpath), TRUE)))
    {
        using PDllGetClassObject = HRESULT(__stdcall*)(REFCLSID rclsid, REFIID riid, LPVOID * ppv);
        const PDllGetClassObject p{ reinterpret_cast<PDllGetClassObject>(GetProcAddress(hInst, "DllGetClassObject")) };

        if (p && FAILED(hr = p(clsid, iid, ppv)))
        {
            CComPtr<IClassFactory> pCF;
            if (SUCCEEDED(hr = p(clsid, __uuidof(IClassFactory), reinterpret_cast<void**>(&pCF))))
            {
                hr = pCF->CreateInstance(nullptr, iid, ppv);
            }
        }
    }

    if (FAILED(hr) && hInst && !fFound)
    {
        CoFreeLibrary(hInst);
        return hr;
    }

    if (hInst && !fFound)
    {
        ExternalObject eo;
        eo.path = fullpath;
        eo.hInst = hInst;
        eo.clsid = clsid;
        s_extobjs.AddTail(eo);
    }

    return hr;
}

[[nodiscard]] HRESULT LoadExternalFilter(const LPCTSTR path, REFCLSID clsid, IBaseFilter** const ppBF)
{
    return LoadExternalObject(path, clsid, __uuidof(IBaseFilter), reinterpret_cast<void**>(ppBF));
}

[[nodiscard]] HRESULT LoadExternalPropertyPage(IPersist* const pP, REFCLSID clsid, IPropertyPage** const ppPP)
{
    CLSID clsid2{ GUID_NULL };
    if (FAILED(pP->GetClassID(&clsid2)))
    {
        return E_FAIL;
    }

    POSITION pos{ s_extobjs.GetHeadPosition() };
    while (pos)
    {
        const ExternalObject& eo{ s_extobjs.GetNext(pos) };
        if (eo.clsid == clsid2)
        {
            return LoadExternalObject(eo.path, clsid, __uuidof(IPropertyPage), reinterpret_cast<void**>(ppPP));
        }
    }

    return E_FAIL;
}

void UnloadExternalObjects()
{
    POSITION pos{ s_extobjs.GetHeadPosition() };
    while (pos)
    {
        const ExternalObject& eo{ s_extobjs.GetNext(pos) };
        CoFreeLibrary(eo.hInst);
    }
    s_extobjs.RemoveAll();
}

[[nodiscard]] CString MakeFullPath(const LPCTSTR path)
{
    CString full{ path };
    full.Replace('/', '\\');

    CString fn;
    fn.ReleaseBuffer(GetModuleFileName(AfxGetInstanceHandle(), fn.GetBuffer(MAX_PATH), MAX_PATH));
    CPath p{ fn };

    if ((full.GetLength() >= 2) && (full[0U] == '\\') && (full[1U] != '\\'))
    {
        p.StripToRoot();
        full = CString(static_cast<LPCTSTR>(p)) + full.Mid(1);
    }
    else if (full.Find(_T(":\\")) < 0)
    {
        p.RemoveFileSpec();
        p.AddBackslash();
        full = CString(static_cast<LPCTSTR>(p)) + full;
    }

    CPath c{ full };
    c.Canonicalize();
    return CString(static_cast<LPCTSTR>(c));
}

//

[[nodiscard]] CString GetMediaTypeName(const GUID& guid)
{
    CString ret{ guid == GUID_NULL
                     ? CString(_T("Any type"))
                     : CString(GuidNames[guid]) };

    if (ret == _T("FOURCC GUID"))
    {
        CString str;
        if (guid.Data1 >= 0x10000)
        {
            str.Format(_T("Video: %c%c%c%c"), (guid.Data1 >> 0) & 0xff, (guid.Data1 >> 8) & 0xff, (guid.Data1 >> 16) & 0xff, (guid.Data1 >> 24) & 0xff);
        }
        else
        {
            str.Format(_T("Audio: 0x%08x"), guid.Data1);
        }
        ret = str;
    }
    else if (ret == _T("Unknown GUID Name"))
    {
        std::array<WCHAR, 128U> null{ 0 };
        std::array<WCHAR, 128U> buff{};
        StringFromGUID2(GUID_NULL, null.data(), 127);
        ret = CString(CStringW(StringFromGUID2(guid, buff.data(), 127) ? buff.data() : null.data()));
    }

    return ret;
}

[[nodiscard]] GUID GUIDFromCString(CString str)
{
    GUID guid{ GUID_NULL };
    [[maybe_unused]] const HRESULT hr{ CLSIDFromString(CComBSTR(str), &guid) };
    ASSERT(SUCCEEDED(hr));
    return guid;
}

[[nodiscard]] HRESULT GUIDFromCString(CString str, GUID& guid)
{
    guid = GUID_NULL;
    return CLSIDFromString(CComBSTR(str), &guid);
}

[[nodiscard]] CString CStringFromGUID(const GUID& guid)
{
    std::array<WCHAR, 128U> null{ 0 };
    std::array<WCHAR, 128U> buff{};
    StringFromGUID2(GUID_NULL, null.data(), 127);
    return CString(StringFromGUID2(guid, buff.data(), 127) > 0 ? buff.data() : null.data());
}

[[nodiscard]] CStringW UTF8To16(const LPCSTR utf8)
{
    CStringW str;
    const int n{ MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0) - 1 };
    if (n < 0)
    {
        return str;
    }
    str.ReleaseBuffer(MultiByteToWideChar(CP_UTF8, 0, utf8, -1, str.GetBuffer(n), n + 1) - 1);
    return str;
}

[[nodiscard]] CStringA UTF16To8(const LPCWSTR utf16)
{
    CStringA str;
    const int n{ WideCharToMultiByte(CP_UTF8, 0, utf16, -1, nullptr, 0, nullptr, nullptr) - 1 };
    if (n < 0)
    {
        return str;
    }
    str.ReleaseBuffer(WideCharToMultiByte(CP_UTF8, 0, utf16, -1, str.GetBuffer(n), n + 1, nullptr, nullptr) - 1);
    return str;
}

struct IsoLang
{
    LPCSTR name, iso6392, iso6391;
    LCID lcid;
};
static std::array<IsoLang, 525U> s_isolangs{{
    // TODO : fill LCID !!!
    { "Abkhazian", "abk", "ab", 0 },
    { "Achinese", "ace", "", 0 },
    { "Acoli", "ach", "", 0 },
    { "Adangme", "ada", "", 0 },
    { "Afar", "aar", "aa", 0 },
    { "Afrihili", "afh", "", 0 },
    { "Afrikaans", "afr", "af", MAKELCID(MAKELANGID(LANG_AFRIKAANS, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Afro-Asiatic (Other)", "afa", "", 0 },
    { "Akan", "aka", "ak", 0 },
    { "Akkadian", "akk", "", 0 },
    { "Albanian", "alb", "sq", 0 },
    { "Albanian", "sqi", "sq", MAKELCID(MAKELANGID(LANG_ALBANIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Aleut", "ale", "", 0 },
    { "Algonquian languages", "alg", "", 0 },
    { "Altaic (Other)", "tut", "", 0 },
    { "Amharic", "amh", "am", 0 },
    { "Apache languages", "apa", "", 0 },
    { "Arabic", "ara", "ar", MAKELCID(MAKELANGID(LANG_ARABIC, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Aragonese", "arg", "an", 0 },
    { "Aramaic", "arc", "", 0 },
    { "Arapaho", "arp", "", 0 },
    { "Araucanian", "arn", "", 0 },
    { "Arawak", "arw", "", 0 },
    { "Armenian", "arm", "hy", MAKELCID(MAKELANGID(LANG_ARMENIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Armenian", "hye", "hy", MAKELCID(MAKELANGID(LANG_ARMENIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Artificial (Other)", "art", "", 0 },
    { "Assamese", "asm", "as", MAKELCID(MAKELANGID(LANG_ASSAMESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Asturian; Bable", "ast", "", 0 },
    { "Athapascan languages", "ath", "", 0 },
    { "Australian languages", "aus", "", 0 },
    { "Austronesian (Other)", "map", "", 0 },
    { "Avaric", "ava", "av", 0 },
    { "Avestan", "ave", "ae", 0 },
    { "Awadhi", "awa", "", 0 },
    { "Aymara", "aym", "ay", 0 },
    { "Azerbaijani", "aze", "az", MAKELCID(MAKELANGID(LANG_AZERI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Bable; Asturian", "ast", "", 0 },
    { "Balinese", "ban", "", 0 },
    { "Baltic (Other)", "bat", "", 0 },
    { "Baluchi", "bal", "", 0 },
    { "Bambara", "bam", "bm", 0 },
    { "Bamileke languages", "bai", "", 0 },
    { "Banda", "bad", "", 0 },
    { "Bantu (Other)", "bnt", "", 0 },
    { "Basa", "bas", "", 0 },
    { "Bashkir", "bak", "ba", MAKELCID(MAKELANGID(LANG_BASHKIR, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Basque", "baq", "eu", MAKELCID(MAKELANGID(LANG_BASQUE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Basque", "eus", "eu", MAKELCID(MAKELANGID(LANG_BASQUE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Batak (Indonesia)", "btk", "", 0 },
    { "Beja", "bej", "", 0 },
    { "Belarusian", "bel", "be", MAKELCID(MAKELANGID(LANG_BELARUSIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Bemba", "bem", "", 0 },
    { "Bengali", "ben", "bn", MAKELCID(MAKELANGID(LANG_BENGALI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Berber (Other)", "ber", "", 0 },
    { "Bhojpuri", "bho", "", 0 },
    { "Bihari", "bih", "bh", 0 },
    { "Bikol", "bik", "", 0 },
    { "Bini", "bin", "", 0 },
    { "Bislama", "bis", "bi", 0 },
    { "Bokm�l, Norwegian; Norwegian Bokm�l", "nob", "nb", 0 },
    { "Bosnian", "bos", "bs", 0 },
    { "Braj", "bra", "", 0 },
    { "Breton", "bre", "br", MAKELCID(MAKELANGID(LANG_BRETON, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Buginese", "bug", "", 0 },
    { "Bulgarian", "bul", "bg", MAKELCID(MAKELANGID(LANG_BULGARIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Buriat", "bua", "", 0 },
    { "Burmese", "bur", "my", 0 },
    { "Burmese", "mya", "my", 0 },
    { "Caddo", "cad", "", 0 },
    { "Carib", "car", "", 0 },
    { "Spanish; Castilian", "spa", "es", MAKELCID(MAKELANGID(LANG_SPANISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Catalan", "cat", "ca", MAKELCID(MAKELANGID(LANG_CATALAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Caucasian (Other)", "cau", "", 0 },
    { "Cebuano", "ceb", "", 0 },
    { "Celtic (Other)", "cel", "", 0 },
    { "Central American Indian (Other)", "cai", "", 0 },
    { "Chagatai", "chg", "", 0 },
    { "Chamic languages", "cmc", "", 0 },
    { "Chamorro", "cha", "ch", 0 },
    { "Chechen", "che", "ce", 0 },
    { "Cherokee", "chr", "", 0 },
    { "Chewa; Chichewa; Nyanja", "nya", "ny", 0 },
    { "Cheyenne", "chy", "", 0 },
    { "Chibcha", "chb", "", 0 },
    { "Chichewa; Chewa; Nyanja", "nya", "ny", 0 },
    { "Chinese", "chi", "zh", MAKELCID(MAKELANGID(LANG_CHINESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Chinese", "zho", "zh", 0 },
    { "Chinook jargon", "chn", "", 0 },
    { "Chipewyan", "chp", "", 0 },
    { "Choctaw", "cho", "", 0 },
    { "Chuang; Zhuang", "zha", "za", 0 },
    { "Church Slavic; Old Church Slavonic", "chu", "cu", 0 },
    { "Old Church Slavonic; Old Slavonic; ", "chu", "cu", 0 },
    { "Church Slavonic; Old Bulgarian; Church Slavic;", "chu", "cu", 0 },
    { "Old Slavonic; Church Slavonic; Old Bulgarian;", "chu", "cu", 0 },
    { "Church Slavic; Old Church Slavonic", "chu", "cu", 0 },
    { "Chuukese", "chk", "", 0 },
    { "Chuvash", "chv", "cv", 0 },
    { "Coptic", "cop", "", 0 },
    { "Cornish", "cor", "kw", 0 },
    { "Corsican", "cos", "co", MAKELCID(MAKELANGID(LANG_CORSICAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Cree", "cre", "cr", 0 },
    { "Creek", "mus", "", 0 },
    { "Creoles and pidgins (Other)", "crp", "", 0 },
    { "Creoles and pidgins,", "cpe", "", 0 },
    //   {"English-based (Other)", "", ""},
    { "Creoles and pidgins,", "cpf", "", 0 },
    //   {"French-based (Other)", "", ""},
    { "Creoles and pidgins,", "cpp", "", 0 },
    //   {"Portuguese-based (Other)", "", ""},
    { "Croatian", "scr", "hr", MAKELCID(MAKELANGID(LANG_CROATIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Croatian", "hrv", "hr", MAKELCID(MAKELANGID(LANG_CROATIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Cushitic (Other)", "cus", "", 0 },
    { "Czech", "cze", "cs", MAKELCID(MAKELANGID(LANG_CZECH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Czech", "ces", "cs", MAKELCID(MAKELANGID(LANG_CZECH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Dakota", "dak", "", 0 },
    { "Danish", "dan", "da", MAKELCID(MAKELANGID(LANG_DANISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Dargwa", "dar", "", 0 },
    { "Dayak", "day", "", 0 },
    { "Delaware", "del", "", 0 },
    { "Dinka", "din", "", 0 },
    { "Divehi", "div", "dv", MAKELCID(MAKELANGID(LANG_DIVEHI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Dogri", "doi", "", 0 },
    { "Dogrib", "dgr", "", 0 },
    { "Dravidian (Other)", "dra", "", 0 },
    { "Duala", "dua", "", 0 },
    { "Dutch; Flemish", "dut", "nl", MAKELCID(MAKELANGID(LANG_DUTCH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Dutch; Flemish", "nld", "nl", MAKELCID(MAKELANGID(LANG_DUTCH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Dutch, Middle (ca. 1050-1350)", "dum", "", 0 },
    { "Dyula", "dyu", "", 0 },
    { "Dzongkha", "dzo", "dz", 0 },
    { "Efik", "efi", "", 0 },
    { "Egyptian (Ancient)", "egy", "", 0 },
    { "Ekajuk", "eka", "", 0 },
    { "Elamite", "elx", "", 0 },
    { "English", "eng", "en", MAKELCID(MAKELANGID(LANG_ENGLISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "English, Middle (1100-1500)", "enm", "", 0 },
    { "English, Old (ca.450-1100)", "ang", "", 0 },
    { "Esperanto", "epo", "eo", 0 },
    { "Estonian", "est", "et", MAKELCID(MAKELANGID(LANG_ESTONIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Ewe", "ewe", "ee", 0 },
    { "Ewondo", "ewo", "", 0 },
    { "Fang", "fan", "", 0 },
    { "Fanti", "fat", "", 0 },
    { "Faroese", "fao", "fo", MAKELCID(MAKELANGID(LANG_FAEROESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Fijian", "fij", "fj", 0 },
    { "Finnish", "fin", "fi", MAKELCID(MAKELANGID(LANG_FINNISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Finno-Ugrian (Other)", "fiu", "", 0 },
    { "Flemish; Dutch", "dut", "nl", 0 },
    { "Flemish; Dutch", "nld", "nl", 0 },
    { "Fon", "fon", "", 0 },
    { "French", "fre", "fr", MAKELCID(MAKELANGID(LANG_FRENCH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "French", "fra*", "fr", MAKELCID(MAKELANGID(LANG_FRENCH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "French", "fra", "fr", MAKELCID(MAKELANGID(LANG_FRENCH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "French, Middle (ca.1400-1600)", "frm", "", 0 },
    { "French, Old (842-ca.1400)", "fro", "", 0 },
    { "Frisian", "fry", "fy", MAKELCID(MAKELANGID(LANG_FRISIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Friulian", "fur", "", 0 },
    { "Fulah", "ful", "ff", 0 },
    { "Ga", "gaa", "", 0 },
    { "Gaelic; Scottish Gaelic", "gla", "gd", MAKELCID(MAKELANGID(LANG_GALICIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Gallegan", "glg", "gl", 0 },
    { "Ganda", "lug", "lg", 0 },
    { "Gayo", "gay", "", 0 },
    { "Gbaya", "gba", "", 0 },
    { "Geez", "gez", "", 0 },
    { "Georgian", "geo", "ka", MAKELCID(MAKELANGID(LANG_GEORGIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Georgian", "kat", "ka", MAKELCID(MAKELANGID(LANG_GEORGIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "German", "ger", "de", MAKELCID(MAKELANGID(LANG_GERMAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "German", "deu", "de", MAKELCID(MAKELANGID(LANG_GERMAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "German, Low; Saxon, Low; Low German; Low Saxon", "nds", "", 0 },
    { "German, Middle High (ca.1050-1500)", "gmh", "", 0 },
    { "German, Old High (ca.750-1050)", "goh", "", 0 },
    { "Germanic (Other)", "gem", "", 0 },
    { "Gikuyu; Kikuyu", "kik", "ki", 0 },
    { "Gilbertese", "gil", "", 0 },
    { "Gondi", "gon", "", 0 },
    { "Gorontalo", "gor", "", 0 },
    { "Gothic", "got", "", 0 },
    { "Grebo", "grb", "", 0 },
    { "Greek, Ancient (to 1453)", "grc", "", MAKELCID(MAKELANGID(LANG_GREEK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Greek, Modern (1453-)", "gre", "el", MAKELCID(MAKELANGID(LANG_GREEK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Greek, Modern (1453-)", "ell", "el", MAKELCID(MAKELANGID(LANG_GREEK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Greenlandic; Kalaallisut", "kal", "kl", MAKELCID(MAKELANGID(LANG_GREENLANDIC, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Guarani", "grn", "gn", 0 },
    { "Gujarati", "guj", "gu", MAKELCID(MAKELANGID(LANG_GUJARATI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Gwich�in", "gwi", "", 0 },
    { "Haida", "hai", "", 0 },
    { "Hausa", "hau", "ha", MAKELCID(MAKELANGID(LANG_HAUSA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Hawaiian", "haw", "", 0 },
    { "Hebrew", "heb", "he", MAKELCID(MAKELANGID(LANG_HEBREW, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Herero", "her", "hz", 0 },
    { "Hiligaynon", "hil", "", 0 },
    { "Himachali", "him", "", 0 },
    { "Hindi", "hin", "hi", MAKELCID(MAKELANGID(LANG_HINDI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Hiri Motu", "hmo", "ho", 0 },
    { "Hittite", "hit", "", 0 },
    { "Hmong", "hmn", "", 0 },
    { "Hungarian", "hun", "hu", MAKELCID(MAKELANGID(LANG_HUNGARIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Hupa", "hup", "", 0 },
    { "Iban", "iba", "", 0 },
    { "Icelandic", "ice", "is", MAKELCID(MAKELANGID(LANG_ICELANDIC, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Icelandic", "isl", "is", MAKELCID(MAKELANGID(LANG_ICELANDIC, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Ido", "ido", "io", 0 },
    { "Igbo", "ibo", "ig", MAKELCID(MAKELANGID(LANG_IGBO, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Ijo", "ijo", "", 0 },
    { "Iloko", "ilo", "", 0 },
    { "Inari Sami", "smn", "", 0 },
    { "Indic (Other)", "inc", "", 0 },
    { "Indo-European (Other)", "ine", "", 0 },
    { "Indonesian", "ind", "id", MAKELCID(MAKELANGID(LANG_INDONESIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Ingush", "inh", "", 0 },
    { "Interlingua (International", "ina", "ia", 0 },
    //   {"Auxiliary Language Association)", "", ""},
    { "Interlingue", "ile", "ie", 0 },
    { "Inuktitut", "iku", "iu", MAKELCID(MAKELANGID(LANG_INUKTITUT, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Inupiaq", "ipk", "ik", 0 },
    { "Iranian (Other)", "ira", "", 0 },
    { "Irish", "gle", "ga", MAKELCID(MAKELANGID(LANG_IRISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Irish, Middle (900-1200)", "mga", "", MAKELCID(MAKELANGID(LANG_IRISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Irish, Old (to 900)", "sga", "", MAKELCID(MAKELANGID(LANG_IRISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Iroquoian languages", "iro", "", 0 },
    { "Italian", "ita", "it", MAKELCID(MAKELANGID(LANG_ITALIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Japanese", "jpn", "ja", MAKELCID(MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Javanese", "jav", "jv", 0 },
    { "Judeo-Arabic", "jrb", "", 0 },
    { "Judeo-Persian", "jpr", "", 0 },
    { "Kabardian", "kbd", "", 0 },
    { "Kabyle", "kab", "", 0 },
    { "Kachin", "kac", "", 0 },
    { "Kalaallisut; Greenlandic", "kal", "kl", 0 },
    { "Kamba", "kam", "", 0 },
    { "Kannada", "kan", "kn", MAKELCID(MAKELANGID(LANG_KANNADA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Kanuri", "kau", "kr", 0 },
    { "Kara-Kalpak", "kaa", "", 0 },
    { "Karen", "kar", "", 0 },
    { "Kashmiri", "kas", "ks", MAKELCID(MAKELANGID(LANG_KASHMIRI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Kawi", "kaw", "", 0 },
    { "Kazakh", "kaz", "kk", MAKELCID(MAKELANGID(LANG_KAZAK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Khasi", "kha", "", 0 },
    { "Khmer", "khm", "km", MAKELCID(MAKELANGID(LANG_KHMER, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Khoisan (Other)", "khi", "", 0 },
    { "Khotanese", "kho", "", 0 },
    { "Kikuyu; Gikuyu", "kik", "ki", 0 },
    { "Kimbundu", "kmb", "", 0 },
    { "Kinyarwanda", "kin", "rw", MAKELCID(MAKELANGID(LANG_KINYARWANDA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Kirghiz", "kir", "ky", 0 },
    { "Komi", "kom", "kv", 0 },
    { "Kongo", "kon", "kg", 0 },
    { "Konkani", "kok", "", MAKELCID(MAKELANGID(LANG_KONKANI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Korean", "kor", "ko", MAKELCID(MAKELANGID(LANG_KOREAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Kosraean", "kos", "", 0 },
    { "Kpelle", "kpe", "", 0 },
    { "Kru", "kro", "", 0 },
    { "Kuanyama; Kwanyama", "kua", "kj", 0 },
    { "Kumyk", "kum", "", 0 },
    { "Kurdish", "kur", "ku", 0 },
    { "Kurukh", "kru", "", 0 },
    { "Kutenai", "kut", "", 0 },
    { "Kwanyama, Kuanyama", "kua", "kj", 0 },
    { "Ladino", "lad", "", 0 },
    { "Lahnda", "lah", "", 0 },
    { "Lamba", "lam", "", 0 },
    { "Lao", "lao", "lo", MAKELCID(MAKELANGID(LANG_LAO, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Latin", "lat", "la", 0 },
    { "Latvian", "lav", "lv", MAKELCID(MAKELANGID(LANG_LATVIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Letzeburgesch; Luxembourgish", "ltz", "lb", 0 },
    { "Lezghian", "lez", "", 0 },
    { "Limburgan; Limburger; Limburgish", "lim", "li", 0 },
    { "Limburger; Limburgan; Limburgish;", "lim", "li", 0 },
    { "Limburgish; Limburger; Limburgan", "lim", "li", 0 },
    { "Lingala", "lin", "ln", 0 },
    { "Lithuanian", "lit", "lt", MAKELCID(MAKELANGID(LANG_LITHUANIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Low German; Low Saxon; German, Low; Saxon, Low", "nds", "", 0 },
    { "Low Saxon; Low German; Saxon, Low; German, Low", "nds", "", 0 },
    { "Lozi", "loz", "", 0 },
    { "Luba-Katanga", "lub", "lu", 0 },
    { "Luba-Lulua", "lua", "", 0 },
    { "Luiseno", "lui", "", 0 },
    { "Lule Sami", "smj", "", 0 },
    { "Lunda", "lun", "", 0 },
    { "Luo (Kenya and Tanzania)", "luo", "", 0 },
    { "Lushai", "lus", "", 0 },
    { "Luxembourgish; Letzeburgesch", "ltz", "lb", MAKELCID(MAKELANGID(LANG_LUXEMBOURGISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Macedonian", "mac", "mk", MAKELCID(MAKELANGID(LANG_MACEDONIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Macedonian", "mkd", "mk", MAKELCID(MAKELANGID(LANG_MACEDONIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Madurese", "mad", "", 0 },
    { "Magahi", "mag", "", 0 },
    { "Maithili", "mai", "", 0 },
    { "Makasar", "mak", "", 0 },
    { "Malagasy", "mlg", "mg", 0 },
    { "Malay", "may", "ms", MAKELCID(MAKELANGID(LANG_MALAY, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Malay", "msa", "ms", MAKELCID(MAKELANGID(LANG_MALAY, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Malayalam", "mal", "ml", MAKELCID(MAKELANGID(LANG_MALAYALAM, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Maltese", "mlt", "mt", MAKELCID(MAKELANGID(LANG_MALTESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Manchu", "mnc", "", 0 },
    { "Mandar", "mdr", "", 0 },
    { "Mandingo", "man", "", 0 },
    { "Manipuri", "mni", "", MAKELCID(MAKELANGID(LANG_MANIPURI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Manobo languages", "mno", "", 0 },
    { "Manx", "glv", "gv", 0 },
    { "Maori", "mao", "mi", MAKELCID(MAKELANGID(LANG_MAORI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Maori", "mri", "mi", MAKELCID(MAKELANGID(LANG_MAORI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Marathi", "mar", "mr", MAKELCID(MAKELANGID(LANG_MARATHI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Mari", "chm", "", 0 },
    { "Marshallese", "mah", "mh", 0 },
    { "Marwari", "mwr", "", 0 },
    { "Masai", "mas", "", 0 },
    { "Mayan languages", "myn", "", 0 },
    { "Mende", "men", "", 0 },
    { "Micmac", "mic", "", 0 },
    { "Minangkabau", "min", "", 0 },
    { "Miscellaneous languages", "mis", "", 0 },
    { "Mohawk", "moh", "", MAKELCID(MAKELANGID(LANG_MOHAWK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Moldavian", "mol", "mo", 0 },
    { "Mon-Khmer (Other)", "mkh", "", 0 },
    { "Mongo", "lol", "", 0 },
    { "Mongolian", "mon", "mn", MAKELCID(MAKELANGID(LANG_MONGOLIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Mossi", "mos", "", 0 },
    { "Multiple languages", "mul", "", 0 },
    { "Munda languages", "mun", "", 0 },
    { "Nahuatl", "nah", "", 0 },
    { "Nauru", "nau", "na", 0 },
    { "Navaho, Navajo", "nav", "nv", 0 },
    { "Navajo; Navaho", "nav", "nv", 0 },
    { "Ndebele, North", "nde", "nd", 0 },
    { "Ndebele, South", "nbl", "nr", 0 },
    { "Ndonga", "ndo", "ng", 0 },
    { "Neapolitan", "nap", "", 0 },
    { "Nepali", "nep", "ne", MAKELCID(MAKELANGID(LANG_NEPALI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Newari", "new", "", 0 },
    { "Nias", "nia", "", 0 },
    { "Niger-Kordofanian (Other)", "nic", "", 0 },
    { "Nilo-Saharan (Other)", "ssa", "", 0 },
    { "Niuean", "niu", "", 0 },
    { "Norse, Old", "non", "", 0 },
    { "North American Indian (Other)", "nai", "", 0 },
    { "Northern Sami", "sme", "se", 0 },
    { "North Ndebele", "nde", "nd", 0 },
    { "Norwegian", "nor", "no", MAKELCID(MAKELANGID(LANG_NORWEGIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Norwegian Bokm�l; Bokm�l, Norwegian", "nob", "nb", MAKELCID(MAKELANGID(LANG_NORWEGIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Norwegian Nynorsk; Nynorsk, Norwegian", "nno", "nn", MAKELCID(MAKELANGID(LANG_NORWEGIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Nubian languages", "nub", "", 0 },
    { "Nyamwezi", "nym", "", 0 },
    { "Nyanja; Chichewa; Chewa", "nya", "ny", 0 },
    { "Nyankole", "nyn", "", 0 },
    { "Nynorsk, Norwegian; Norwegian Nynorsk", "nno", "nn", 0 },
    { "Nyoro", "nyo", "", 0 },
    { "Nzima", "nzi", "", 0 },
    { "Occitan (post 1500},; Proven�al", "oci", "oc", MAKELCID(MAKELANGID(LANG_OCCITAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Ojibwa", "oji", "oj", 0 },
    { "Old Bulgarian; Old Slavonic; Church Slavonic;", "chu", "cu", 0 },
    { "Oriya", "ori", "or", 0 },
    { "Oromo", "orm", "om", 0 },
    { "Osage", "osa", "", 0 },
    { "Ossetian; Ossetic", "oss", "os", 0 },
    { "Ossetic; Ossetian", "oss", "os", 0 },
    { "Otomian languages", "oto", "", 0 },
    { "Pahlavi", "pal", "", 0 },
    { "Palauan", "pau", "", 0 },
    { "Pali", "pli", "pi", 0 },
    { "Pampanga", "pam", "", 0 },
    { "Pangasinan", "pag", "", 0 },
    { "Panjabi", "pan", "pa", 0 },
    { "Papiamento", "pap", "", 0 },
    { "Papuan (Other)", "paa", "", 0 },
    { "Persian", "per", "fa", MAKELCID(MAKELANGID(LANG_PERSIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Persian", "fas", "fa", MAKELCID(MAKELANGID(LANG_PERSIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Persian, Old (ca.600-400 B.C.)", "peo", "", 0 },
    { "Philippine (Other)", "phi", "", 0 },
    { "Phoenician", "phn", "", 0 },
    { "Pohnpeian", "pon", "", 0 },
    { "Polish", "pol", "pl", MAKELCID(MAKELANGID(LANG_POLISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Portuguese", "por", "pt", MAKELCID(MAKELANGID(LANG_PORTUGUESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Prakrit languages", "pra", "", 0 },
    { "Proven�al; Occitan (post 1500)", "oci", "oc", 0 },
    { "Proven�al, Old (to 1500)", "pro", "", 0 },
    { "Pushto", "pus", "ps", 0 },
    { "Quechua", "que", "qu", MAKELCID(MAKELANGID(LANG_QUECHUA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Raeto-Romance", "roh", "rm", 0 },
    { "Rajasthani", "raj", "", 0 },
    { "Rapanui", "rap", "", 0 },
    { "Rarotongan", "rar", "", 0 },
    { "Reserved for local use", "qaa-qtz", "", 0 },
    { "Romance (Other)", "roa", "", 0 },
    { "Romanian", "rum", "ro", MAKELCID(MAKELANGID(LANG_ROMANIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Romanian", "ron", "ro", MAKELCID(MAKELANGID(LANG_ROMANIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Romany", "rom", "", 0 },
    { "Rundi", "run", "rn", 0 },
    { "Russian", "rus", "ru", MAKELCID(MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Salishan languages", "sal", "", 0 },
    { "Samaritan Aramaic", "sam", "", 0 },
    { "Sami languages (Other)", "smi", "", 0 },
    { "Samoan", "smo", "sm", 0 },
    { "Sandawe", "sad", "", 0 },
    { "Sango", "sag", "sg", 0 },
    { "Sanskrit", "san", "sa", MAKELCID(MAKELANGID(LANG_SANSKRIT, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Santali", "sat", "", 0 },
    { "Sardinian", "srd", "sc", 0 },
    { "Sasak", "sas", "", 0 },
    { "Saxon, Low; German, Low; Low Saxon; Low German", "nds", "", 0 },
    { "Scots", "sco", "", 0 },
    { "Scottish Gaelic; Gaelic", "gla", "gd", 0 },
    { "Selkup", "sel", "", 0 },
    { "Semitic (Other)", "sem", "", 0 },
    { "Serbian", "scc", "sr", MAKELCID(MAKELANGID(LANG_SERBIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Serbian", "srp", "sr", MAKELCID(MAKELANGID(LANG_SERBIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Serer", "srr", "", 0 },
    { "Shan", "shn", "", 0 },
    { "Shona", "sna", "sn", 0 },
    { "Sichuan Yi", "iii", "ii", 0 },
    { "Sidamo", "sid", "", 0 },
    { "Sign languages", "sgn", "", 0 },
    { "Siksika", "bla", "", 0 },
    { "Sindhi", "snd", "sd", MAKELCID(MAKELANGID(LANG_SINDHI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Sinhalese", "sin", "si", MAKELCID(MAKELANGID(LANG_SINHALESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Sino-Tibetan (Other)", "sit", "", 0 },
    { "Siouan languages", "sio", "", 0 },
    { "Skolt Sami", "sms", "", 0 },
    { "Slave (Athapascan)", "den", "", 0 },
    { "Slavic (Other)", "sla", "", 0 },
    { "Slovak", "slo", "sk", MAKELCID(MAKELANGID(LANG_SLOVAK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Slovak", "slk", "sk", MAKELCID(MAKELANGID(LANG_SLOVAK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Slovenian", "slv", "sl", MAKELCID(MAKELANGID(LANG_SLOVENIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Sogdian", "sog", "", 0 },
    { "Somali", "som", "so", 0 },
    { "Songhai", "son", "", 0 },
    { "Soninke", "snk", "", 0 },
    { "Sorbian languages", "wen", "", 0 },
    { "Sotho, Northern", "nso", "", MAKELCID(MAKELANGID(LANG_SOTHO, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Sotho, Southern", "sot", "st", MAKELCID(MAKELANGID(LANG_SOTHO, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "South American Indian (Other)", "sai", "", 0 },
    { "Southern Sami", "sma", "", 0 },
    { "South Ndebele", "nbl", "nr", 0 },
    { "Spanish; Castilian", "spa", "es", MAKELCID(MAKELANGID(LANG_SPANISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Sukuma", "suk", "", 0 },
    { "Sumerian", "sux", "", 0 },
    { "Sundanese", "sun", "su", 0 },
    { "Susu", "sus", "", 0 },
    { "Swahili", "swa", "sw", MAKELCID(MAKELANGID(LANG_SWAHILI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Swati", "ssw", "ss", 0 },
    { "Swedish", "swe", "sv", MAKELCID(MAKELANGID(LANG_SWEDISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Syriac", "syr", "", MAKELCID(MAKELANGID(LANG_SYRIAC, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tagalog", "tgl", "tl", 0 },
    { "Tahitian", "tah", "ty", 0 },
    { "Tai (Other)", "tai", "", 0 },
    { "Tajik", "tgk", "tg", MAKELCID(MAKELANGID(LANG_TAJIK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tamashek", "tmh", "", 0 },
    { "Tamil", "tam", "ta", MAKELCID(MAKELANGID(LANG_TAMIL, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tatar", "tat", "tt", MAKELCID(MAKELANGID(LANG_TATAR, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Telugu", "tel", "te", MAKELCID(MAKELANGID(LANG_TELUGU, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tereno", "ter", "", 0 },
    { "Tetum", "tet", "", 0 },
    { "Thai", "tha", "th", MAKELCID(MAKELANGID(LANG_THAI, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tibetan", "tib", "bo", MAKELCID(MAKELANGID(LANG_TIBETAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tibetan", "bod", "bo", MAKELCID(MAKELANGID(LANG_TIBETAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tigre", "tig", "", 0 },
    { "Tigrinya", "tir", "ti", MAKELCID(MAKELANGID(LANG_TIGRIGNA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Timne", "tem", "", 0 },
    { "Tiv", "tiv", "", 0 },
    { "Tlingit", "tli", "", 0 },
    { "Tok Pisin", "tpi", "", 0 },
    { "Tokelau", "tkl", "", 0 },
    { "Tonga (Nyasa)", "tog", "", 0 },
    { "Tonga (Tonga Islands)", "ton", "to", 0 },
    { "Tsimshian", "tsi", "", 0 },
    { "Tsonga", "tso", "ts", 0 },
    { "Tswana", "tsn", "tn", MAKELCID(MAKELANGID(LANG_TSWANA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tumbuka", "tum", "", 0 },
    { "Tupi languages", "tup", "", 0 },
    { "Turkish", "tur", "tr", MAKELCID(MAKELANGID(LANG_TURKISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Turkish, Ottoman (1500-1928)", "ota", "", MAKELCID(MAKELANGID(LANG_TURKISH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Turkmen", "tuk", "tk", MAKELCID(MAKELANGID(LANG_TURKMEN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Tuvalu", "tvl", "", 0 },
    { "Tuvinian", "tyv", "", 0 },
    { "Twi", "twi", "tw", 0 },
    { "Ugaritic", "uga", "", 0 },
    { "Uighur", "uig", "ug", MAKELCID(MAKELANGID(LANG_UIGHUR, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Ukrainian", "ukr", "uk", MAKELCID(MAKELANGID(LANG_UKRAINIAN, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Umbundu", "umb", "", 0 },
    { "Undetermined", "und", "", 0 },
    { "Urdu", "urd", "ur", MAKELCID(MAKELANGID(LANG_URDU, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Uzbek", "uzb", "uz", MAKELCID(MAKELANGID(LANG_UZBEK, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Vai", "vai", "", 0 },
    { "Venda", "ven", "ve", 0 },
    { "Vietnamese", "vie", "vi", MAKELCID(MAKELANGID(LANG_VIETNAMESE, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Volapuk", "vol", "vo", 0 },
    { "Votic", "vot", "", 0 },
    { "Wakashan languages", "wak", "", 0 },
    { "Walamo", "wal", "", 0 },
    { "Walloon", "wln", "wa", 0 },
    { "Waray", "war", "", 0 },
    { "Washo", "was", "", 0 },
    { "Welsh", "wel", "cy", MAKELCID(MAKELANGID(LANG_WELSH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Welsh", "cym", "cy", MAKELCID(MAKELANGID(LANG_WELSH, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Wolof", "wol", "wo", MAKELCID(MAKELANGID(LANG_WOLOF, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Xhosa", "xho", "xh", MAKELCID(MAKELANGID(LANG_XHOSA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Yakut", "sah", "", MAKELCID(MAKELANGID(LANG_YAKUT, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Yao", "yao", "", 0 },
    { "Yapese", "yap", "", 0 },
    { "Yiddish", "yid", "yi", 0 },
    { "Yoruba", "yor", "yo", MAKELCID(MAKELANGID(LANG_YORUBA, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Yupik languages", "ypk", "", 0 },
    { "Zande", "znd", "", 0 },
    { "Zapotec", "zap", "", 0 },
    { "Zenaga", "zen", "", 0 },
    { "Zhuang; Chuang", "zha", "za", 0 },
    { "Zulu", "zul", "zu", MAKELCID(MAKELANGID(LANG_ZULU, SUBLANG_DEFAULT), SORT_DEFAULT) },
    { "Zuni", "zun", "", 0 },
    { "Classical Newari", "nwc", "", 0 },
    { "Klingon", "tlh", "", 0 },
    { "Blin", "byn", "", 0 },
    { "Lojban", "jbo", "", 0 },
    { "Lower Sorbian", "dsb", "", 0 },
    { "Upper Sorbian", "hsb", "", 0 },
    { "Kashubian", "csb", "", 0 },
    { "Crimean Turkish", "crh", "", 0 },
    { "Erzya", "myv", "", 0 },
    { "Moksha", "mdf", "", 0 },
    { "Karachay-Balkar", "krc", "", 0 },
    { "Adyghe", "ady", "", 0 },
    { "Udmurt", "udm", "", 0 },
    { "Dargwa", "dar", "", 0 },
    { "Ingush", "inh", "", 0 },
    { "Nogai", "nog", "", 0 },
    { "Haitian", "hat", "ht", 0 },
    { "Kalmyk", "xal", "", 0 },
    { "", "", "", 0 },
    { "No subtitles", "---", "", static_cast<LCID>(LCID_NOSUBTITLES) },
}};

[[nodiscard]] CString ISO6391ToLanguage(const LPCSTR code)
{
    std::array<CHAR, 2U + 1U> tmp{};
    std::strncpy(tmp.data(), code, 2);
    tmp[2U] = 0;
    _strlwr(tmp.data());
    for (int i{ 0 }, j{ static_cast<int>(s_isolangs.size()) }; i < j; ++i)
    {
        if (!std::strcmp(s_isolangs[i].iso6391, tmp.data()))
        {
            CString ret{ CString(CStringA(s_isolangs[i].name)) };
            const int semi{ ret.Find(';') };
            if (semi > 0)
            {
                ret = ret.Left(semi);
            }
            return ret;
        }
    }
    return (_T(""));
}

[[nodiscard]] CString ISO6392ToLanguage(const LPCSTR code)
{
    std::array<CHAR, 3U + 1U> tmp{};
    std::strncpy(tmp.data(), code, 3);
    tmp[3U] = 0;
    _strlwr(tmp.data());
    for (int i{ 0 }, j{ static_cast<int>(s_isolangs.size()) }; i < j; ++i)
    {
        if (!std::strcmp(s_isolangs[i].iso6392, tmp.data()))
        {
            CString ret{ CString(CStringA(s_isolangs[i].name)) };
            const int semi{ ret.Find(';') };
            if (semi > 0)
            {
                ret = ret.Left(semi);
            }
            return ret;
        }
    }
    return CString(code);
}

[[nodiscard]] LCID ISO6391ToLcid(const LPCSTR code)
{
    std::array<CHAR, 3U + 1U> tmp{};
    strncpy_s(tmp.data(), tmp.size(), code, 3);
    tmp[3U] = 0;
    _strlwr_s(tmp.data(), tmp.size());
    for (std::ptrdiff_t i{ 0 }, j{ static_cast<std::ptrdiff_t>(s_isolangs.size()) }; i < j; ++i)
    {
        if (!std::strcmp(s_isolangs[i].iso6391, code))
        {
            return s_isolangs[i].lcid;
        }
    }
    return 0;
}

[[nodiscard]] LCID ISO6392ToLcid(const LPCSTR code)
{
    std::array<CHAR, 3U + 1U> tmp{};
    strncpy_s(tmp.data(), tmp.size(), code, 3);
    tmp[3U] = 0;
    _strlwr_s(tmp.data(), tmp.size());
    for (std::ptrdiff_t i{ 0 }, j{ static_cast<std::ptrdiff_t>(s_isolangs.size()) }; i < j; ++i)
    {
        if (!std::strcmp(s_isolangs[i].iso6392, tmp.data()))
        {
            return s_isolangs[i].lcid;
        }
    }
    return 0;
}

[[nodiscard]] CString ISO6391To6392(const LPCSTR code)
{
    std::array<CHAR, 2U + 1U> tmp{};
    std::strncpy(tmp.data(), code, 2);
    tmp[2U] = 0;
    _strlwr(tmp.data());
    for (int i{ 0 }, j{ static_cast<int>(s_isolangs.size()) }; i < j; ++i)
    {
        if (!std::strcmp(s_isolangs[i].iso6391, tmp.data()))
        {
            return CString(CStringA(s_isolangs[i].iso6392));
        }
    }
    return _T("");
}

[[nodiscard]] CString ISO6392To6391(const LPCSTR code)
{
    std::array<CHAR, 3U + 1U> tmp{};
    std::strncpy(tmp.data(), code, 3);
    tmp[3U] = 0;
    _strlwr(tmp.data());
    for (int i{ 0 }, j{ static_cast<int>(s_isolangs.size()) }; i < j; ++i)
    {
        if (!std::strcmp(s_isolangs[i].iso6392, tmp.data()))
        {
            return CString(CStringA(s_isolangs[i].iso6391));
        }
    }
    return _T("");
}

[[nodiscard]] CString LanguageToISO6392(const LPCTSTR lang)
{
    CString str{ lang };
    str.MakeLower();
    for (int i{ 0 }, j{ static_cast<int>(s_isolangs.size()) }; i < j; ++i)
    {
        CAtlList<CString> sl;
        Explode(CString(s_isolangs[i].name), sl, ';');
        POSITION pos{ sl.GetHeadPosition() };
        while (pos)
        {
            if (!str.CompareNoCase(sl.GetNext(pos)))
            {
                return CString(s_isolangs[i].iso6392);
            }
        }
    }
    return _T("");
}

[[nodiscard]] int MakeAACInitData(BYTE* const pData, const int profile, int freq, const int channels)

{
    int srate_idx;

    if (92017 <= freq)
    {
        srate_idx = 0;
    }
    else if (75132 <= freq)
    {
        srate_idx = 1;
    }
    else if (55426 <= freq)
    {
        srate_idx = 2;
    }
    else if (46009 <= freq)
    {
        srate_idx = 3;
    }
    else if (37566 <= freq)
    {
        srate_idx = 4;
    }
    else if (27713 <= freq)
    {
        srate_idx = 5;
    }
    else if (23004 <= freq)
    {
        srate_idx = 6;
    }
    else if (18783 <= freq)
    {
        srate_idx = 7;
    }
    else if (13856 <= freq)
    {
        srate_idx = 8;
    }
    else if (11502 <= freq)
    {
        srate_idx = 9;
    }
    else if (9391 <= freq)
    {
        srate_idx = 10;
    }
    else
    {
        srate_idx = 11;
    }

    pData[0U] = ((std::abs(profile) + 1) << 3) | ((srate_idx & 0xe) >> 1);
    pData[1U] = ((srate_idx & 0x1) << 7) | (channels << 3);

    int ret{ 2 };

    if (profile < 0)
    {
        freq *= 2;

        if (92017 <= freq)
        {
            srate_idx = 0;
        }
        else if (75132 <= freq)
        {
            srate_idx = 1;
        }
        else if (55426 <= freq)
        {
            srate_idx = 2;
        }
        else if (46009 <= freq)
        {
            srate_idx = 3;
        }
        else if (37566 <= freq)
        {
            srate_idx = 4;
        }
        else if (27713 <= freq)
        {
            srate_idx = 5;
        }
        else if (23004 <= freq)
        {
            srate_idx = 6;
        }
        else if (18783 <= freq)
        {
            srate_idx = 7;
        }
        else if (13856 <= freq)
        {
            srate_idx = 8;
        }
        else if (11502 <= freq)
        {
            srate_idx = 9;
        }
        else if (9391 <= freq)
        {
            srate_idx = 10;
        }
        else
        {
            srate_idx = 11;
        }

        pData[2U] = 0x2B7 >> 3;
        pData[3U] = static_cast<BYTE>(((0x2B7 << 5) | 5) & 0xFF);
        pData[4U] = (1 << 7) | (srate_idx << 3);

        ret = 5;
    }

    return (ret);
}

[[nodiscard]] BOOL CFileGetStatus(const LPCTSTR lpszFileName, CFileStatus& status)
{
    try
    {
        return CFile::GetStatus(lpszFileName, status);
    }
    catch (CException* e)
    {
        // MFCBUG: E_INVALIDARG / "Parameter is incorrect" is thrown for certain cds (vs2003)
        // http://groups.google.co.uk/groups?hl=en&lr=&ie=UTF-8&threadm=OZuXYRzWDHA.536%40TK2MSFTNGP10.phx.gbl&rnum=1&prev=/groups%3Fhl%3Den%26lr%3D%26ie%3DISO-8859-1
        TRACE(_T("CFile::GetStatus has thrown an exception\n"));
        e->Delete();
        return false;
    }
}

// filter registration helpers

[[nodiscard]] bool DeleteRegKey(const LPCTSTR pszKey, const LPCTSTR pszSubkey)
{
    bool bOK{ false };

    HKEY hKey;
    LONG ec{ ::RegOpenKeyEx(HKEY_CLASSES_ROOT, pszKey, 0, KEY_ALL_ACCESS, &hKey) };
    if (ec == ERROR_SUCCESS)
    {
        if (pszSubkey != 0)
        {
            ec = ::RegDeleteKey(hKey, pszSubkey);
        }

        bOK = (ec == ERROR_SUCCESS);

        ::RegCloseKey(hKey);
    }

    return bOK;
}

[[nodiscard]] bool SetRegKeyValue(const LPCTSTR pszKey, const LPCTSTR pszSubkey, const LPCTSTR pszValueName, const LPCTSTR pszValue)
{
    bool bOK{ false };

    CString szKey{ pszKey };
    if (pszSubkey != 0)
    {
        szKey += CString(_T("\\")) + pszSubkey;
    }

    HKEY hKey;
    LONG ec{ ::RegCreateKeyEx(HKEY_CLASSES_ROOT, szKey, 0, 0, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, 0, &hKey, 0) };
    if (ec == ERROR_SUCCESS)
    {
        if (pszValue != 0)
        {
            ec = ::RegSetValueEx(hKey, pszValueName, 0, REG_SZ,
                                 reinterpret_cast<BYTE*>(const_cast<LPTSTR>(pszValue)),
                                 (_tcslen(pszValue) + 1) * sizeof(TCHAR));
        }

        bOK = (ec == ERROR_SUCCESS);

        ::RegCloseKey(hKey);
    }

    return bOK;
}

[[nodiscard]] bool SetRegKeyValue(const LPCTSTR pszKey, const LPCTSTR pszSubkey, const LPCTSTR pszValue)
{
    return SetRegKeyValue(pszKey, pszSubkey, 0, pszValue);
}

void RegisterSourceFilter(const CLSID& clsid, const GUID& subtype2, const LPCTSTR chkbytes, LPCTSTR ext, ...)
{
    const CString null{ CStringFromGUID(GUID_NULL) };
    const CString majortype{ CStringFromGUID(MEDIATYPE_Stream) };
    const CString subtype{ CStringFromGUID(subtype2) };

    static_cast<void>(SetRegKeyValue(_T("Media Type\\") + majortype, subtype, _T("0"), chkbytes));
    static_cast<void>(SetRegKeyValue(_T("Media Type\\") + majortype, subtype, _T("Source Filter"), CStringFromGUID(clsid)));

    static_cast<void>(DeleteRegKey(_T("Media Type\\") + null, subtype));

    va_list marker;
    va_start(marker, ext);
    for (; ext; ext = va_arg(marker, LPCTSTR))
    {
        static_cast<void>(DeleteRegKey(_T("Media Type\\Extensions"), ext));
    }
    va_end(marker);
}

void RegisterSourceFilter(const CLSID& clsid, const GUID& subtype2, const CAtlList<CString>& chkbytes, LPCTSTR ext, ...)
{
    const CString null{ CStringFromGUID(GUID_NULL) };
    const CString majortype{ CStringFromGUID(MEDIATYPE_Stream) };
    const CString subtype{ CStringFromGUID(subtype2) };

    POSITION pos{ chkbytes.GetHeadPosition() };
    for (int i{ 0 }; pos; ++i)
    {
        CString idx;
        idx.Format(_T("%d"), i);
        static_cast<void>(SetRegKeyValue(_T("Media Type\\") + majortype, subtype, idx, chkbytes.GetNext(pos)));
    }

    static_cast<void>(SetRegKeyValue(_T("Media Type\\") + majortype, subtype, _T("Source Filter"), CStringFromGUID(clsid)));

    static_cast<void>(DeleteRegKey(_T("Media Type\\") + null, subtype));

    va_list marker;
    va_start(marker, ext);
    for (; ext; ext = va_arg(marker, LPCTSTR))
    {
        static_cast<void>(DeleteRegKey(_T("Media Type\\Extensions"), ext));
    }
    va_end(marker);
}

void UnRegisterSourceFilter(const GUID& subtype)
{
    static_cast<void>(DeleteRegKey(_T("Media Type\\") + CStringFromGUID(MEDIATYPE_Stream), CStringFromGUID(subtype)));
}

// hour, minute, second, millisec
[[nodiscard]] CString ReftimeToString(const REFERENCE_TIME& rtVal)
{
    CString strTemp;
    const LONGLONG llTotalMs{ ConvertToMilliseconds(rtVal) };
    const int lHour{ static_cast<int>((llTotalMs / (1000 * 60 * 60))) };
    const int lMinute{ (llTotalMs / (1000 * 60)) % 60 };
    const int lSecond{ (llTotalMs / 1000) % 60 };
    const int lMillisec{ llTotalMs % 1000 };
    strTemp.Format(_T("%02d:%02d:%02d,%03d"), lHour, lMinute, lSecond, lMillisec);
    return strTemp;
}

// hour, minute, second (round)
[[nodiscard]] CString ReftimeToString2(const REFERENCE_TIME& rtVal)
{
    CString strTemp;
    const LONGLONG seconds{ (rtVal + 5000000) / 10000000 };
    const int lHour{ static_cast<int>((seconds / 3600)) };
    const int lMinute{ static_cast<int>((seconds / 60 % 60)) };
    const int lSecond{ static_cast<int>((seconds % 60)) };

    strTemp.Format(_T("%02d:%02d:%02d"), lHour, lMinute, lSecond);
    return strTemp;
}

[[nodiscard]] CString DVDtimeToString(const DVD_HMSF_TIMECODE& rtVal, const bool bAlwaysShowHours)
{
    CString strTemp;
    if ((rtVal.bHours > 0) || bAlwaysShowHours)
    {
        strTemp.Format(_T("%02d:%02d:%02d"), rtVal.bHours, rtVal.bMinutes, rtVal.bSeconds);
    }
    else
    {
        strTemp.Format(_T("%02d:%02d"), rtVal.bMinutes, rtVal.bSeconds);
    }
    return strTemp;
}

[[nodiscard]] REFERENCE_TIME StringToReftime(const LPCTSTR strVal)
{
    REFERENCE_TIME rt{ 0 };
    int lHour{ 0 };
    int lMinute{ 0 };
    int lSecond{ 0 };
    int lMillisec{ 0 };

    if (_stscanf_s(strVal, _T("%02d:%02d:%02d,%03d"), &lHour, &lMinute, &lSecond, &lMillisec) == 4)
    {
        rt = ((((lHour * 24) + lMinute) * 60 + lSecond) * MILLISECONDS + lMillisec) * (UNITS / MILLISECONDS);
    }

    return rt;
}

const double Rec601_Kr{ 0.299 };
const double Rec601_Kb{ 0.114 };
const double Rec601_Kg{ 0.587 };
[[nodiscard]] COLORREF YCrCbToRGB_Rec601(const BYTE Y, const BYTE Cr, const BYTE Cb)
{

    const double rp{ Y + 2 * (Cr - 128) * (1.0 - Rec601_Kr) };
    const double gp{ Y - 2 * (Cb - 128) * (1.0 - Rec601_Kb) * Rec601_Kb / Rec601_Kg - 2 * (Cr - 128) * (1.0 - Rec601_Kr) * Rec601_Kr / Rec601_Kg };
    const double bp{ Y + 2 * (Cb - 128) * (1.0 - Rec601_Kb) };

    return RGB(std::fabs(rp), std::fabs(gp), std::fabs(bp));
}

[[nodiscard]] DWORD YCrCbToRGB_Rec601(const BYTE A, const BYTE Y, const BYTE Cr, const BYTE Cb)
{

    const double rp{ Y + 2 * (Cr - 128) * (1.0 - Rec601_Kr) };
    const double gp{ Y - 2 * (Cb - 128) * (1.0 - Rec601_Kb) * Rec601_Kb / Rec601_Kg - 2 * (Cr - 128) * (1.0 - Rec601_Kr) * Rec601_Kr / Rec601_Kg };
    const double bp{ Y + 2 * (Cb - 128) * (1.0 - Rec601_Kb) };

    return D3DCOLOR_ARGB(A, static_cast<BYTE>(std::fabs(rp)), static_cast<BYTE>(std::fabs(gp)), static_cast<BYTE>(std::fabs(bp)));
}


const double Rec709_Kr{ 0.2125 };
const double Rec709_Kb{ 0.0721 };
const double Rec709_Kg{ 0.7154 };

[[nodiscard]] COLORREF YCrCbToRGB_Rec709(const BYTE Y, const BYTE Cr, const BYTE Cb)
{

    const double rp{ Y + 2 * (Cr - 128) * (1.0 - Rec709_Kr) };
    const double gp{ Y - 2 * (Cb - 128) * (1.0 - Rec709_Kb) * Rec709_Kb / Rec709_Kg - 2 * (Cr - 128) * (1.0 - Rec709_Kr) * Rec709_Kr / Rec709_Kg };
    const double bp{ Y + 2 * (Cb - 128) * (1.0 - Rec709_Kb) };

    return RGB(std::fabs(rp), std::fabs(gp), std::fabs(bp));
}

[[nodiscard]] DWORD YCrCbToRGB_Rec709(const BYTE A, const BYTE Y, const BYTE Cr, const BYTE Cb)
{

    const double rp{ Y + 2 * (Cr - 128) * (1.0 - Rec709_Kr) };
    const double gp{ Y - 2 * (Cb - 128) * (1.0 - Rec709_Kb) * Rec709_Kb / Rec709_Kg - 2 * (Cr - 128) * (1.0 - Rec709_Kr) * Rec709_Kr / Rec709_Kg };
    const double bp{ Y + 2 * (Cb - 128) * (1.0 - Rec709_Kb) };

    return D3DCOLOR_ARGB(A, static_cast<BYTE>(std::fabs(rp)), static_cast<BYTE>(std::fabs(gp)), static_cast<BYTE>(std::fabs(bp)));
}
