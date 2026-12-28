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

#include "STS.h"
#include "TextRendererMode.h"
#include "Rasterizer.h"
#include "../subpic/SubPicProviderImpl.h"
#include "../subpic/ISimpleSubPic.h"
#include <atlcoll.h>
#include <boost/flyweight/key_value.hpp>
#include <boost/smart_ptr.hpp>
#include "mru_cache.h"
#include "xy_int_map.h"
#include <array>
#include <vector>

// how hard positioned is the ass cmd
enum AssCmdPosLevel
{
    POS_LVL_NONE,
    POS_LVL_SOFT,
    POS_LVL_HARD
};

class CMyFont : public CFont
{
public:
    int m_ascent, m_descent;

    explicit CMyFont(const STSStyleBase& style);
};

using FwCMyFont = ::boost::flyweights::flyweight<::boost::flyweights::key_value<STSStyleBase, CMyFont>, ::boost::flyweights::no_locking>;

class CPolygon;

class CClipper;
using SharedPtrCClipper = ::boost::shared_ptr<CClipper>;

struct CompositeDrawItem;
using CompositeDrawItemList = CAtlList<CompositeDrawItem>;
using CompositeDrawItemListList = CAtlList<CompositeDrawItemList>;

class CWord;
using PCWord = CWord*;
using SharedPtrCWord = ::boost::shared_ptr<CWord>;
using SharedPtrCPolygon = ::boost::shared_ptr<CPolygon>;

class CClipperPaintMachine;
using SharedPtrCClipperPaintMachine = ::boost::shared_ptr<CClipperPaintMachine>;

class OverlayKey;
interface IXySubRenderFrame;

class CWord
{
    [[nodiscard]] bool NeedTransform();
    void Transform(PathData* const path_data, const CPointCoor2& org);
    //  void Transform_C    (PathData* path_data, const CPointCoor2 &org );
    //  void Transform_SSE2 (PathData* path_data, const CPointCoor2 &org );
    [[nodiscard]] bool CreateOpaqueBox();

protected:
    virtual bool CreatePath(PathData* path_data) = 0;

    [[nodiscard]] bool DoPaint(const CPointCoor2& p, const CPointCoor2& trans_org, SharedPtrOverlay* const overlay, const OverlayKey& key);

public:
    // str[0] = 0 -> m_fLineBreak = true (in this case we only need and use the height of m_font from the whole class)
    CWord(const FwSTSStyle& style, const CStringW& str, const int ktype, const int kstart, const int kend, const double target_scale_x = 1.0, const double target_scale_y = 1.0, const bool round_to_whole_pixel_after_scale_to_target = false);
    CWord(const CWord&);
    virtual ~CWord();

    [[nodiscard]] virtual SharedPtrCWord Copy() = 0;
    [[nodiscard]] virtual bool Append(const SharedPtrCWord& w);

    [[nodiscard]] bool operator==(const CWord& rhs) const;

    static void PaintFromOverlay(const CPointCoor2& p, const CPointCoor2& trans_org2, OverlayKey& subpixel_variance_key, SharedPtrOverlay& overlay);
    void PaintFromNoneBluredOverlay(const SharedPtrOverlay raterize_result, const OverlayKey& overlay_key, SharedPtrOverlay* overlay);
    [[nodiscard]] bool PaintFromScanLineData2(const CPointCoor2& psub, const ScanLineData2& scan_line_data2, const OverlayKey& key, SharedPtrOverlay* const overlay);
    [[nodiscard]] bool PaintFromPathData(const CPointCoor2& psub, const CPointCoor2& trans_org, const PathData& path_data, const OverlayKey& key, SharedPtrOverlay* const overlay);
    [[nodiscard]] bool PaintFromRawData(const CPointCoor2& psub, const CPointCoor2& trans_org, const OverlayKey& key, SharedPtrOverlay* const overlay);

protected:
    XyFwStringW m_str;

public:
    bool m_fWhiteSpaceChar, m_fLineBreak;
    FwSTSStyle m_style;
    SharedPtrCPolygon m_pOpaqueBox;
    int m_ktype, m_kstart, m_kend;
    int m_width, m_ascent, m_descent;
    double m_target_scale_x, m_target_scale_y;
    bool m_round_to_whole_pixel_after_scale_to_target; // it is necessary to avoid some artifacts

    // friend class CWordCache;
    friend class PathDataCacheKey;
    friend class ClipperTraits;
    friend class ClipperAlphaMaskCacheKey;
    friend class CWordPaintMachine;
    friend class CWordPaintResultKey;
    friend class CClipper;
};

class CText : public CWord
{
public:
    struct TextInfo
    {
        int m_width, m_ascent, m_descent;
    };
    using SharedPtrTextInfo = ::boost::shared_ptr<TextInfo>;

protected:
    virtual bool CreatePath(PathData* path_data);

    static void GetTextInfo(TextInfo* const output, const FwSTSStyle& style, const CStringW& str,
                            const TextRendererMode text_renderer_mode);

public:
    CText(const FwSTSStyle& style, const CStringW& str, const int ktype, const int kstart, const int kend, const double target_scale_x = 1.0, const double target_scale_y = 1.0, const TextRendererMode text_renderer_mode = TEXT_RENDERER_LEGACY_GDI);
    CText(const CText& src);

    virtual SharedPtrCWord Copy();
    [[nodiscard]] virtual bool Append(const SharedPtrCWord& w);

private:
    TextRendererMode m_text_renderer_mode{ TEXT_RENDERER_LEGACY_GDI };

    friend class PathDataCacheKey;
};

class CPolygon : public CWord
{
    [[nodiscard]] bool Get6BitFixedPoint(CStringW& str, LONG& ret);
    [[nodiscard]] bool GetPOINT(CStringW& str, POINT& ret);
    [[nodiscard]] bool ParseStr();

protected:
    double m_scalex, m_scaley;
    int m_baseline;
    CAtlArray<BYTE> m_pathTypesOrg;
    CAtlArray<CPoint> m_pathPointsOrg;

    [[nodiscard]] virtual bool CreatePath(PathData* path_data);

public:
    CPolygon(const FwSTSStyle& style, const CStringW& str, const int ktype, const int kstart, const int kend, const double scalex, const double scaley, const int baseline, const double target_scale_x = 1.0, const double target_scale_y = 1.0, const bool round_to_whole_pixel_after_scale_to_target = false);
    // can't use a const reference because we need to use CAtlArray::Copy which expects a non-const reference
    CPolygon(CPolygon&);
    virtual ~CPolygon();

    virtual SharedPtrCWord Copy();
    [[nodiscard]] virtual bool Append(const SharedPtrCWord& w);

    friend class ClipperTraits;
    friend class ClipperAlphaMaskCacheKey;
    friend class PathDataCacheKey;
};

enum eftype
{
    EF_MOVE = 0, // {\move(x1=param[0], y1=param[1], x2=param[2], y2=param[3], t1=t[0], t2=t[1])} or {\pos(x=param[0], y=param[1])}
    EF_ORG,      // {\org(x=param[0], y=param[1])}
    EF_FADE,     // {\fade(a1=param[0], a2=param[1], a3=param[2], t1=t[0], t2=t[1], t3=t[2], t4=t[3])} or {\fad(t1=t[1], t2=t[2])
    EF_BANNER,   // Banner;delay=param[0][;lefttoright=param[1];fadeawaywidth=param[2]]
    EF_SCROLL,   // Scroll up/down=param[3];top=param[0];bottom=param[1];delay=param[2][;fadeawayheight=param[4]]
};

#define EF_NUMBEROFEFFECTS 5

class Effect
{
public:
    explicit Effect()
    {
        std::memset(param.data(), 0, sizeof(param));
        std::memset(t.data(), 0, sizeof(t));
    }
    [[nodiscard]] bool operator==(const Effect& rhs) const
    {
        return (type == rhs.type) && !std::memcmp(param.data(), rhs.param.data(), sizeof(param)) && !std::memcmp(t.data(), rhs.t.data(), sizeof(t));
    }

public:
    enum eftype type;
    std::array<int, 8U> param{};
    std::array<int, 4U> t{};
};

class CClipper
{
private:
    SharedPtrCPolygon m_polygon;
    CSizeCoor2 m_size;
    bool m_inverse;
    Effect m_effect;
    int m_effectType;
    bool m_painted;

    [[nodiscard]] GrayImage2* PaintSimpleClipper();
    [[nodiscard]] GrayImage2* PaintBaseClipper();
    [[nodiscard]] GrayImage2* PaintBannerClipper();
    [[nodiscard]] GrayImage2* PaintScrollClipper();

    [[nodiscard]] GrayImage2* Paint();

public:
    CClipper(const CStringW str, const CSizeCoor2 size, const double scalex, const double scaley, const bool inverse, const double target_scale_x = 1.0, const double target_scale_y = 1.0);
    void SetEffect(const Effect& effect, const int effectType);
    virtual ~CClipper();

    [[nodiscard]] static SharedPtrGrayImage2 GetAlphaMask(const SharedPtrCClipper& clipper);

    friend class ClipperTraits;
    friend class ClipperAlphaMaskCacheKey;
    friend class CClipperPaintMachine;
};

class CLine : private CAtlList<SharedPtrCWord>
{
public:
    int m_width, m_ascent, m_descent, m_borderX, m_borderY;

    virtual ~CLine();

    void Compact();

    [[nodiscard]] int GetWordCount();
    void AddWord2Tail(const SharedPtrCWord words);
    [[nodiscard]] bool IsEmpty();

    [[nodiscard]] CRectCoor2 PaintAll(CompositeDrawItemList* const output, const CRectCoor2& clipRect,
                                      const CPointCoor2& margin,
                                      const SharedPtrCClipperPaintMachine& clipper,
                                      CPoint p, const CPoint& org, const int time, const int alpha);
};

class CSubtitle : private CAtlList<CLine*>
{
    [[nodiscard]] int GetFullWidth();
    [[nodiscard]] int GetFullLineWidth(POSITION pos);
    [[nodiscard]] int GetWrapWidth(POSITION pos, int maxwidth);
    [[nodiscard]] CLine* GetNextLine(POSITION& pos, int maxwidth);

public:
    int m_scrAlignment;
    int m_wrapStyle;
    bool m_fAnimated;
    bool m_fAnimated2; // If this Subtitle has animate effect
    int m_relativeTo;
    std::array<Effect*, EF_NUMBEROFEFFECTS> m_effects{};
    CAtlList<SharedPtrCWord> m_words;
    SharedPtrCClipper m_pClipper;
    CRect m_rect, m_clip;
    int m_topborder, m_bottomborder;
    bool m_clipInverse;
    double m_scalex, m_scaley;
    double m_target_scale_x, m_target_scale_y;
    int m_hard_position_level; //-1: for no style override at all, others see @AssCmdPosLevel
public:
    explicit CSubtitle();
    virtual ~CSubtitle();
    virtual void Empty();

    void CreateClippers(CSize size1, const CSizeCoor2& size_scale_to);

    void MakeLines(CSize size, CRect marginRect);

    [[nodiscard]] POSITION GetHeadLinePosition();
    [[nodiscard]] CLine* GetNextLine(POSITION& pos);
};

struct CSubtitle2
{
    explicit CSubtitle2() : s(nullptr) {}

    CSubtitle2(CSubtitle* const s_, const CRectCoor2& clipRect_, const CPoint& org_, const CPoint& org2_, const CPoint& p_, const int alpha_, const int time_)
        : s(s_), clipRect(clipRect_), org(org_), org2(org2_), p(p_), alpha(alpha_), time(time_)
    {
    }

    CSubtitle* s;
    const CRectCoor2 clipRect;
    CPoint org;
    CPoint org2;
    CPoint p;
    int alpha;
    int time;
};

using CSubtitle2List = CAtlList<CSubtitle2>;

class CScreenLayoutAllocator
{
    using SubRect = struct
    {
        CRect r;
        int segment, entry, layer;
    };

    CAtlList<SubRect> m_subrects;

public:
    virtual void Empty();

    void AdvanceToSegment(const int segment, const CAtlArray<int>& sa);
    [[nodiscard]] CRect AllocRect(CSubtitle* const s, const int segment, const int entry, const int layer, const int collisions);
};

class __declspec(uuid("537DCACA-2812-4a4f-B2C6-1A34C17ADEB0")) CRenderedTextSubtitle : public CSubPicProviderImpl, public ISubStream, public ISubPicProviderEx2, public CSimpleTextSubtitle
{
public:
    enum AssCmdType
    {
        CMD_1c = 0,
        CMD_2c,
        CMD_3c,
        CMD_4c,
        CMD_1a,
        CMD_2a,
        CMD_3a,
        CMD_4a,
        CMD_alpha,
        CMD_an,
        CMD_a,
        CMD_blur,
        CMD_bord,
        CMD_be,
        CMD_b,
        CMD_clip,
        CMD_iclip,
        CMD_c,
        CMD_fade,
        CMD_fad,
        CMD_fax,
        CMD_fay,
        CMD_fe,
        CMD_fn,
        CMD_frx,
        CMD_fry,
        CMD_frz,
        CMD_fr,
        CMD_fscx,
        CMD_fscy,
        CMD_fsc,
        CMD_fsp,
        CMD_fs,
        CMD_i,
        CMD_kt,
        CMD_kf,
        CMD_K,
        CMD_ko,
        CMD_k,
        CMD_move,
        CMD_org,
        CMD_pbo,
        CMD_pos,
        CMD_p,
        CMD_q,
        CMD_r,
        CMD_shad,
        CMD_s,
        CMD_t,
        CMD_u,
        CMD_xbord,
        CMD_xshad,
        CMD_ybord,
        CMD_yshad,
        CMD_COUNT
    };
    static const int MIN_CMD_LENGTH{ 1 }; // c etc
    static const int MAX_CMD_LENGTH{ 5 }; // alpha, iclip, xbord, xshad, ybord, yshad
    static CAtlMap<CStringW, AssCmdType, CStringElementTraits<CStringW>> m_cmdMap;

    static CAtlArray<AssCmdPosLevel> m_cmd_pos_level;

    struct AssTag;
    using AssTagList = CAtlList<AssTag>;
    using SharedPtrConstAssTagList = ::boost::shared_ptr<const AssTagList>;
    struct AssTag
    {
        AssCmdType cmdType;
        CAtlArray<CStringW> strParams;
        AssTagList embeded;
    };

public:
    static std::size_t SetMaxCacheSize(const std::size_t max_cache_size);

private:
    XyIntMap<CSubtitle*> m_subtitleCache;
    CAtlList<int> m_subtitleCacheEntry;

    CScreenLayoutAllocator m_sla;

    // Both rects are relative to the video's top-left, so m_video_rect starts at (0,0).
    CRectCoor2 m_video_rect; // scaled video rect
    CRectCoor2 m_subtitle_target_rect;

    CSize m_size;

    // temp variables, used when parsing the script
    int m_time, m_delay;
    int m_animStart, m_animEnd;
    double m_animAccel;
    int m_ktype, m_kstart, m_kend;
    int m_nPolygon;
    int m_polygonBaselineOffset;
    double m_fps;
    int m_period; // 1000/m_fps
    double m_target_scale_x, m_target_scale_y;
    bool m_movable;
    TextRendererMode m_text_renderer_mode{ TEXT_RENDERER_LEGACY_GDI };

    static void InitCmdMap();

    void ParseEffect(CSubtitle* const sub, const CString& str);
    void ParseString(CSubtitle* const sub, CStringW str, const FwSTSStyle& style);
    void ParsePolygon(CSubtitle* const sub, const CStringW& str, const FwSTSStyle& style);

    [[nodiscard]] static bool ParseSSATag(AssTagList* const assTags, const CStringW& str);
    [[nodiscard]] bool ParseSSATag(CSubtitle* const sub, const AssTagList& assTags, STSStyle& style, const STSStyle& org, const bool fAnimate = false);
    [[nodiscard]] bool ParseSSATag(CSubtitle* const sub, const CStringW& str, STSStyle& style, const STSStyle& org, const bool fAnimate = false);

    [[nodiscard]] bool ParseHtmlTag(CSubtitle* const sub, CStringW str, STSStyle& style, const STSStyle& org, std::vector<STSStyle>& fontStack);

    [[nodiscard]] double CalcAnimation(double dst, const double src, const bool fAnimate);

    [[nodiscard]] CSubtitle* GetSubtitle(const int entry);

    void ClearUnCachedSubtitle(CSubtitle2List& sub2List);
    void ShrinkCache();

private:
    static std::size_t s_max_cache_size;

protected:
    virtual void OnChanged();

public:
    explicit CRenderedTextSubtitle(CCritSec* const pLock);
    virtual ~CRenderedTextSubtitle();

    virtual void Copy(CSimpleTextSubtitle& sts);
    virtual void Empty();

private:
    /*
     * The layout_size parameter is either derived from
     * valid LayoutRes{X,Y} script headers (both must be valid!)
     * or if those do not exist, equal to the video's storage resolution.
     * Will call Deinit()
     */
    bool Init(const CRectCoor2& video_rect, const CRectCoor2& subtitle_target_rect,
              const SIZE& layout_size);

public:
    void Deinit();
    void SetTextRendererMode(const TextRendererMode mode);

    [[nodiscard]] DECLARE_IUNKNOWN
        DECLSPEC_NOTHROW STDMETHODIMP
        NonDelegatingQueryInterface(REFIID riid, void** ppv);

    // ISubPicProviderEx2
    DECLSPEC_NOTHROW STDMETHODIMP Lock();
    DECLSPEC_NOTHROW STDMETHODIMP Unlock();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP RenderEx(IXySubRenderFrame** subRenderFrame, int spd_type,
                                                         const RECT& video_rect, const RECT& subtitle_target_rect,
                                                         const SIZE& original_video_size,
                                                         REFERENCE_TIME rt, double fps);

    // ISubPicProviderEx && ISubPicProviderEx2
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetStartPosition(REFERENCE_TIME rt, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetNext(POSITION pos);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStart(POSITION pos, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStop(POSITION pos, double fps);
    DECLSPEC_NOTHROW STDMETHODIMP_(VOID) GetStartStop(POSITION pos, double fps, /*out*/ REFERENCE_TIME& start, /*out*/ REFERENCE_TIME& stop);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsAnimated(POSITION pos);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Render(SubPicDesc& spd, REFERENCE_TIME rt, double fps, RECTCoor2& bbox);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP RenderEx(SubPicDesc& spd, REFERENCE_TIME rt, double fps, CAtlList<CRectCoor2>& rectList);
    [[nodiscard]] HRESULT ParseScript(const REFERENCE_TIME rt, const double fps, CSubtitle2List* const outputSub2List);
    static void DoRender(const SIZECoor2& output_size,
                         const POINTCoor2& video_org, const RECTCoor2& margin_rect,
                         const CSubtitle2List& sub2List,
                         CompositeDrawItemListList* compDrawItemListList /*output*/);
    static void RenderOneSubtitle(const SIZECoor2& output_size,
                                  const POINTCoor2& video_org, const RECTCoor2& margin_rect,
                                  const CSubtitle2& sub2,
                                  CompositeDrawItemList* const compDrawItemList /*output*/);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsColorTypeSupported(int type);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsMovable();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsSimple();

    // IPersist
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClassID(CLSID* pClassID);

    // ISubStream
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStreamCount();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStreamInfo(int i, WCHAR** ppName, LCID* pLCID);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStream();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetStream(int iStream);
    DECLSPEC_NOTHROW STDMETHODIMP Reload();
};
