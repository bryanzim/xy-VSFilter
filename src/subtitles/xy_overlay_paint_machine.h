#ifndef __XY_OVERLAY_PAINT_MACHINE_47C522B7_4317_441C_A536_5F667DCB0141_H__
#define __XY_OVERLAY_PAINT_MACHINE_47C522B7_4317_441C_A536_5F667DCB0141_H__

#include <boost/shared_ptr.hpp>
class CWord;
using SharedPtrCWord = ::boost::shared_ptr<CWord>;

struct Overlay;
using SharedPtrOverlay = ::boost::shared_ptr<Overlay>;

class OverlayPaintMachine;
using SharedPtrOverlayPaintMachine = ::boost::shared_ptr<OverlayPaintMachine>;

class OverlayKey;
using SharedPtrOverlayKey = ::boost::shared_ptr<OverlayKey>;

class CWordPaintMachine
{
public:
    enum LAYER
    {
        SHADOW = 0,
        OUTLINE,
        BODY
    };

public:
    static void CreatePaintMachines(const SharedPtrCWord& word, const CPointCoor2& shadow_pos, const CPointCoor2& outline_pos, const CPointCoor2& body_pos, const CPointCoor2& org, SharedPtrOverlayPaintMachine* const shadow, SharedPtrOverlayPaintMachine* const outline, SharedPtrOverlayPaintMachine* const body);

    static void PaintBody(const SharedPtrCWord& word, const CPointCoor2& p, const CPointCoor2& org, SharedPtrOverlay* const overlay);

    void Paint(const LAYER layer, SharedPtrOverlay* const overlay);
    [[nodiscard]] const SharedPtrOverlayKey& GetHashKey(const LAYER layer);

private:
    explicit CWordPaintMachine() {}

    void PaintBody(const SharedPtrCWord& word, const CPointCoor2& p, SharedPtrOverlay* overlay);
    void PaintOutline(const SharedPtrCWord& word, const CPointCoor2& p, SharedPtrOverlay* const overlay);
    void PaintShadow(const SharedPtrCWord& word, const CPointCoor2& p, SharedPtrOverlay* const overlay);

    [[nodiscard]] OverlayKey* CreateBodyOverlayHashKey(const SharedPtrCWord& word, const CPointCoor2& p);
    [[nodiscard]] OverlayKey* CreateOutlineOverlayHashKey(const SharedPtrCWord& word, const CPointCoor2& p);
    [[nodiscard]] OverlayKey* CreateShadowOverlayHashKey(const SharedPtrCWord& word, const CPointCoor2& p);

    SharedPtrCWord m_word;
    CPointCoor2 m_shadow_pos, m_outline_pos, m_body_pos;
    CPointCoor2 m_trans_org;

    SharedPtrOverlayKey m_shadow_key, m_border_key, m_body_key;
};

using SharedCWordPaintMachine = ::boost::shared_ptr<CWordPaintMachine>;

class OverlayPaintMachine
{
public:
    OverlayPaintMachine(const SharedCWordPaintMachine& inner_paint_machine, const CWordPaintMachine::LAYER layer)
        : m_inner_paint_machine(inner_paint_machine), m_layer(layer) {}

    void Paint(SharedPtrOverlay* overlay);
    CRectCoor2 CalcDirtyRect(); // return a 8x8 supersampled rect
    [[nodiscard]] const SharedPtrOverlayKey& GetHashKey();

private:
    SharedCWordPaintMachine m_inner_paint_machine;
    CWordPaintMachine::LAYER m_layer;

    SharedPtrOverlay m_overlay;
};


#endif // __XY_OVERLAY_PAINT_MACHINE_47C522B7_4317_441C_A536_5F667DCB0141_H__
