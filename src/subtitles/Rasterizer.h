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

#include <boost/smart_ptr.hpp>
#include <vector>
#include "../subpic/ISubPic.h"
#include "xy_malloc.h"

#ifdef _OPENMP
#include <omp.h>
#endif

#define PT_MOVETONC 0xfe
#define PT_BSPLINETO 0xfc
#define PT_BSPLINEPATCHTO 0xfa

using Bitmap = struct
{
    int left, top;
    int w, h;              // width, height
    unsigned char* buffer; // w x h buffer
};

struct PathData
{
public:
    explicit PathData();
    ~PathData();

    PathData(const PathData&); // important! disable default copy constructor
    const PathData& operator=(const PathData&);
    [[nodiscard]] bool operator==(const PathData& rhs) const;

    void _TrashPath();
    [[nodiscard]] bool BeginPath(const HDC hdc);
    [[nodiscard]] bool EndPath(const HDC hdc);
    [[nodiscard]] bool PartialBeginPath(const HDC hdc, const bool bClearPath);
    [[nodiscard]] bool PartialEndPath(const HDC hdc, const long dx, const long dy);

    void AlignLeftTop(CPoint* left_top, CSize* size);

    BYTE* mpPathTypes;
    POINT* mpPathPoints;
    int mPathPoints;
};

using SharedPtrConstPathData = ::boost::shared_ptr<const PathData>;
using SharedPtrPathData = ::boost::shared_ptr<PathData>;


using tSpan = std::pair<unsigned __int64, unsigned __int64>;
using tSpanBuffer = std::vector<tSpan>;

class ScanLineData
{
    bool fFirstSet;
    CPoint firstp, lastp;

private:
    int mWidth, mHeight;

    tSpanBuffer mOutline;

    enum
    {
        LINE_DOWN,
        LINE_UP
    };

    struct Edge
    {
        int next;
        int posandflag;
    }* mpEdgeBuffer;
    unsigned mEdgeHeapSize;
    unsigned mEdgeNext;

    unsigned int* mpScanBuffer;

    using byte = unsigned char;

private:
    void _ReallocEdgeBuffer(const unsigned edges);
    void _EvaluateBezier(const PathData& path_data, const int ptbase, const bool fBSpline);
    void _EvaluateLine(const PathData& path_data, const int pt1idx, const int pt2idx);
    void _EvaluateLine(const int x0, const int y0, const int x1, const int y1);
    // The following function is templated and forcingly inlined for performance sake
    template <int flag>
    __forceinline void _EvaluateLine(const int x0, const int y0, const int x1, const int y1);

public:
    explicit ScanLineData();
    virtual ~ScanLineData();

    [[nodiscard]] bool ScanConvert(const PathData& path_data, const CSize& size);
    void DeleteOutlines();

    friend class Rasterizer;
    friend class ScanLineData2;
};

using SharedPtrConstScanLineData = ::boost::shared_ptr<const ScanLineData>;
using SharedPtrScanLineData = ::boost::shared_ptr<ScanLineData>;

class ScanLineData2
{
public:
    explicit ScanLineData2() : mPathOffsetX(0), mPathOffsetY(0), mWideBorder(0) {}
    ScanLineData2(const CPoint& left_top, const SharedPtrConstScanLineData& scan_line_data)
        : m_scan_line_data(scan_line_data), mPathOffsetX(left_top.x), mPathOffsetY(left_top.y)
    {
    }
    void SetOffset(const CPoint& offset)

    {
        mPathOffsetX = offset.x;
        mPathOffsetY = offset.y;
    }
    [[nodiscard]] bool CreateWidenedRegion(int borderX, int borderY);

private:
    SharedPtrConstScanLineData m_scan_line_data;
    int mPathOffsetX, mPathOffsetY;
    tSpanBuffer mWideOutline;
    int mWideBorder;

    friend class Rasterizer;
};

using SharedPtrConstScanLineData2 = ::boost::shared_ptr<const ScanLineData2>;
using SharedPtrScanLineData2 = ::boost::shared_ptr<ScanLineData2>;

using SharedPtrByte = ::boost::shared_ptr<BYTE>;

struct Overlay
{
public:
    explicit Overlay()
    {
        mOffsetX = mOffsetY = mWidth = mHeight = 0;
        mOverlayWidth = mOverlayHeight = mOverlayPitch = 0;
        mfWideOutlineEmpty = false;
    }
    ~Overlay()
    {
        CleanUp();
    }

    void CleanUp()
    {
        mBody.reset(static_cast<BYTE*>(nullptr));
        mBorder.reset(static_cast<BYTE*>(nullptr));
        mOffsetX = mOffsetY = mWidth = mHeight = 0;
        mOverlayWidth = mOverlayHeight = mOverlayPitch = 0;
        mfWideOutlineEmpty = false;
    }

    void FillAlphaMash(byte* const outputAlphaMask, const bool fBody, const bool fBorder,
                       const int x, const int y, const int w, const int h,
                       const byte* const pAlphaMask, const int pitch, const DWORD color_alpha);

    [[nodiscard]] Overlay* GetSubpixelVariance(unsigned int xshift, unsigned int yshift);

public:
    SharedPtrByte mBody;
    SharedPtrByte mBorder;
    int mOffsetX, mOffsetY;
    int mWidth, mHeight;

    int mOverlayWidth, mOverlayHeight, mOverlayPitch;

    bool mfWideOutlineEmpty; // specially for blur
};

using SharedPtrOverlay = ::boost::shared_ptr<Overlay>;

struct GrayImage2
{
public:
    CPoint left_top;
    CSize size;
    int pitch;
    SharedPtrByte data;
};

using SharedPtrGrayImage2 = ::boost::shared_ptr<GrayImage2>;

class XyBitmap;
class Rasterizer
{
private:
    using byte = unsigned char;

    struct DM
    {
        enum
        {
            SSE2 = 1,
            ALPHA_MASK = 1 << 1,
            SINGLE_COLOR = 1 << 2,
            BODY = 1 << 3,
            AYUV_PLANAR = 1 << 4
        };
    };

public:
    static const float GAUSSIAN_BLUR_THREHOLD;

public:
    static bool Rasterize(const ScanLineData2& scan_line_data2, int xsub, int ysub, const SharedPtrOverlay overlay);

    [[nodiscard]] static bool IsItReallyBlur(const float be_strength, const double gaussian_blur_strength);
    [[nodiscard]] static bool OldFixedPointBlur(const Overlay& input_overlay, const float be_strength, const double gaussian_blur_strength,
                                                const double target_scale_x, const double target_scale_y, SharedPtrOverlay output_overlay);

    [[nodiscard]] static bool Blur(const Overlay& input_overlay, const float be_strength, const double gaussian_blur_strength,
                                   const double target_scale_x, const double target_scale_y, SharedPtrOverlay output_overlay);

    [[nodiscard]] static bool BeBlur(const Overlay& input_overlay, const float be_strength, const float target_scale_x, const float target_scale_y,
                                     const SharedPtrOverlay output_overlay);

    [[nodiscard]] static bool GaussianBlur(const Overlay& input_overlay, const double gaussian_blur_strength,
                                           const double target_scale_x, const double target_scale_y,
                                           const SharedPtrOverlay output_overlay);

    [[nodiscard]] static SharedPtrByte CompositeAlphaMask(const SharedPtrOverlay& overlay, const CRect& clipRect,
                                                          const GrayImage2* const alpha_mask,
                                                          const int xsub, const int ysub, const DWORD* const switchpts, const bool fBody, const bool fBorder,
                                                          CRect* outputDirtyRect);

    static void Draw(XyBitmap* const bitmap,
                     const SharedPtrOverlay overlay,
                     const CRect& clipRect,
                     byte* const s_base,
                     const int xsub, const int ysub,
                     const DWORD* const switchpts, const bool fBody, const bool fBorder);

    static void FillSolidRect(SubPicDesc& spd, const int x, const int y, const int nWidth, const int nHeight, const DWORD lColor);

    static void AdditionDraw(XyBitmap* const bitmap,
                             SharedPtrOverlay overlay,
                             CRect& clipRect,
                             byte* const s_base,
                             const int xsub,
                             const int ysub,
                             const DWORD* const switchpts,
                             const bool fBody,
                             const bool fBorder);
};
