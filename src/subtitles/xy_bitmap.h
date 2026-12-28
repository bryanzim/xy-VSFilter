#ifndef __XY_BITMAP_674EB983_2A49_432D_A750_62C3B3E9DA67_H__
#define __XY_BITMAP_674EB983_2A49_432D_A750_62C3B3E9DA67_H__

#include <atltypes.h>
#include <boost/shared_ptr.hpp>
#include "../filters/transform/vsfilter/XySubRenderIntf.h"
#include <array>

class XyBitmap
{
public:
    enum MemLayout
    {
        PACK,
        PLANNA,
        RESERVED
    };

    int type;

    int x, y, w, h;
    int pitch, bpp;
    void* bits;
    std::array<BYTE*, 4U> plans{};

public:
    explicit XyBitmap()
    {
        x = y = w = h = 0;
        type = 0;
        pitch = 0;
        bits = nullptr;
        plans[0U] = plans[1U] = plans[2U] = plans[3U] = nullptr;
    }
    ~XyBitmap();

    [[nodiscard]] static XyBitmap* CreateBitmap(const CRect& target_rect, const MemLayout layout);

    static void FlipAlphaValue(const LPVOID pixels, const int w, const int h, const int pitch);
    static void AlphaBltPack(SubPicDesc& spd, POINT pos, SIZE size, const LPCVOID pixels, const int pitch);
    static void AlphaBltPlannar(SubPicDesc& spd, POINT pos, SIZE size, const XyPlannerFormatExtra& pixels, const int pitch);

    static void BltPack(SubPicDesc& spd, POINT pos, SIZE size, const LPCVOID pixels, const int pitch);

private:
    static void ClearBitmap(XyBitmap* const bitmap);
};

class XySubRenderFrame : public CUnknown, public IXySubRenderFrame
{
public:
    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetOutputRect(RECT* outputRect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClipRect(RECT* clipRect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetXyColorSpace(int* xyColorSpace);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmapCount(int* count);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmap(int index, ULONGLONG* id, POINT* position, SIZE* size, LPCVOID* pixels, int* pitch);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetBitmapExtra(int index, LPVOID extra_info);

public:
    explicit XySubRenderFrame();
    ~XySubRenderFrame();

    using SharedBitmap = ::boost::shared_ptr<XyBitmap>;

    void MoveTo(const int x, const int y);

public:
    CAtlArray<SharedBitmap> m_bitmaps;
    CAtlArray<int> m_bitmap_ids;
    CRect m_output_rect;
    CRect m_clip_rect;
    XyColorSpace m_xy_color_space;

    int m_left, m_top;
};

using SharedPtrXySubRenderFrame = ::boost::shared_ptr<XySubRenderFrame>;

class XySubRenderFrameCreater
{
public:
    static XySubRenderFrameCreater* GetDefaultCreater();

    [[nodiscard]] HRESULT SetOutputRect(const RECT& output_rect);
    [[nodiscard]] HRESULT SetClipRect(const RECT& clip_rect);
    [[nodiscard]] HRESULT SetColorSpace(const XyColorSpace color_space);
    [[nodiscard]] HRESULT SetVsfilterCompactRgbCorrection(const bool value);
    [[nodiscard]] HRESULT SetRgbOutputTvLevel(const bool value);

    [[nodiscard]] HRESULT GetOutputRect(RECT* output_rect);
    [[nodiscard]] HRESULT GetClipRect(RECT* clip_rect);
    [[nodiscard]] HRESULT GetColorSpace(XyColorSpace* color_space);
    [[nodiscard]] bool GetVsfilterCompactRgbCorrection();
    [[nodiscard]] bool GetRgbOutputTvLevel();

    [[nodiscard]] XySubRenderFrame* NewXySubRenderFrame(const UINT bitmap_count);
    [[nodiscard]] XyBitmap* CreateBitmap(const RECT& target_rect);
    [[nodiscard]] DWORD TransColor(const DWORD argb);

    explicit XySubRenderFrameCreater() : m_xy_color_space(XY_CS_ARGB), m_vsfilter_compact_rgb_correction(false), m_rgb_output_tv_level(false), m_bitmap_layout(XyBitmap::PACK) {}

private:
    CRect m_output_rect;
    CRect m_clip_rect;
    XyColorSpace m_xy_color_space;
    bool m_vsfilter_compact_rgb_correction;
    bool m_rgb_output_tv_level;
    XyBitmap::MemLayout m_bitmap_layout;
};


#endif // __XY_BITMAP_674EB983_2A49_432D_A750_62C3B3E9DA67_H__
