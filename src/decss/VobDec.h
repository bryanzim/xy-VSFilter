#pragma once

class CVobDec
{
    int m_lfsr0, m_lfsr1;

    void ClockLfsr0Forward(int& lfsr0);
    void ClockLfsr1Forward(int& lfsr1);
    void ClockBackward(int& lfsr0, int& lfsr1);
    void Salt(const BYTE salt[5U], int& lfsr0, int& lfsr1);
    [[nodiscard]] int FindLfsr(const BYTE* const crypt, const int offset, const BYTE* const plain);

public:
    explicit CVobDec();
    virtual ~CVobDec();

    bool m_fFoundKey;

    [[nodiscard]] bool FindKey(BYTE* buff);
    void Decrypt(BYTE* buff);
};
