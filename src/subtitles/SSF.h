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

#include "..\subpic\ISubPic.h"
#include ".\libssf\SubtitleFile.h"
#include ".\libssf\Renderer.h"

#pragma once

namespace ssf
{
    class __declspec(uuid("E0593632-0AB7-47CA-8BE1-E9D2A6A4825E")) CRenderer : public CSubPicProviderImpl, public ISubStream
    {
        CString m_fn, m_name;
        CAutoPtr<SubtitleFile> m_file;
        CAutoPtr<Renderer> m_renderer;

    public:
        explicit CRenderer(CCritSec* const pLock);
        virtual ~CRenderer();

        [[nodiscard]] bool Open(CString fn, CString name = _T(""));
        [[nodiscard]] bool Open(InputStream& s, CString name);

        void Append(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, LPCWSTR str);

        [[nodiscard]] DECLARE_IUNKNOWN
            DECLSPEC_NOTHROW STDMETHODIMP
            NonDelegatingQueryInterface(REFIID riid, void** ppv);

        // ISubPicProvider
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetStartPosition(REFERENCE_TIME rt, double fps);
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetNext(POSITION pos);
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStart(POSITION pos, double fps);
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStop(POSITION pos, double fps);
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsAnimated(POSITION pos);
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Render(SubPicDesc& spd, REFERENCE_TIME rt, double fps, RECT& bbox);

        // IPersist
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClassID(CLSID* pClassID);

        // ISubStream
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStreamCount();
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStreamInfo(int i, WCHAR** ppName, LCID* pLCID);
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStream();
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetStream(int iStream);
        DECLSPEC_NOTHROW STDMETHODIMP Reload();
    };

}
