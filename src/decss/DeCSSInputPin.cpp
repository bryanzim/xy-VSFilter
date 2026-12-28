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
#include <atlbase.h>
#include <streams.h>
#include <dvdmedia.h>
#include <ks.h>
#include <ksmedia.h>
#include "DeCSSInputPin.h"
#include "..\dsutil\DSUtil.h"
#include "CSSauth.h"
#include "CSSscramble.h"

#include <initguid.h>
#include "..\..\include\moreuuids.h"

//
// CDeCSSInputPin
//

CDeCSSInputPin::CDeCSSInputPin(TCHAR* const pObjectName, CTransformFilter* const pFilter, HRESULT* const phr, const LPWSTR pName)
    : CTransformInputPin(pObjectName, pFilter, phr, pName)
{
    m_varient = -1;
    m_Challenge.fill(0);
    m_KeyCheck.fill(0);
    m_DiscKey.fill(0);
    m_TitleKey.fill(0);
}

DECLSPEC_NOTHROW STDMETHODIMP CDeCSSInputPin::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    CheckPointer(ppv, E_POINTER);

    return QI(IKsPropertySet) __super::NonDelegatingQueryInterface(riid, ppv);
}

// IMemInputPin

DECLSPEC_NOTHROW STDMETHODIMP CDeCSSInputPin::Receive(IMediaSample* pSample)
{
    const long len{ pSample->GetActualDataLength() };

    BYTE* p{ nullptr };
    if (SUCCEEDED(pSample->GetPointer(&p)) && (len > 0))
    {
        BYTE* base{ p };

        if ((m_mt.majortype == MEDIATYPE_DVD_ENCRYPTED_PACK) && (len == 2048) && (p[0x14U] & 0x30))
        {
            CSSdescramble(p, m_TitleKey.data());
            p[0x14U] &= ~0x30;

            if (CComQIPtr<IMediaSample2> pMS2{ pSample })
            {
                AM_SAMPLE2_PROPERTIES props;
                std::memset(&props, 0, sizeof(props));
                if (SUCCEEDED(pMS2->GetProperties(sizeof(props), reinterpret_cast<BYTE*>(&props))) && (props.dwTypeSpecificFlags & AM_UseNewCSSKey))
                {
                    props.dwTypeSpecificFlags &= ~AM_UseNewCSSKey;
                    pMS2->SetProperties(sizeof(props), reinterpret_cast<BYTE*>(&props));
                }
            }
        }
    }

    const HRESULT hr{ Transform(pSample) };

    return hr == S_OK ? __super::Receive(pSample) : hr == S_FALSE ? S_OK
                                                                  : hr;
}

void CDeCSSInputPin::StripPacket(BYTE*& p, long& len)
{
    GUID majortype{ m_mt.majortype };

    if ((majortype == MEDIATYPE_MPEG2_PACK) || (majortype == MEDIATYPE_DVD_ENCRYPTED_PACK))
    {
        if ((len > 0) && ((*reinterpret_cast<DWORD*>(p)) == 0xba010000)) // MEDIATYPE_*_PACK
        {
            len -= 14;
            p += 14;
            if (int stuffing{ (p[-1] & 7) })
            {
                len -= stuffing;
                p += stuffing;
            }
            majortype = MEDIATYPE_MPEG2_PES;
        }
    }

    if (majortype == MEDIATYPE_MPEG2_PES)
    {
        if ((len > 0) && ((*reinterpret_cast<DWORD*>(p)) == 0xbb010000))
        {
            len -= 4;
            p += 4;
            const int hdrlen{ ((p[0U] << 8) | p[1U]) + 2 };
            len -= hdrlen;
            p += hdrlen;
        }
    }

    if (majortype == MEDIATYPE_MPEG2_PES)
    {
        if ((len > 0) && (((*reinterpret_cast<DWORD*>(p) & 0xf0ffffff) == 0xe0010000) || ((*reinterpret_cast<DWORD*>(p) & 0xe0ffffff) == 0xc0010000) || ((*reinterpret_cast<DWORD*>(p) & 0xbdffffff) == 0xbd010000))) // PES
        {
            const bool ps1{ (*reinterpret_cast<DWORD*>(p) & 0xbdffffff) == 0xbd010000 };

            len -= 4;
            p += 4;
            int expected{ ((p[0U] << 8) | p[1U]) };
            len -= 2;
            p += 2;
            BYTE* const p0{ p };

            for (int i{ 0 }; (i < 16) && (*p == 0xff); ++i, --len, ++p)
            {
                ;
            }

            if ((*p & 0xc0) == 0x80) // mpeg2
            {
                len -= 2;
                p += 2;
                len -= *p + 1;
                p += *p + 1;
            }
            else // mpeg1
            {
                if ((*p & 0xc0) == 0x40)
                {
                    len -= 2;
                    p += 2;
                }

                if (((*p & 0x30) == 0x30) || ((*p & 0x30) == 0x20))
                {
                    bool pts{ !!(*p & 0x20) }, dts{ !!(*p & 0x10) };
                    if (pts)
                    {
                        len -= 5;
                    }
                    p += 5;
                    if (dts)
                    {
                        ASSERT((*p & 0xf0) == 0x10);
                        len -= 5;
                        p += 5;
                    }
                }
                else
                {
                    --len;
                    ++p;
                }
            }

            if (ps1)
            {
                --len;
                ++p;
                if (m_mt.subtype == MEDIASUBTYPE_DVD_LPCM_AUDIO)
                {
                    len -= 6;
                    p += 6;
                }
                else if ((m_mt.subtype == MEDIASUBTYPE_DOLBY_AC3) || (m_mt.subtype == MEDIASUBTYPE_WAVE_DOLBY_AC3) || (m_mt.subtype == MEDIASUBTYPE_DTS) || (m_mt.subtype == MEDIASUBTYPE_WAVE_DTS))
                {
                    len -= 3;
                    p += 3;
                }
            }

            if (expected > 0)
            {
                expected -= (p - p0);
                len = min(expected, len);
            }
        }
    }

    if (len < 0)
    {
        ASSERT(0);
        len = 0;
    }
}

// IKsPropertySet

DECLSPEC_NOTHROW STDMETHODIMP CDeCSSInputPin::Set(REFGUID PropSet, const ULONG Id, LPVOID pInstanceData, const ULONG InstanceLength, LPVOID pPropertyData, const ULONG DataLength)
{
    if (PropSet != AM_KSPROPSETID_CopyProt)
    {
        return E_NOTIMPL;
    }

    switch (Id)
    {
    case AM_PROPERTY_COPY_MACROVISION:
        break;
    case AM_PROPERTY_DVDCOPY_CHLG_KEY: // 3. auth: receive drive nonce word, also store and encrypt the buskey made up of the two nonce words
    {
        AM_DVDCOPY_CHLGKEY* const pChlgKey{ reinterpret_cast<AM_DVDCOPY_CHLGKEY*>(pPropertyData) };
        for (int i{ 0 }; i < 10; ++i)
        {
            m_Challenge[i] = pChlgKey->ChlgKey[9 - i];
        }

        CSSkey2(m_varient, m_Challenge.data(), &m_Key[5U]);

        CSSbuskey(m_varient, m_Key.data(), m_KeyCheck.data());
    }
    break;
    case AM_PROPERTY_DVDCOPY_DISC_KEY: // 5. receive the disckey
    {
        AM_DVDCOPY_DISCKEY* const pDiscKey{ reinterpret_cast<AM_DVDCOPY_DISCKEY*>(pPropertyData) }; // pDiscKey->DiscKey holds the disckey encrypted with itself and the 408 disckeys encrypted with the playerkeys

        bool fSuccess{ false };

        for (int j{ 0 }; j < g_nPlayerKeys; ++j)
        {
            for (int k{ 1 }; k < 409; ++k)
            {
                std::array<BYTE, 6U> DiscKey{};
                for (int i{ 0 }; i < 5; ++i)
                {
                    DiscKey[static_cast<std::size_t>(i)] = pDiscKey->DiscKey[k * 5 + i] ^ m_KeyCheck[static_cast<std::size_t>(4 - i)];
                }
                DiscKey[5U] = 0;

                CSSdisckey(DiscKey.data(), g_PlayerKeys[j].data());

                std::array<BYTE, 6U> Hash{};
                for (int i{ 0 }; i < 5; ++i)
                {
                    Hash[static_cast<std::size_t>(i)] = pDiscKey->DiscKey[i] ^ m_KeyCheck[static_cast<std::size_t>(4 - i)];
                }
                Hash[5U] = 0;

                CSSdisckey(Hash.data(), DiscKey.data());

                if (!std::memcmp(Hash.data(), DiscKey.data(), 6))
                {
                    std::memcpy(m_DiscKey.data(), DiscKey.data(), 6);
                    j = g_nPlayerKeys;
                    fSuccess = true;
                    break;
                }
            }
        }

        if (!fSuccess)
        {
            return E_FAIL;
        }
    }
    break;
    case AM_PROPERTY_DVDCOPY_DVD_KEY1: // 2. auth: receive our drive-encrypted nonce word and decrypt it for verification
    {
        AM_DVDCOPY_BUSKEY* const pKey1{ reinterpret_cast<AM_DVDCOPY_BUSKEY*>(pPropertyData) };
        for (int i{ 0 }; i < 5; ++i)
        {
            m_Key[i] = pKey1->BusKey[4 - i];
        }

        m_varient = -1;

        for (int i{ 31 }; i >= 0; --i)
        {
            CSSkey1(i, m_Challenge.data(), m_KeyCheck.data());

            if (std::memcmp(m_KeyCheck.data(), m_Key.data(), 5) == 0)
            {
                m_varient = i;
            }
        }
    }
    break;
    case AM_PROPERTY_DVDCOPY_REGION:
        break;
    case AM_PROPERTY_DVDCOPY_SET_COPY_STATE:
        break;
    case AM_PROPERTY_DVDCOPY_TITLE_KEY: // 6. receive the title key and decrypt it with the disc key
    {
        AM_DVDCOPY_TITLEKEY* const pTitleKey{ reinterpret_cast<AM_DVDCOPY_TITLEKEY*>(pPropertyData) };
        for (int i{ 0 }; i < 5; ++i)
        {
            m_TitleKey[i] = pTitleKey->TitleKey[i] ^ m_KeyCheck[4 - i];
        }
        m_TitleKey[5U] = 0;
        CSStitlekey(m_TitleKey.data(), m_DiscKey.data());
    }
    break;
    default:
        return E_PROP_ID_UNSUPPORTED;
    }

    return S_OK;
}

DECLSPEC_NOTHROW STDMETHODIMP CDeCSSInputPin::Get(REFGUID PropSet, const ULONG Id, LPVOID pInstanceData, const ULONG InstanceLength, LPVOID pPropertyData, const ULONG DataLength, ULONG* pBytesReturned)
{
    if (PropSet != AM_KSPROPSETID_CopyProt)
    {
        return E_NOTIMPL;
    }

    switch (Id)
    {
    case AM_PROPERTY_DVDCOPY_CHLG_KEY: // 1. auth: send our nonce word
    {
        AM_DVDCOPY_CHLGKEY* const pChlgKey{ reinterpret_cast<AM_DVDCOPY_CHLGKEY*>(pPropertyData) };
        for (int i{ 0 }; i < 10; ++i)
        {
            pChlgKey->ChlgKey[i] = 9 - (m_Challenge[i] = i);
        }
        *pBytesReturned = sizeof(AM_DVDCOPY_CHLGKEY);
    }
    break;
    case AM_PROPERTY_DVDCOPY_DEC_KEY2: // 4. auth: send back the encrypted drive nonce word to finish the authentication
    {
        AM_DVDCOPY_BUSKEY* const pKey2{ reinterpret_cast<AM_DVDCOPY_BUSKEY*>(pPropertyData) };
        for (int i{ 0 }; i < 5; ++i)
        {
            pKey2->BusKey[4 - i] = m_Key[5 + i];
        }
        *pBytesReturned = sizeof(AM_DVDCOPY_BUSKEY);
    }
    break;
    case AM_PROPERTY_DVDCOPY_REGION: {
        DVD_REGION* const pRegion{ reinterpret_cast<DVD_REGION*>(pPropertyData) };
        pRegion->RegionData = 0;
        pRegion->SystemRegion = 0;
        *pBytesReturned = sizeof(DVD_REGION);
    }
    break;
    case AM_PROPERTY_DVDCOPY_SET_COPY_STATE: {
        AM_DVDCOPY_SET_COPY_STATE* const pState{ reinterpret_cast<AM_DVDCOPY_SET_COPY_STATE*>(pPropertyData) };
        pState->DVDCopyState = AM_DVDCOPYSTATE_AUTHENTICATION_REQUIRED;
        *pBytesReturned = sizeof(AM_DVDCOPY_SET_COPY_STATE);
    }
    break;
    default:
        return E_PROP_ID_UNSUPPORTED;
    }

    return S_OK;
}

DECLSPEC_NOTHROW STDMETHODIMP CDeCSSInputPin::QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* pTypeSupport)
{
    if (PropSet != AM_KSPROPSETID_CopyProt)
    {
        return E_NOTIMPL;
    }

    switch (Id)
    {
    case AM_PROPERTY_COPY_MACROVISION:
        *pTypeSupport = KSPROPERTY_SUPPORT_SET;
        break;
    case AM_PROPERTY_DVDCOPY_CHLG_KEY:
        *pTypeSupport = KSPROPERTY_SUPPORT_GET | KSPROPERTY_SUPPORT_SET;
        break;
    case AM_PROPERTY_DVDCOPY_DEC_KEY2:
        *pTypeSupport = KSPROPERTY_SUPPORT_GET;
        break;
    case AM_PROPERTY_DVDCOPY_DISC_KEY:
        *pTypeSupport = KSPROPERTY_SUPPORT_SET;
        break;
    case AM_PROPERTY_DVDCOPY_DVD_KEY1:
        *pTypeSupport = KSPROPERTY_SUPPORT_SET;
        break;
    case AM_PROPERTY_DVDCOPY_REGION:
        *pTypeSupport = KSPROPERTY_SUPPORT_GET | KSPROPERTY_SUPPORT_SET;
        break;
    case AM_PROPERTY_DVDCOPY_SET_COPY_STATE:
        *pTypeSupport = KSPROPERTY_SUPPORT_GET | KSPROPERTY_SUPPORT_SET;
        break;
    case AM_PROPERTY_DVDCOPY_TITLE_KEY:
        *pTypeSupport = KSPROPERTY_SUPPORT_SET;
        break;
    default:
        return E_PROP_ID_UNSUPPORTED;
    }

    return S_OK;
}