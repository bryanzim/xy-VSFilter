/************************************************************************/
/* author: xy                                                           */
/* date: 20110926                                                       */
/************************************************************************/
#ifndef __CACHE_MANAGER_H_310C134F_844C_4590_A4D2_AD30165AF10A__
#define __CACHE_MANAGER_H_310C134F_844C_4590_A4D2_AD30165AF10A__

#include "RTS.h"
#include "mru_cache.h"
#include "flyweight_base_types.h"
#include <array>

template <class CahcheKey>
class XyCacheKeyTraits : public CElementTraits<CahcheKey>
{
public:
    static inline ULONG Hash(const CahcheKey& key)
    {
        return key.GetHashValue();
    }
    [[nodiscard]] static inline bool CompareElements(
        const CahcheKey& element1,
        const CahcheKey& element2)
    {
        return ((element1 == element2) != 0);
    }
};

class TextInfoCacheKey
{
public:
    XyFwStringW::IdType m_str_id;
    FwSTSStyle m_style;
    TextRendererMode m_text_renderer_mode{ TEXT_RENDERER_LEGACY_GDI };

    ULONG m_hash_value;

public:
    bool operator==(const TextInfoCacheKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }
};

class PathDataCacheKey
{
public:
    explicit PathDataCacheKey(const CWord& word) : m_style(word.m_style)
    {
        const CPolygon* const tmp{ dynamic_cast<const CPolygon*>(&word) };
        if (tmp)
        {
            m_scalex = tmp->m_scalex;
            m_scaley = tmp->m_scaley;
        }
        else
        {
            m_scalex = 0;
            m_scaley = 0;
        }
        const CText* const text{ dynamic_cast<const CText*>(&word) };
        m_text_renderer_mode = (text != nullptr) ? text->m_text_renderer_mode : TEXT_RENDERER_LEGACY_GDI;
        m_str_id = word.m_str.GetId();
    }
    PathDataCacheKey(const PathDataCacheKey& key)
        : m_hash_value(key.m_hash_value), m_scalex(key.m_scalex), m_scaley(key.m_scaley), m_str_id(key.m_str_id), m_style(key.m_style), m_text_renderer_mode(key.m_text_renderer_mode) {}
    PathDataCacheKey& operator=(const PathDataCacheKey&) = default;
    [[nodiscard]] bool operator==(const PathDataCacheKey& key) const
    {
        return (m_str_id == key.m_str_id) && (std::fabs(m_scalex - key.m_scalex) < 0.000001) && (std::fabs(m_scaley - key.m_scaley) < 0.000001) && (m_text_renderer_mode == key.m_text_renderer_mode) && ((m_style == key.m_style) || CompareSTSStyle(m_style, key.m_style));
    }
    [[nodiscard]] bool operator==(const CWord& key) const
    {
        return operator==(PathDataCacheKey(key));
    }

    [[nodiscard]] static bool CompareSTSStyle(const STSStyle& lhs, const STSStyle& rhs);

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;

protected:
    double m_scalex, m_scaley; // for CPolygon
    XyFwStringW::IdType m_str_id;
    FwSTSStyle m_style;
    TextRendererMode m_text_renderer_mode;
};

class ScanLineData2CacheKey : public PathDataCacheKey
{
public:
    ScanLineData2CacheKey(const CWord& word, const POINT& org) : PathDataCacheKey(word), m_org(org) {}
    ScanLineData2CacheKey(const ScanLineData2CacheKey& key)
        : PathDataCacheKey(key), m_hash_value(key.m_hash_value), m_org(key.m_org) {}
    ScanLineData2CacheKey& operator=(const ScanLineData2CacheKey&) = default;

    [[nodiscard]] bool operator==(const ScanLineData2CacheKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;
    POINT m_org;
};

class OverlayNoBlurKey : public ScanLineData2CacheKey
{
public:
    OverlayNoBlurKey(const CWord& word, const POINT& p, const POINT& org) : ScanLineData2CacheKey(word, org), m_p(p) {}
    OverlayNoBlurKey(const OverlayNoBlurKey& key) : ScanLineData2CacheKey(key), m_hash_value(key.m_hash_value), m_p(key.m_p) {}
    OverlayNoBlurKey& operator=(const OverlayNoBlurKey&) = default;

    [[nodiscard]] bool operator==(const OverlayNoBlurKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;
    POINT m_p;
};

class OverlayKey : public OverlayNoBlurKey
{
public:
    OverlayKey(const CWord& word, const POINT& p, const POINT& org) : OverlayNoBlurKey(word, p, org) {}
    OverlayKey(const OverlayKey& key) : OverlayNoBlurKey(key), m_hash_value(key.m_hash_value) {}

    [[nodiscard]] bool operator==(const OverlayKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;
};

class ScanLineDataCacheKey
{
public:
    explicit ScanLineDataCacheKey(const SharedPtrConstPathData& path_data) : m_path_data(path_data) {}
    [[nodiscard]] bool operator==(const ScanLineDataCacheKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;
    SharedPtrConstPathData m_path_data;
};

class OverlayNoOffsetKey : public ScanLineDataCacheKey
{
public:
    OverlayNoOffsetKey(const SharedPtrConstPathData& path_data, const int xsub, const int ysub, const int border_x, const int border_y)
        : ScanLineDataCacheKey(path_data), m_border(border_x + (border_y << 16)), m_rasterize_sub(xsub + (ysub << 16)) {}
    [[nodiscard]] bool operator==(const OverlayNoOffsetKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;

    int m_border;
    int m_rasterize_sub;
};

class ClipperAlphaMaskCacheKey
{
public:
    explicit ClipperAlphaMaskCacheKey(const SharedPtrCClipper& clipper) : m_clipper(clipper) {}
    [[nodiscard]] bool operator==(const ClipperAlphaMaskCacheKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;

    SharedPtrCClipper m_clipper;
};

struct DrawItem;
class DrawItemHashKey
{
public:
    explicit DrawItemHashKey(const DrawItem& draw_item);
    [[nodiscard]] bool operator==(const DrawItemHashKey& hash_key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;

private:
    using SharedOverlayKey = ::boost::shared_ptr<OverlayKey>;
    SharedOverlayKey m_overlay_key;
    ClipperAlphaMaskCacheKey m_clipper_key;
    CRect m_clip_rect;
    int m_xsub;
    int m_ysub;
    std::array<DWORD, 6U> m_switchpts{};
    bool m_fBody;
    bool m_fBorder;
};

class GroupedDrawItemsHashKey
{
public:
    bool operator==(const GroupedDrawItemsHashKey& key) const;

    ULONG UpdateHashValue();
    [[nodiscard]] constexpr ULONG GetHashValue() const

    {
        return m_hash_value;
    }

public:
    ULONG m_hash_value;

private:
    using PKey = ::boost::shared_ptr<DrawItemHashKey>;
    using Keys = CAtlArray<PKey>;
    using PKeys = ::boost::shared_ptr<Keys>;

    PKeys m_key;
    CRect m_clip_rect;

    friend struct GroupedDrawItems;
};

class PathDataTraits : public CElementTraits<PathData>
{
public:
    static ULONG Hash(const PathData& key);
};

class ClipperTraits : public CElementTraits<CClipper>
{
public:
    static ULONG Hash(const CClipper& key);
};

using TextInfoMruCache = EnhancedXyMru<
    TextInfoCacheKey,
    CText::SharedPtrTextInfo,
    XyCacheKeyTraits<TextInfoCacheKey>>;

using AssTagListMruCache = EnhancedXyMru<
    CStringW,
    CRenderedTextSubtitle::SharedPtrConstAssTagList,
    CStringElementTraits<CStringW>>;

using PathDataMruCache = EnhancedXyMru<PathDataCacheKey, SharedPtrConstPathData, XyCacheKeyTraits<PathDataCacheKey>>;

using ScanLineData2MruCache = EnhancedXyMru<ScanLineData2CacheKey, SharedPtrConstScanLineData2, XyCacheKeyTraits<ScanLineData2CacheKey>>;

using OverlayNoBlurMruCache = EnhancedXyMru<OverlayNoBlurKey, SharedPtrOverlay, XyCacheKeyTraits<OverlayNoBlurKey>>;

using OverlayMruCache = EnhancedXyMru<OverlayKey, SharedPtrOverlay, XyCacheKeyTraits<OverlayKey>>;

using ScanLineDataMruCache = EnhancedXyMru<ScanLineDataCacheKey, SharedPtrConstScanLineData, XyCacheKeyTraits<ScanLineDataCacheKey>>;

using OverlayNoOffsetMruCache = EnhancedXyMru<OverlayNoOffsetKey, OverlayNoBlurKey, XyCacheKeyTraits<OverlayNoOffsetKey>>;

using ClipperAlphaMaskMruCache = EnhancedXyMru<ClipperAlphaMaskCacheKey, SharedPtrGrayImage2, XyCacheKeyTraits<ClipperAlphaMaskCacheKey>>;

class XyBitmap;
using SharedPtrXyBitmap = ::boost::shared_ptr<XyBitmap>;
using BitmapMruCache = EnhancedXyMru<std::size_t, SharedPtrXyBitmap>;

class CacheManager
{
public:
    static const int BITMAP_MRU_CACHE_ITEM_NUM{ 64 }; // for test only
    static const int CLIPPER_MRU_CACHE_ITEM_NUM{ 48 };

    static const int TEXT_INFO_CACHE_ITEM_NUM{ 2048 };
    static const int ASS_TAG_LIST_CACHE_ITEM_NUM{ 2048 };
    static const int SUBPIXEL_VARIANCE_CACHE_ITEM_NUM{ 2048 };
    static const int OVERLAY_CACHE_ITEM_NUM{ 2048 };

    static const int OVERLAY_NO_BLUR_CACHE_ITEM_NUM{ 256 };
    static const int SCAN_LINE_DATA_CACHE_ITEM_NUM{ 512 };
    static const int PATH_CACHE_ITEM_NUM{ 768 };
    static const int WORD_CACHE_ITEM_NUM{ 512 };

    [[nodiscard]] static BitmapMruCache* GetBitmapMruCache();

    [[nodiscard]] static ClipperAlphaMaskMruCache* GetClipperAlphaMaskMruCache();
    [[nodiscard]] static TextInfoMruCache* GetTextInfoCache();
    [[nodiscard]] static AssTagListMruCache* GetAssTagListMruCache();

    [[nodiscard]] static ScanLineDataMruCache* GetScanLineDataMruCache();
    [[nodiscard]] static OverlayNoOffsetMruCache* GetOverlayNoOffsetMruCache();

    [[nodiscard]] static OverlayMruCache* GetSubpixelVarianceCache();
    [[nodiscard]] static OverlayMruCache* GetOverlayMruCache();
    [[nodiscard]] static OverlayNoBlurMruCache* GetOverlayNoBlurMruCache();
    [[nodiscard]] static ScanLineData2MruCache* GetScanLineData2MruCache();
    [[nodiscard]] static PathDataMruCache* GetPathDataMruCache();
};


using XyFwGroupedDrawItemsHashKey = XyFlyWeight<GroupedDrawItemsHashKey, CacheManager::BITMAP_MRU_CACHE_ITEM_NUM, XyCacheKeyTraits<GroupedDrawItemsHashKey>>;

#endif // end of __CACHE_MANAGER_H_310C134F_844C_4590_A4D2_AD30165AF10A__
