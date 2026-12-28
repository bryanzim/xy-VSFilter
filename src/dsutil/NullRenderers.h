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

#include <atlcoll.h>

class CNullRenderer : public CBaseRenderer
{
protected:
    HRESULT DoRenderSample(IMediaSample* pSample) { return S_OK; }

public:
    CNullRenderer(REFCLSID clsid, TCHAR* const pName, const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("579883A0-4E2D-481F-9436-467AAFAB7DE8")) CNullVideoRenderer : public CNullRenderer
{
protected:
    HRESULT CheckMediaType(const CMediaType* pmt);

public:
    CNullVideoRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("DD9ED57D-6ABF-42E8-89A2-11D04798DC58")) CNullUVideoRenderer : public CNullRenderer
{
protected:
    HRESULT CheckMediaType(const CMediaType* pmt);

public:
    CNullUVideoRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("0C38BDFD-8C17-4E00-A344-F89397D3E22A")) CNullAudioRenderer : public CNullRenderer
{
protected:
    HRESULT CheckMediaType(const CMediaType* pmt);

public:
    CNullAudioRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("64A45125-7343-4772-9DA4-179FAC9D462C")) CNullUAudioRenderer : public CNullRenderer
{
protected:
    HRESULT CheckMediaType(const CMediaType* pmt);

public:
    CNullUAudioRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("655D7613-C26C-4A25-BBBD-3C9C516122CC")) CNullTextRenderer : public CBaseFilter, public CCritSec
{
    class CTextInputPin : public CBaseInputPin
    {
    public:
        CTextInputPin(CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
            : CBaseInputPin(NAME("CTextInputPin"), pFilter, pLock, phr, L"In") {}
        [[nodiscard]] HRESULT CheckMediaType(const CMediaType* pmt);
    };

    CAutoPtr<CTextInputPin> m_pInput;

public:
    CNullTextRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
    [[nodiscard]] int GetPinCount() { return static_cast<int>(!!m_pInput); }
    [[nodiscard]] CBasePin* GetPin(int n) { return n == 0 ? static_cast<CBasePin*>(m_pInput) : nullptr; }
};
