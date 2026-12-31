/*
 * (C) 2006-2012 see Authors.txt
 *
 * This file is part of MPC-HC.
 *
 * MPC-HC is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-HC is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include "BaseSub.h"

#include <cstring>
#include <array>

class CGolombBuffer;

class CHdmvSub : public CBaseSub
{
public:
    static const REFERENCE_TIME INVALID_TIME{ _I64_MIN };

    enum HDMV_SEGMENT_TYPE
    {
        NO_SEGMENT = 0xFFFF,
        PALETTE = 0x14,
        OBJECT = 0x15,
        PRESENTATION_SEG = 0x16,
        WINDOW_DEF = 0x17,
        INTERACTIVE_SEG = 0x18,
        END_OF_DISPLAY = 0x80,
        HDMV_SUB1 = 0x81,
        HDMV_SUB2 = 0x82
    };


    struct VIDEO_DESCRIPTOR
    {
        WORD nVideoWidth;
        WORD nVideoHeight;
        BYTE bFrameRate; // <= Frame rate here!
    };

    struct COMPOSITION_DESCRIPTOR
    {
        short nNumber;
        BYTE bState;
    };

    struct SEQUENCE_DESCRIPTOR
    {
        BYTE bFirstIn : 1;
        BYTE bLastIn : 1;
        BYTE bReserved : 6;
    };

    struct HDMV_CLUT
    {
        BYTE id;
        BYTE version_number;
        int size;

        std::array<HDMV_PALETTE, 256U> palette{};

        explicit HDMV_CLUT() : id(0), version_number(0), size(0) { std::memset(palette.data(), 0, sizeof(palette)); }
    };

    struct HDMV_PRESENTATION_SEGMENT
    {
        REFERENCE_TIME rtStart;
        REFERENCE_TIME rtStop;

        VIDEO_DESCRIPTOR video_descriptor;
        COMPOSITION_DESCRIPTOR composition_descriptor;

        byte palette_update_flag;
        HDMV_CLUT CLUT;

        CAtlList<CompositionObject*> objects;

        ~HDMV_PRESENTATION_SEGMENT()
        {
            CompositionObject* pObject;
            while (objects.GetCount() > 0)
            {
                pObject = objects.RemoveHead();
                delete pObject;
            }
        }
    };

    explicit CHdmvSub();
    ~CHdmvSub();

    [[nodiscard]] HRESULT ParseSample(IMediaSample* pSample, REFERENCE_TIME* sampleStart = nullptr);
    HRESULT ParseSample(BYTE* pData, const int lSampleLen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop);

    [[nodiscard]] POSITION GetStartPosition(REFERENCE_TIME rt, const double fps = 0);
    [[nodiscard]] POSITION GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld);
    [[nodiscard]] POSITION GetNext(POSITION pos)
    {
        m_pPresentationSegments.GetNext(pos);
        return pos;
    }


    [[nodiscard]] virtual REFERENCE_TIME GetStart(POSITION nPos)
    {
        HDMV_PRESENTATION_SEGMENT* const pPresentationSegment{ m_pPresentationSegments.GetAt(nPos) };
        return pPresentationSegment != nullptr ? pPresentationSegment->rtStart : INVALID_TIME;
    }
    [[nodiscard]] virtual REFERENCE_TIME GetStop(POSITION nPos)
    {
        HDMV_PRESENTATION_SEGMENT* const pPresentationSegment{ m_pPresentationSegments.GetAt(nPos) };
        return pPresentationSegment != nullptr ? pPresentationSegment->rtStop : INVALID_TIME;
    }

    void Render(SubPicDesc& spd, const REFERENCE_TIME rt, RECT& bbox);
    [[nodiscard]] HRESULT GetTextureSize(POSITION pos, SIZE& MaxTextureSize, SIZE& VideoSize, POINT& VideoTopLeft);
    void Reset();
    virtual HRESULT SetYuvType(ColorType colorType, YuvRangeType yuvRangeType);

private:
    HDMV_SEGMENT_TYPE m_nCurSegment;
    std::array<BYTE, 3U> m_header{};
    int m_headerSize{ 0 };
    REFERENCE_TIME m_segmentStart{ INVALID_TIME };
    BYTE* m_pSegBuffer;
    int m_nTotalSegBuffer;
    int m_nSegBufferPos;
    int m_nSegSize;

    HDMV_PRESENTATION_SEGMENT* m_pCurrentPresentationSegment;
    CAtlList<HDMV_PRESENTATION_SEGMENT*> m_pPresentationSegments;

    std::array<HDMV_CLUT, 256U> m_CLUTs;
    std::array<CompositionObject, 64U> m_compositionObjects;
    std::size_t m_objectCount{ 0U };


    void ParsePresentationSegment(const REFERENCE_TIME rt, CGolombBuffer* const pGBuffer);
    void EnqueuePresentationSegment(const REFERENCE_TIME rt);

    void ParsePalette(CGolombBuffer* pGBuffer, const unsigned short nSize);
    void ParseObject(CGolombBuffer* pGBuffer, const unsigned short nUnitSize);

    void ParseVideoDescriptor(CGolombBuffer* const pGBuffer, VIDEO_DESCRIPTOR* const pVideoDescriptor);
    void ParseCompositionDescriptor(CGolombBuffer* const pGBuffer, COMPOSITION_DESCRIPTOR* const pCompositionDescriptor);
    bool ParseCompositionObject(CGolombBuffer* const pGBuffer, CompositionObject* const pCompositionObject);

    void AllocSegment(const int nSize);

    [[nodiscard]] HDMV_PRESENTATION_SEGMENT* FindPresentationSegment(const REFERENCE_TIME rt);
    [[nodiscard]] CompositionObject* FindObject(const WORD id);
    void ClearEpoch();
};
