#pragma once

#include "MemSubPic.h"

class CPooledSubPic;

class CPooledSubPicAllocator : public CSubPicExAllocatorImpl
{
public:
    static const int MAX_FREE_ITEM{ 2 };

public:
    void OnItemDestruct(void* const Item);

    [[nodiscard]] bool STDMETHODCALLTYPE InitPool(int capacity);

    CPooledSubPicAllocator(const int alpha_blt_dst_type, const SIZE maxsize, const int capacity, const int type = -1);
    virtual ~CPooledSubPicAllocator();

private:
    CCritSec _poolLock;

    int _type;
    int _alpha_blt_dst_type;
    CSize _maxsize;
    int _capacity;
    CAtlList<CPooledSubPic*> _free;
    CAtlList<CPooledSubPic*> _using;

    [[nodiscard]] CPooledSubPic* DoAlloc();
    [[nodiscard]] virtual bool AllocEx(const bool fStatic, ISubPicEx** ppSubPic);

    void CollectUnUsedItem();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) SetSpdColorType(int color_type);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsSpdColorTypeSupported(int type);
};

class CPooledSubPic : public CMemSubPic
{
    friend class CPooledSubPicAllocator;

public:
    CPooledSubPic(SubPicDesc& spd, const int alpha_blt_dst_type, CPooledSubPicAllocator* const pool) : CMemSubPic(spd, alpha_blt_dst_type), _pool(pool) {}
    virtual ~CPooledSubPic();

private:
    CCritSec _csLock;
    CPooledSubPicAllocator* _pool;
};
