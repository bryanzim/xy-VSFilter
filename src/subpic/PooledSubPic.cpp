#include "stdafx.h"
#include "PooledSubPic.h"
#include "../subtitles/xy_malloc.h"

#if ENABLE_XY_LOG_ALLOCATOR
#define TRACE_ALLOCATOR(msg) XY_LOG_TRACE(msg)
#else
#define TRACE_ALLOCATOR(msg)
#endif

using namespace std;

void CPooledSubPicAllocator::OnItemDestruct(void* const Item)
{
    TRACE_ALLOCATOR(Item);
    CAutoLock lock(&_poolLock);
    const POSITION pos{ _using.Find(reinterpret_cast<CPooledSubPic*>(Item)) };
    if (pos != nullptr)
    {
        _using.RemoveAt(pos);
        --_capacity;
    }
    ASSERT(_free.Find(reinterpret_cast<CPooledSubPic*>(Item)) == nullptr);
}

[[nodiscard]] bool STDMETHODCALLTYPE CPooledSubPicAllocator::InitPool(int capacity)
{
    TRACE_ALLOCATOR(capacity);
    CAutoLock lock(&_poolLock);
    CPooledSubPic* temp{ nullptr };

    if (capacity < 0)
    {
        capacity = 0;
    }

    // while(capacity<_capacity)
    while (_capacity > 0)
    {
        if (!_free.IsEmpty())
        {
            temp = _free.RemoveTail();
            --_capacity;
            temp->_pool = nullptr;
            temp->Release();
        }
        else if (!_using.IsEmpty())
        {
            temp = _using.RemoveTail();
            --_capacity;
            temp->_pool = nullptr;
            temp->Release();
        }
    }

    while (_capacity < capacity)
    {
        temp = DoAlloc();
        if (!temp)
        {
            ASSERT(0);
            XY_LOG_FATAL("Failed to allocate item");
            return (false);
        }

        _free.AddTail(temp);
        ++_capacity;
        temp->AddRef();
    }
    return true;
}

CPooledSubPicAllocator::CPooledSubPicAllocator(const int alpha_blt_dst_type, const SIZE maxsize, const int capacity, const int type /*=-1*/)
    : CSubPicExAllocatorImpl(maxsize, false, false), _type(type), _alpha_blt_dst_type(alpha_blt_dst_type), _maxsize(maxsize)
{
    TRACE_ALLOCATOR("");
    if (_type == -1)
    {
        switch (alpha_blt_dst_type)
        {
        case MSP_YUY2:
            _type = MSP_XY_AUYV;
            break;
        case MSP_AYUV:
        case MSP_Y410:
        case MSP_Y416:
            _type = MSP_AYUV;
            break;
        case MSP_IYUV:
        case MSP_YV12:
        case MSP_YV16:
        case MSP_YV24:
        case MSP_P010:
        case MSP_P016:
        case MSP_P210:
        case MSP_P216:
        case MSP_NV12:
        case MSP_NV21:
            _type = MSP_AYUV_PLANAR;
            break;
        default:
            _type = MSP_RGBA;
            break;
        }
    }
    _capacity = 0;
    static_cast<void>(InitPool(capacity));
}


[[nodiscard]] bool CPooledSubPicAllocator::AllocEx(const bool fStatic, ISubPicEx** ppSubPic)
{
    if (!ppSubPic)
    {
        return (false);
    }
    {
        CAutoLock lock(&_poolLock);
        CollectUnUsedItem();

        if (!_free.IsEmpty())
        {
            CPooledSubPic* item{ _free.RemoveHead() };
            if (item->m_spd.type != _type)
            {
                item->_pool = nullptr;
                item->Release();
                item = DoAlloc();
                item->AddRef();
            }
            _using.AddTail(item);
            *ppSubPic = item;
            item->AddRef();
        }
        else
        {
            TRACE_ALLOCATOR("Queue fulfilled. Auto grow.");
            CPooledSubPic* item{ DoAlloc() };
            if (!item)
            {
                ASSERT(0);
                XY_LOG_FATAL("Failed to allocate item");
                return (false);
            }
            _using.AddTail(item);
            item->AddRef();
            ++_capacity;

            *ppSubPic = item;
            item->AddRef();
        }
    }
    if (*ppSubPic != nullptr)
    {
        return true;
    }
    else
    {
        return false;
    }
}

CPooledSubPicAllocator::~CPooledSubPicAllocator()
{
    TRACE_ALLOCATOR("");
    CPooledSubPic* item{ nullptr };
    CAutoLock lock(&_poolLock);
    for (POSITION pos{ _free.GetHeadPosition() }; pos != nullptr;)
    {
        item = _free.GetNext(pos);
        if (item != nullptr)
        {
            item->_pool = nullptr;
            item->Release();
        }
    }
    for (POSITION pos{ _using.GetHeadPosition() }; pos != nullptr;)
    {
        item = _using.GetNext(pos);
        if (item != nullptr)
        {
            item->_pool = nullptr;
            item->Release();
        }
    }
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) CPooledSubPicAllocator::SetSpdColorType(const int color_type)

{
    if (_type != color_type)
    {
        m_pStatic = nullptr;
        _type = color_type;
    }
    return _type;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CPooledSubPicAllocator::IsSpdColorTypeSupported(const int type)

{
    if ((type == MSP_RGBA) ||
        ((type == MSP_XY_AUYV) && (_alpha_blt_dst_type == MSP_YUY2)) ||
        ((type == MSP_AYUV) && ((_alpha_blt_dst_type == MSP_AYUV) || (IsPacked444(_alpha_blt_dst_type)))) ||
        ((type == MSP_AYUV_PLANAR) && ((_alpha_blt_dst_type == MSP_IYUV) ||
                                       (_alpha_blt_dst_type == MSP_YV12) ||
                                       (_alpha_blt_dst_type == MSP_P010) ||
                                       (_alpha_blt_dst_type == MSP_P016) ||
                                       (_alpha_blt_dst_type == MSP_NV12) ||
                                       (_alpha_blt_dst_type == MSP_NV21) ||
                                       (_alpha_blt_dst_type == MSP_YV16) ||
                                       (_alpha_blt_dst_type == MSP_YV24) ||
                                       (_alpha_blt_dst_type == MSP_P210) ||
                                       (_alpha_blt_dst_type == MSP_P216))))
    {
        return true;
    }
    return false;
}

[[nodiscard]] CPooledSubPic* CPooledSubPicAllocator::DoAlloc()
{
    SubPicDesc spd;
    spd.type = _type;
    spd.w = _maxsize.cx;
    spd.h = _maxsize.cy;
    // spd.bpp = 32;
    spd.bpp = (_type == MSP_AYUV_PLANAR) ? 8 : 32;
    spd.pitch = (spd.w * spd.bpp) >> 3;

    // if(!(spd.bits = new BYTE[spd.pitch*spd.h]))
    if (_type == MSP_AYUV_PLANAR)
    {
        spd.bits = reinterpret_cast<BYTE*>(xy_malloc(spd.pitch * spd.h * 4));
    }
    else
    {
        spd.bits = reinterpret_cast<BYTE*>(xy_malloc(spd.pitch * spd.h));
    }
    if (!spd.bits)
    {
        ASSERT(0);
        return (nullptr);
    }
    CPooledSubPic* temp{ nullptr };
    temp = DEBUG_NEW CPooledSubPic{ spd, _alpha_blt_dst_type, this };
    if (!temp)
    {
        xy_free(spd.bits);
        ASSERT(0);
        TRACE_ALLOCATOR("Failed to allocate memory.");
        return (nullptr);
    }
    return temp;
}

void CPooledSubPicAllocator::CollectUnUsedItem()
{
    POSITION pos{ _using.GetHeadPosition() };
    if (pos)
    {
        CPooledSubPic* const item{ _using.RemoveHead() };
        if (item->m_cRef == 1)
        {
            _free.AddTail(item);
        }
        else
        {
            _using.AddTail(item);
        }
    }
    pos = _using.GetHeadPosition();
    if (pos)
    {
        CPooledSubPic* const item{ _using.RemoveHead() };
        if (item->m_cRef == 1)
        {
            _free.AddTail(item);
        }
        else
        {
            _using.AddTail(item);
        }
    }
    if (_free.GetCount() > MAX_FREE_ITEM)
    {
        TRACE_ALLOCATOR("Free items count exceeded " << MAX_FREE_ITEM << ". Auto shrink.");
        CPooledSubPic* const item{ _free.RemoveHead() };
        if (item != nullptr)
        {
            item->_pool = nullptr;
            item->Release();
        }
        --_capacity;
    }
}

CPooledSubPic::~CPooledSubPic()
{
    TRACE_ALLOCATOR("");
    if (_pool != nullptr)
    {
        _pool->OnItemDestruct(this);
    }
    xy_free(m_spd.bits);
    m_spd.bits = nullptr;
}
