#pragma once

#pragma warning(disable : 4200)

#include <array>
#include <atlbase.h>
#include <atlcoll.h>
// #include <winioctl.h> // platform sdk
#include "..\..\include\winddk\ntddcdvd.h"

class CDVDSession
{
protected:
    HANDLE m_hDrive;

    DVD_SESSION_ID m_session;
    bool BeginSession();
    void EndSession();

    std::array<BYTE, 5U> m_SessionKey{};
    bool Authenticate();

    std::array<BYTE, 6U> m_DiscKey{};
    std::array<BYTE, 6U> m_TitleKey{};
    [[nodiscard]] bool GetDiscKey();
    [[nodiscard]] bool GetTitleKey(const int lba, BYTE* const pKey);

public:
    explicit CDVDSession();
    virtual ~CDVDSession();

    bool Open(const LPCTSTR path);
    void Close();

    operator HANDLE() { return m_hDrive; }
    operator DVD_SESSION_ID() { return m_session; }

    bool SendKey(const DVD_KEY_TYPE KeyType, BYTE* const pKeyData);
    bool ReadKey(const DVD_KEY_TYPE KeyType, BYTE* const pKeyData, const int lba = 0);
};

class CLBAFile : private CFile
{
    using CFile::Open;
    using CFile::GetLength;
    using CFile::GetPosition;
    using CFile::Seek;
    using CFile::Read;

public:
    explicit CLBAFile();
    virtual ~CLBAFile();

    [[nodiscard]] bool IsOpen();

    bool Open(const LPCTSTR path);
    void Close();

    [[nodiscard]] int GetLength();
    [[nodiscard]] int GetPosition();
    int Seek(const int lba);
    bool Read(BYTE* const buff);
};

class CVobFile : public CDVDSession
{
    // all files
    using file_t = struct
    {
        CString fn;
        int size;
    };
    CAtlArray<file_t> m_files;
    int m_iFile;
    int m_pos, m_size, m_offset;

    // currently opened file
    CLBAFile m_file;

    // attribs
    bool m_fDVD, m_fHasDiscKey, m_fHasTitleKey;

public:
    explicit CVobFile();
    virtual ~CVobFile();

    [[nodiscard]] bool IsDVD();
    [[nodiscard]] bool HasDiscKey(BYTE* const key);
    [[nodiscard]] bool HasTitleKey(BYTE* const key);

    bool Open(CString fn, CAtlList<CString>& files /* out */); // vts ifo
    bool Open(CAtlList<CString>& files, int offset = -1);      // vts vobs, video vob offset in lba
    void Close();

    [[nodiscard]] int GetLength();
    [[nodiscard]] int GetPosition();
    int Seek(int pos);
    bool Read(BYTE* const buff);
};
