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

#include "Rasterizer.h"
#include <array>


struct HDMV_PALETTE
{
    BYTE entry_id;
    BYTE Y;
    BYTE Cr;
    BYTE Cb;
    BYTE T; // HDMV rule : 0 transparent, 255 opaque (compatible DirectX)
};

class CGolombBuffer;

class CompositionObject : Rasterizer
{
public:
    enum ColorType
    {
        NONE,
        YUV_Rec601,
        YUV_Rec709,
        YUV_Rec2020,
        RGB
    };
    enum YuvRangeType
    {
        RANGE_NONE,
        RANGE_TV,
        RANGE_PC
    };

public:
    short m_object_id_ref;
    BYTE m_window_id_ref;
    bool m_object_cropped_flag;
    bool m_forced_on_flag;
    BYTE m_version_number;

    short m_horizontal_position;
    short m_vertical_position;
    short m_width;
    short m_height;

    short m_cropping_horizontal_position;
    short m_cropping_vertical_position;
    short m_cropping_width;
    short m_cropping_height;

    explicit CompositionObject();
    ~CompositionObject();

    void ClearRLEData();
    void SetRLEData(const BYTE* const pBuffer, const int nSize, const int nTotalSize);
    void AppendRLEData(const BYTE* const pBuffer, const int nSize);
    [[nodiscard]] constexpr const BYTE* GetRLEData() const { return m_pRLEData; }
    [[nodiscard]] constexpr int GetRLEDataSize() const { return m_nRLEDataSize; }
    [[nodiscard]] constexpr bool IsRLEComplete() const { return (m_nRLEDataSize > 0) && (m_nRLEPos == m_nRLEDataSize); }
    void RenderHdmv(SubPicDesc& spd);
    void RenderDvb(SubPicDesc& spd, const int nX, const int nY, const BYTE depth, RECT* const dirtyRect = nullptr /* in-out */);
    void WriteSeg(SubPicDesc& spd, short nX, short nY, short nCount, short nPaletteIndex);
    void InitColor(const SubPicDesc& spd, const BYTE dvbDepth = 0);
    void SetPalette(const int nNbEntry, HDMV_PALETTE* const pPalette, const ColorType color_type, const YuvRangeType yuv_range);
    void SetPalette(const int nNbEntry, DWORD* dwColors);
    [[nodiscard]] bool HavePalette()
    {
        return !m_Palette.IsEmpty();
    }

    CompositionObject* Copy()
    {
        CompositionObject* const pCompositionObject{ DEBUG_NEW CompositionObject() };

        pCompositionObject->m_object_id_ref = m_object_id_ref;
        pCompositionObject->m_version_number = m_version_number;
        pCompositionObject->SetRLEData(m_pRLEData, m_nRLEDataSize, m_nRLEDataSize);

        return pCompositionObject;
    }

public:
    static bool m_output_tv_range_rgb; // fix me
private:
    BYTE* m_pRLEData;
    int m_nRLEDataSize;
    int m_nRLEPos;

    CAtlArray<HDMV_PALETTE> m_Palette;
    ColorType m_OriginalColorType;
    YuvRangeType m_OriginalYuvRangeType;

    std::array<DWORD, 256U> m_Colors{};
    int m_colorType;

    void DvbRenderField(SubPicDesc& spd, CGolombBuffer& gb, const int nXStart, const int nYStart, const int nYEnd, const BYTE depth, RECT* const dirtyRect = nullptr);
    void Dvb2PixelsCodeString(SubPicDesc& spd, CGolombBuffer& gb, int& nX, const int nY, const int nXEnd, const BYTE* const map, RECT* const dirtyRect = nullptr);
    void Dvb4PixelsCodeString(SubPicDesc& spd, CGolombBuffer& gb, int& nX, const int nY, const int nXEnd, const BYTE* const map, RECT* const dirtyRect = nullptr);
    void Dvb8PixelsCodeString(SubPicDesc& spd, CGolombBuffer& gb, int& nX, const int nY, const int nXEnd, RECT* const dirtyRect = nullptr);
};
