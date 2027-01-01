#pragma once

#include "../subtitles/flyweight_base_types.h"

class CMemSubPic;
interface IXySubRenderFrame;

class XySubRenderFrameWrapper : public CUnknown, public IXySubRenderFrame
{
public:
    XySubRenderFrameWrapper(CMemSubPic* const inner_obj, const CRect& output_rect, const CRect& clip_rect,
                            const ULONGLONG id,
                            HRESULT* phr = nullptr);
    virtual ~XySubRenderFrameWrapper() {}

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetOutputRect(RECT* outputRect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClipRect(RECT* clipRect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetXyColorSpace(int* xyColorSpace);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmapCount(int* count);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmap(int index, ULONGLONG* id, POINT* position, SIZE* size, LPCVOID* pixels, int* pitch);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmapExtra(int index, LPVOID extra_info);

private:
    CComPtr<CMemSubPic> m_inner_obj;
    CRect m_output_rect, m_clip_rect;
    ULONGLONG m_id;
};

class XySubRenderFrameWrapper2 : public CUnknown, public IXySubRenderFrame
{
public:
    XySubRenderFrameWrapper2(IXySubRenderFrame* const inner_obj, const ULONGLONG context_id);
    virtual ~XySubRenderFrameWrapper2() {}

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetOutputRect(RECT* outputRect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClipRect(RECT* clipRect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetXyColorSpace(int* xyColorSpace);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmapCount(int* count);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmap(int index, ULONGLONG* id, POINT* position, SIZE* size, LPCVOID* pixels, int* pitch);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmapExtra(int index, LPVOID extra_info);

private:
    CComPtr<IXySubRenderFrame> m_inner_obj;
    CAtlArray<ULONGLONG> m_ids;
};

#ifdef SUBTITLE_FRAME_DUMP_FILE
HRESULT DumpSubRenderFrame(IXySubRenderFrame* const sub, const char* const filename);
[[nodiscard]] HRESULT DumpToBitmap(IXySubRenderFrame* const sub, const LPCTSTR filename, const bool dump_alpha_channel, const bool dump_rgb_bmp, const DWORD background_color);
#endif
