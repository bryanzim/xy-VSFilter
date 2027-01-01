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

#include "SubPicImpl.h"

// CMemSubPic

using CUINT8 = const UINT8;
using PCUINT8 = const UINT8*;

class CMemSubPic : public CSubPicExImpl
{
public:
    static void AlphaBltYv12Luma(byte* dst, const int dst_pitch, const int w, const int h, const byte* sub, const byte* alpha, const int sub_pitch);
    static void AlphaBltYv12LumaC(byte* dst, const int dst_pitch, const int w, const int h, const byte* sub, const byte* alpha, const int sub_pitch);

    static void AlphaBltYv12Chroma(byte* dst, const int dst_pitch, const int w, const int chroma_h, const byte* sub_chroma,
                                   const byte* alpha, const int sub_pitch);
    static void AlphaBltYv12ChromaC(byte* dst, const int dst_pitch, const int w, const int chroma_h, const byte* sub_chroma,
                                    const byte* alpha, const int sub_pitch);
    static void AlphaBltYv16Chroma(byte* dst, const int dst_pitch, const int w, const int chroma_h, const byte* sub_chroma,
                                   const byte* alpha, const int sub_pitch);
    static void AlphaBltYv16ChromaC(byte* dst, const int dst_pitch, const int w, const int chroma_h, const byte* sub_chroma,
                                    const byte* alpha, const int sub_pitch);

    [[nodiscard]] static HRESULT AlphaBltAnv12_P010(const BYTE* src_a, const BYTE* src_y, const BYTE* src_uv, const int src_pitch,
                                                    BYTE* dst_y, BYTE* const dst_uv, const int dst_pitch,
                                                    const int w, const int h);
    [[nodiscard]] static HRESULT AlphaBltAnv12_P010_C(const BYTE* src_a, const BYTE* src_y, const BYTE* src_uv, const int src_pitch,
                                                      BYTE* dst_y, BYTE* const dst_uv, const int dst_pitch,
                                                      const int w, const int h);
    [[nodiscard]] static HRESULT AlphaBltAnv12_P210(const BYTE* src_a, const BYTE* src_y, const BYTE* src_uv, const int src_pitch,
                                                    BYTE* dst_y, BYTE* const dst_uv, const int dst_pitch,
                                                    const int w, const int h);
    [[nodiscard]] static HRESULT AlphaBltAnv12_P210_C(const BYTE* src_a, const BYTE* src_y, const BYTE* src_uv, const int src_pitch,
                                                      BYTE* dst_y, BYTE* const dst_uv, const int dst_pitch,
                                                      const int w, const int h);
    [[nodiscard]] static HRESULT AlphaBltAnv12_Nv12(const BYTE* src_a, const BYTE* const src_y, const BYTE* src_uv, const int src_pitch,
                                                    BYTE* const dst_y, BYTE* const dst_uv, const int dst_pitch,
                                                    const int w, const int h);
    [[nodiscard]] static HRESULT AlphaBltAnv12_Nv12_C(const BYTE* src_a, const BYTE* const src_y, const BYTE* src_uv, const int src_pitch,
                                                      BYTE* const dst_y, BYTE* const dst_uv, const int dst_pitch,
                                                      const int w, const int h);

    static void AlphaBlt_YUY2(const int w, const int h, BYTE* const d, const int dstpitch, const PCUINT8 s, const int srcpitch);
    static void AlphaBlt_Packed444(const int w, const int h, BYTE* const d, const int dstpitch, const PCUINT8 s, const int srcpitch, const int dst_type);

    static void SubsampleAndInterlace(BYTE* dst, const BYTE* u, const BYTE* v, const int h, const int w, const int pitch);
    static void SubsampleAndInterlaceC(BYTE* dst, const BYTE* u, const BYTE* v, const int h, const int w, const int pitch);
    static void SubsampleAndInterlace_422(BYTE* dst, const BYTE* u, const BYTE* v, const int h, const int w, const int pitch);
    static void SubsampleAndInterlace_422_C(BYTE* dst, const BYTE* u, const BYTE* v, const int h, const int w, const int pitch);

public:
    CMemSubPic(SubPicDesc& spd, const int alpha_blt_dst_type);
    virtual ~CMemSubPic();

    // ISubPic
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetDesc(SubPicDesc& spd) const;
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP ClearDirtyRect(DWORD color);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Lock(SubPicDesc& spd);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP AlphaBlt(const RECT* pSrc, const RECT* pDst, SubPicDesc* pTarget);

    // ISubPicEx
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CopyTo(ISubPicEx* pSubPic);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP UnlockEx(CAtlList<CRect>* dirtyRectList);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetDirtyRectEx(CAtlList<CRect>* dirtyRectList);

    //
    [[nodiscard]] HRESULT FlipAlphaValue(const CRect& dirtyRect);

protected:
    bool converted;

    int m_alpha_blt_dst_type;

    SubPicDesc m_spd;

protected:
    DECLSPEC_NOTHROW STDMETHODIMP_(void*) GetObject() const; // returns SubPicDesc*

    [[nodiscard]] HRESULT AlphaBltAxyuAxyv_P010(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltAxyuAxyv_P210(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltAxyuAxyv_Yv12(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltAxyuAxyv_Yv16(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltAxyuAxyv_Yv24(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltAxyuAxyv_Nv12(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltAnv12_P010_P210(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget, const bool is422);
    [[nodiscard]] HRESULT AlphaBltAnv12_Nv12(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);
    [[nodiscard]] HRESULT AlphaBltOther(const RECT* const pSrc, const RECT* const pDst, SubPicDesc* const pTarget);

    [[nodiscard]] HRESULT UnlockRGBA_YUV(CAtlList<CRect>* const dirtyRectList);
    [[nodiscard]] HRESULT UnlockOther(CAtlList<CRect>* const dirtyRectList);

    void SubsampleAndInterlace(const CRect& cRect, const bool u_first);
    void SubsampleAndInterlace_422(const CRect& cRect, const bool u_first);

    friend class XySubRenderFrameWrapper;
};

// CMemSubPicAllocator

class CMemSubPicAllocator : public CSubPicExAllocatorImpl
{
    int m_type;
    int m_alpha_blt_dst_type;
    CSize m_maxsize;

    [[nodiscard]] bool AllocEx(const bool fStatic, ISubPicEx** ppSubPic);

public:
    CMemSubPicAllocator(const int alpha_blt_dst_type, const SIZE maxsize, const int type = -1);
};
