#ifndef __XY_WIDEN_REGOIN_ECAEEA0A_9D51_4284_B0AE_081AF0E75438_H__
#define __XY_WIDEN_REGOIN_ECAEEA0A_9D51_4284_B0AE_081AF0E75438_H__

class WidenRegionCreaterImpl;
class WidenRegionCreater
{
public:
    using SpanBuffer = tSpanBuffer;

public:
    static WidenRegionCreater* GetDefaultWidenRegionCreater();

    void xy_overlap_region(SpanBuffer* const dst, const SpanBuffer& src, const int rx, const int ry);

private:
    explicit WidenRegionCreater();
    ~WidenRegionCreater();

    WidenRegionCreaterImpl* m_impl;
};

#endif // __XY_WIDEN_REGOIN_ECAEEA0A_9D51_4284_B0AE_081AF0E75438_H__
