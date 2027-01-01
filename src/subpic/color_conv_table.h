/************************************************************************/
/* author:      xy                                                      */
/* date:        20110914                                                */
/* description: color table for yuv rgb convertion,                     */
/*              support bt.601, bt.709 and bt.2020                      */
/************************************************************************/
#ifndef __COLOR_CONV_TABLE_H_53D078BB_BBA1_441B_9728_67E29A1CB521__
#define __COLOR_CONV_TABLE_H_53D078BB_BBA1_441B_9728_67E29A1CB521__

#include <WTypes.h>

struct ColorConvTable
{
    enum YuvMatrixType
    {
        NONE,
        BT601,
        BT709,
        BT2020
    };

    enum YuvRangeType
    {
        RANGE_NONE,
        RANGE_TV,
        RANGE_PC
    };

    static void SetDefaultConvType(const YuvMatrixType yuv_type, const YuvRangeType range);

    [[nodiscard]] static YuvMatrixType GetDefaultYUVType();
    [[nodiscard]] static YuvRangeType GetDefaultRangeType();

    [[nodiscard]] static DWORD Argb2Ayuv(const DWORD argb);
    [[nodiscard]] static DWORD Argb2Ayuv_TV_BT601(const DWORD argb);
    [[nodiscard]] static DWORD Argb2Auyv(const DWORD argb);
    [[nodiscard]] static DWORD Ayuv2Auyv(const DWORD ayuv);
    [[nodiscard]] static DWORD Rgb2Y(const int r8, const int g8, const int b8);
    [[nodiscard]] static DWORD PreMulArgb2Ayuv(const int a8, const int r8, const int g8, const int b8);

    [[nodiscard]] static DWORD Ayuv2Argb(const DWORD ayuv);
    [[nodiscard]] static DWORD Ayuv2Argb_TV_BT601(const DWORD ayuv);
    static DWORD A8Y8U8V8_To_ARGB_TV_BT601(const int a8, const int y8, const int u8, const int v8);
    static DWORD A8Y8U8V8_To_ARGB_PC_BT601(const int a8, const int y8, const int u8, const int v8);
    [[nodiscard]] static DWORD Ayuv2Argb_TV_BT709(const DWORD ayuv);
    static DWORD A8Y8U8V8_To_ARGB_TV_BT709(const int a8, const int y8, const int u8, const int v8);
    static DWORD A8Y8U8V8_To_ARGB_PC_BT709(const int a8, const int y8, const int u8, const int v8);
    [[nodiscard]] static DWORD Ayuv2Argb_TV_BT2020(const DWORD ayuv);
    static DWORD A8Y8U8V8_To_ARGB_TV_BT2020(const int a8, const int y8, const int u8, const int v8);
    static DWORD A8Y8U8V8_To_ARGB_PC_BT2020(const int a8, const int y8, const int u8, const int v8);

    static DWORD A8Y8U8V8_PC_To_TV(const int a8, int y8, int u8, int v8);
    static DWORD A8Y8U8V8_TV_To_PC(const int a8, int y8, int u8, int v8);

    // should not past NONE into it
    static DWORD A8Y8U8V8_TO_AYUV(
        const int a8, const int y8, const int u8, const int v8,
        const YuvRangeType in_range, const YuvMatrixType in_type,
        const YuvRangeType out_range, const YuvMatrixType out_type);
    static DWORD A8Y8U8V8_TO_CUR_AYUV(const int a8, const int y8, const int u8, const int v8,
                                      const YuvRangeType in_range, const YuvMatrixType in_type);
    static DWORD A8Y8U8V8_TO_ARGB(
        const int a8, const int y8, const int u8, const int v8,
        const YuvRangeType in_range, const YuvMatrixType in_type,
        const bool output_tv_level);

    [[nodiscard]] static DWORD RGB_PC_TO_TV(const DWORD argb);

    [[nodiscard]] static DWORD VSFilterCompactCorretion(const DWORD argb, const bool output_tv_level);

private:
    explicit ColorConvTable();
};

#endif // end of __COLOR_CONV_TABLE_H_53D078BB_BBA1_441B_9728_67E29A1CB521__
