/*
 * (C) 2008-2012 see Authors.txt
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

class CGolombBuffer
{
public:
    CGolombBuffer(BYTE* const pBuffer, const int nSize);
    ~CGolombBuffer();

    [[nodiscard]] UINT64 BitRead(const int nBits, const bool fPeek = false);
    UINT64 UExpGolombRead();
    INT64 SExpGolombRead();
    void BitByteAlign();

    [[nodiscard]] inline BYTE ReadByte() { return static_cast<BYTE>(BitRead(8)); }
    [[nodiscard]] inline short ReadShort() { return static_cast<short>(BitRead(16)); }
    [[nodiscard]] inline DWORD ReadDword() { return static_cast<DWORD>(BitRead(32)); }
    void ReadBuffer(BYTE* const pDest, int nSize);

    void Reset();
    void Reset(BYTE* const pNewBuffer, const int nNewSize);

    void SetSize(const int nValue) { m_nSize = nValue; }
    [[nodiscard]] int GetSize() const { return m_nSize; }
    [[nodiscard]] int RemainingSize() const { return m_nSize - m_nBitPos; }
    [[nodiscard]] bool IsEOF() const { return m_nBitPos >= m_nSize; }
    [[nodiscard]] int GetPos();
    [[nodiscard]] BYTE* GetBufferPos() { return m_pBuffer + m_nBitPos; }

    void SkipBytes(const int nCount);

private:
    BYTE* m_pBuffer;
    int m_nSize;
    int m_nBitPos;
    int m_bitlen;
    INT64 m_bitbuff;
};
