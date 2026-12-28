#include "stdafx.h"
#include "xy_clipper_paint_machine.h"
#include "RTS.h"
#include "Rasterizer.h"
#include "cache_manager.h"
#include "subpixel_position_controler.h"

//////////////////////////////////////////////////////////////////////////
//
// CClipperPaintMachine
//

void CClipperPaintMachine::Paint(SharedPtrGrayImage2* output)
{
    ASSERT(output);
    if (m_clipper != nullptr)
    {
        ClipperAlphaMaskCacheKey key{ m_clipper };
        key.UpdateHashValue();
        ClipperAlphaMaskMruCache* const cache{ CacheManager::GetClipperAlphaMaskMruCache() };
        const POSITION pos{ cache->Lookup(key) };
        if (pos != nullptr)
        {
            *output = cache->GetAt(pos);
            static_cast<void>(cache->UpdateCache(pos));
        }
        else
        {
            (*output).reset(m_clipper->Paint());
            static_cast<void>(cache->UpdateCache(key, *output));
        }
    }
}

[[nodiscard]] CRect CClipperPaintMachine::CalcDirtyRect()
{
    // Unbounded: legacy lines moved into a target's left or top bar have negative
    // coordinates. Masked clips are bounded by their alpha mask when drawn.
    return CRect(INT_MIN, INT_MIN, INT_MAX, INT_MAX); // fix me: not a decent state machine yet
}

[[nodiscard]] const ClipperAlphaMaskCacheKey& CClipperPaintMachine::GetHashKey()
{
    return m_hash_key;
}
