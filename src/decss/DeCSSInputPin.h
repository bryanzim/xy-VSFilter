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

#include <array>

class CDeCSSInputPin : public CTransformInputPin, public IKsPropertySet
{
    int m_varient;
    std::array<BYTE, 10U> m_Challenge{};
    std::array<BYTE, 5U> m_KeyCheck{};
    std::array<BYTE, 10U> m_Key{};
    std::array<BYTE, 6U> m_DiscKey{};
    std::array<BYTE, 6U> m_TitleKey{};

protected:
    // return S_FALSE here if you don't want the base class
    // to call CTransformFilter::Receive with this sample
    virtual HRESULT Transform(IMediaSample* pSample) { return S_OK; }

public:
    CDeCSSInputPin(TCHAR* const pObjectName, CTransformFilter* const pFilter, HRESULT* const phr, const LPWSTR pName);

    DECLARE_IUNKNOWN
    DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    void StripPacket(BYTE*& p, long& len);

    // IMemInputPin
    DECLSPEC_NOTHROW STDMETHODIMP Receive(IMediaSample* pSample);

    // IKsPropertySet
    DECLSPEC_NOTHROW STDMETHODIMP Set(REFGUID PropSet, ULONG Id, LPVOID InstanceData, ULONG InstanceLength, LPVOID PropertyData, ULONG DataLength);
    DECLSPEC_NOTHROW STDMETHODIMP Get(REFGUID PropSet, ULONG Id, LPVOID InstanceData, ULONG InstanceLength, LPVOID PropertyData, ULONG DataLength, ULONG* pBytesReturned);
    DECLSPEC_NOTHROW STDMETHODIMP QuerySupported(REFGUID PropSet, ULONG Id, ULONG* pTypeSupport);
};