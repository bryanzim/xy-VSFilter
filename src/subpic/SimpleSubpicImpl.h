#pragma once

#include "ISimpleSubPic.h"

struct IXySubRenderFrame;

class SimpleSubpic : public CUnknown, public ISimpleSubPic
{
public:
    SimpleSubpic(IXySubRenderFrame* const sub_render_frame, const int alpha_blt_dst_type);
    ~SimpleSubpic();

public:
    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP AlphaBlt(SubPicDesc* target);

private:
    struct Bitmap
    {
        ULONGLONG id;
        LPCVOID pixels;
        POINT pos;
        SIZE size;
        int pitch;
        XyPlannerFormatExtra extra;
    };

private:
    SimpleSubpic(const SimpleSubpic&);
    void operator=(const SimpleSubpic&) const;

    [[nodiscard]] HRESULT AlphaBltAnv12_P010_P210(SubPicDesc* const target, const Bitmap& src, const bool is422);
    [[nodiscard]] HRESULT AlphaBltAnv12_Nv12(SubPicDesc* const target, const Bitmap& src);
    [[nodiscard]] HRESULT AlphaBlt(SubPicDesc* target, const Bitmap& src);
    HRESULT ConvertColorSpace();
    void SubsampleAndInterlace(const int index, Bitmap* const bitmap, const bool u_first);
    void SubsampleAndInterlace422(const int index, Bitmap* const bitmap, const bool u_first);

private:
    CComPtr<IXySubRenderFrame> m_sub_render_frame;

    CAtlArray<Bitmap> m_bitmap;
    CAtlArray<BYTE*> m_buffers;

    int m_bitmap_count;
    int m_alpha_blt_dst_type;
};
