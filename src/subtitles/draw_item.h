#ifndef __DRAW_ITEM_21D18040_C396_4CA5_BFCE_5616A63F2C56_H__
#define __DRAW_ITEM_21D18040_C396_4CA5_BFCE_5616A63F2C56_H__

#include <WTypes.h>
#include "RTS.h"
#include <atlcoll.h>
#include <boost/shared_ptr.hpp>
#include "xy_bitmap.h"
#include <array>

class OverlayPaintMachine;
using SharedPtrOverlayPaintMachine = ::boost::shared_ptr<OverlayPaintMachine>;

class CClipperPaintMachine;
using SharedPtrCClipperPaintMachine = ::boost::shared_ptr<CClipperPaintMachine>;

class DrawItemHashKey;
using SharedPtrDrawItemHashKey = ::boost::shared_ptr<DrawItemHashKey>;

struct DrawItem
{
public:
    SharedPtrOverlayPaintMachine overlay_paint_machine;
    CRect clip_rect;
    SharedPtrCClipperPaintMachine clipper;
    int xsub;
    int ysub;
    std::array<DWORD, 6U> switchpts{};
    bool fBody;
    bool fBorder;

    bool use_addition_draw;

    SharedPtrDrawItemHashKey m_key;

public:
    CRectCoor2 GetDirtyRect();
    [[nodiscard]] static CRectCoor2 Draw(XyBitmap* const bitmap, DrawItem& draw_item, const CRectCoor2& clip_rect);
    [[nodiscard]] static CRectCoor2 AlphaBltDraw(XyBitmap* const bitmap, DrawItem& draw_item, const CRectCoor2& clip_rect);
    [[nodiscard]] static CRectCoor2 AdditionDraw(XyBitmap* const bitmap, DrawItem& draw_item, const CRectCoor2& clip_rect);
    [[nodiscard]] const SharedPtrDrawItemHashKey& GetHashKey();

    [[nodiscard]] static DrawItem* CreateDrawItem(const SharedPtrOverlayPaintMachine& overlay_paint_machine,
                                                  const CRect& clipRect,
                                                  const SharedPtrCClipperPaintMachine& clipper,
                                                  const int xsub, const int ysub,
                                                  const DWORD* const switchpts, const bool fBody, const bool fBorder);
};

using SharedPtrDrawItem = ::boost::shared_ptr<DrawItem>;

using DrawItemList = CAtlList<DrawItem>;

using DrawItemListList = CAtlList<DrawItemList>;


struct CompositeDrawItem;
using CompositeDrawItemList = CAtlList<CompositeDrawItem>;
using CompositeDrawItemListList = CAtlList<CompositeDrawItemList>;

struct CompositeDrawItem
{
public:
    SharedPtrDrawItem shadow;
    SharedPtrDrawItem outline;
    SharedPtrDrawItem body;

public:
    static CRectCoor2 GetDirtyRect(CompositeDrawItem& item);

    static void Draw(XySubRenderFrame** output, CompositeDrawItemListList& compDrawItemListList);
};

struct GroupedDrawItems
{
public:
    CAtlList<SharedPtrDrawItem> draw_item_list;
    CRectCoor2 clip_rect;

public:
    void Draw(SharedPtrXyBitmap* bitmap, int* bitmap_identity_num);

    void CreateHashKey(GroupedDrawItemsHashKey* const key);
};

#endif // __DRAW_ITEM_21D18040_C396_4CA5_BFCE_5616A63F2C56_H__
