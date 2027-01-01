#pragma once

#include <atlcoll.h>

class CFontInstaller
{
    HANDLE(WINAPI* pAddFontMemResourceEx)(PVOID, DWORD, PVOID, DWORD*);
    BOOL(WINAPI* pRemoveFontMemResourceEx)(HANDLE);
    int(WINAPI* pAddFontResourceEx)(LPCTSTR, DWORD, PVOID);
    BOOL(WINAPI* pRemoveFontResourceEx)(LPCTSTR, DWORD, PVOID);
    BOOL(WINAPI* pMoveFileEx)(LPCTSTR, LPCTSTR, DWORD);

    CAtlList<HANDLE> m_fonts;
    CAtlList<CString> m_files;
    [[nodiscard]] bool InstallFontMemory(const void* const pData, const UINT len);
    [[nodiscard]] bool InstallFontFile(const void* const pData, const UINT len);

public:
    explicit CFontInstaller();
    virtual ~CFontInstaller();

    [[nodiscard]] bool InstallFont(const CAtlArray<BYTE>& data);
    [[nodiscard]] bool InstallFont(const void* const pData, const UINT len);
    void UninstallFonts();
};
