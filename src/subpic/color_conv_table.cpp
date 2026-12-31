#include "stdafx.h"
#include "color_conv_table.h"
#include <cstdint>
#include <cstring>
#include <array>

/************************************
Formula:
 Ey => [0,1]
 Eu => [-0.5,0.5]
 Ev => [-0.5,0.5]
 Er => [0,1]
 Eg => [0,1]
 Eb => [0,1]

 1  = Kr + Kg + Kb
 Ey = Kr * Er + Kg * Eg + Kb * Eb;
 Eu = (Eb - Ey) / (1 - Kb) / 2;
 Ev = (Er - Ey) / (1 - Kr) / 2;

Quantization:
 ANY = ANY * RANGE_SIZE + BASE

Range:
 TV Level
   Y => [16, 235]
   U => [16, 240]
   V => [16, 240]

   R => [16, 235]
   G => [16, 235]
   B => [16, 235]
 PC Level
   Y => [0,255]
   U => [0,255]
   V => [0,255]

   R => [0,255]
   G => [0,255]
   B => [0,255]
************************************/

using ConvMatrix3x4 = std::array<std::array<float, 4U>, 3U>;

// RGB to YUV
#define DEFINE_YUV_MATRIX(Kr, Kg, Kb) {{                                           \
    {                        Kr,                   Kg,                        Kb, 0 }, \
    {      -Kr / ((1 - Kb) * 2), -Kg / ((1 - Kb) * 2), (1 - Kb) / ((1 - Kb) * 2), 0 }, \
    { (1 - Kr) / ((1 - Kr) * 2), -Kg / ((1 - Kr) * 2),      -Kb / ((1 - Kr) * 2), 0 } \
}}

// YUV to RGB: INV stand for inverse
#define DEFINE_YUV_MATRIX_INV(Kr, Kg, Kb) {{                     \
    { 1,                       0,            2 * (1 - Kr), 0 }, \
    { 1, -2 * (1 - Kb) * Kb / Kg, -2 * (1 - Kr) * Kr / Kg, 0 }, \
    { 1,            2 * (1 - Kb),                       0, 0 }  \
}}

const ConvMatrix3x4 MATRIX_BT_601 DEFINE_YUV_MATRIX(0.299f, 0.587f, 0.114f);
const ConvMatrix3x4 MATRIX_BT_601_INV DEFINE_YUV_MATRIX_INV(0.299f, 0.587f, 0.114f);
const ConvMatrix3x4 MATRIX_BT_709 DEFINE_YUV_MATRIX(0.2126f, 0.7152f, 0.0722f);
const ConvMatrix3x4 MATRIX_BT_709_INV DEFINE_YUV_MATRIX_INV(0.2126f, 0.7152f, 0.0722f);
const ConvMatrix3x4 MATRIX_BT_2020 DEFINE_YUV_MATRIX(0.2627f, 0.678f, 0.0593f);
const ConvMatrix3x4 MATRIX_BT_2020_INV DEFINE_YUV_MATRIX_INV(0.2627f, 0.678f, 0.0593f);
const ConvMatrix3x4 YUV_PC{{
    { 255,   0,   0,   0 },
    {   0, 255,   0, 128 },
    {   0,   0, 255, 128 }
}};
const ConvMatrix3x4 YUV_PC_INV{{
    { 1 / 255.0f,          0,          0,             0 },
    {          0, 1 / 255.0f,          0, -128 / 255.0f },
    {          0,          0, 1 / 255.0f, -128 / 255.0f }
}};
const ConvMatrix3x4 YUV_TV{{
    { 219,   0,   0,  16 },
    {   0, 224,   0, 128 },
    {   0,   0, 224, 128 }
}};
const ConvMatrix3x4 YUV_TV_INV{{
    { 1 / 219.0f,          0,          0,  -16 / 219.0f },
    {          0, 1 / 224.0f,          0, -128 / 224.0f },
    {          0,          0, 1 / 224.0f, -128 / 224.0f }
}};
const ConvMatrix3x4 RGB_PC{{
    { 255,   0,   0, 0 },
    {   0, 255,   0, 0 },
    {   0,   0, 255, 0 }
}};
const ConvMatrix3x4 RGB_PC_INV{{
    { 1 / 255.0f,          0,          0, 0 },
    {          0, 1 / 255.0f,          0, 0 },
    {          0,          0, 1 / 255.0f, 0 }
}};
const ConvMatrix3x4 RGB_TV{{
    { 219,   0,   0, 16 },
    {   0, 219,   0, 16 },
    {   0,   0, 219, 16 }
}};
const ConvMatrix3x4 RGB_TV_INV{{
    { 1 / 219.0f,          0,          0, -16 / 219.0f },
    {          0, 1 / 219.0f,          0, -16 / 219.0f },
    {          0,          0, 1 / 219.0f, -16 / 219.0f }
}};
const ConvMatrix3x4 IDENTITY{{
    { 1, 0, 0, 0 },
    { 0, 1, 0, 0 },
    { 0, 0, 1, 0 }
}};

[[nodiscard]] inline int clip(int value, const int upper_bound)

{
    value &= ~(value >> 31);                                                // value = value > 0 ? value : 0
    return value ^ ((value ^ upper_bound) & ((upper_bound - value) >> 31)); // value = value < upper_bound ? value : upper_bound
}

#define E(M, i, j) M[i * 4 + j]

void MultiplyMatrix(float* const lhs_in_out, const float* const rhs)
{
    float tmp1;
    float tmp2;
    float tmp3;

    tmp1 = E(lhs_in_out, 0, 0);
    tmp2 = E(lhs_in_out, 0, 1);
    tmp3 = E(lhs_in_out, 0, 2);

    E(lhs_in_out, 0, 0) = tmp1 * E(rhs, 0, 0) + tmp2 * E(rhs, 1, 0) + tmp3 * E(rhs, 2, 0);
    E(lhs_in_out, 0, 1) = tmp1 * E(rhs, 0, 1) + tmp2 * E(rhs, 1, 1) + tmp3 * E(rhs, 2, 1);
    E(lhs_in_out, 0, 2) = tmp1 * E(rhs, 0, 2) + tmp2 * E(rhs, 1, 2) + tmp3 * E(rhs, 2, 2);
    E(lhs_in_out, 0, 3) = tmp1 * E(rhs, 0, 3) + tmp2 * E(rhs, 1, 3) + tmp3 * E(rhs, 2, 3) + E(lhs_in_out, 0, 3);

    tmp1 = E(lhs_in_out, 1, 0);
    tmp2 = E(lhs_in_out, 1, 1);
    tmp3 = E(lhs_in_out, 1, 2);

    E(lhs_in_out, 1, 0) = tmp1 * E(rhs, 0, 0) + tmp2 * E(rhs, 1, 0) + tmp3 * E(rhs, 2, 0);
    E(lhs_in_out, 1, 1) = tmp1 * E(rhs, 0, 1) + tmp2 * E(rhs, 1, 1) + tmp3 * E(rhs, 2, 1);
    E(lhs_in_out, 1, 2) = tmp1 * E(rhs, 0, 2) + tmp2 * E(rhs, 1, 2) + tmp3 * E(rhs, 2, 2);
    E(lhs_in_out, 1, 3) = tmp1 * E(rhs, 0, 3) + tmp2 * E(rhs, 1, 3) + tmp3 * E(rhs, 2, 3) + E(lhs_in_out, 1, 3);

    tmp1 = E(lhs_in_out, 2, 0);
    tmp2 = E(lhs_in_out, 2, 1);
    tmp3 = E(lhs_in_out, 2, 2);

    E(lhs_in_out, 2, 0) = tmp1 * E(rhs, 0, 0) + tmp2 * E(rhs, 1, 0) + tmp3 * E(rhs, 2, 0);
    E(lhs_in_out, 2, 1) = tmp1 * E(rhs, 0, 1) + tmp2 * E(rhs, 1, 1) + tmp3 * E(rhs, 2, 1);
    E(lhs_in_out, 2, 2) = tmp1 * E(rhs, 0, 2) + tmp2 * E(rhs, 1, 2) + tmp3 * E(rhs, 2, 2);
    E(lhs_in_out, 2, 3) = tmp1 * E(rhs, 0, 3) + tmp2 * E(rhs, 1, 3) + tmp3 * E(rhs, 2, 3) + E(lhs_in_out, 2, 3);
}

class ConvMatrix
{
public:
    enum LevelType
    {
        LEVEL_TV,
        LEVEL_PC,
        LEVEL_COUNT
    };
    enum ColorType
    {
        COLOR_YUV_601,
        COLOR_YUV_709,
        COLOR_YUV_2020,
        COLOR_RGB,
        COLOR_COUNT
    };

public:
    explicit ConvMatrix();
    virtual ~ConvMatrix();

    [[nodiscard]] bool Init();
    [[nodiscard]] DWORD Convert(const int x1, const int x2, const int x3, const int in_level, const int in_type, const int out_level, const int out_type);
    [[nodiscard]] static DWORD DoConvert(const int x1, const int x2, const int x3, const int* const matrix);

    [[nodiscard]] DWORD VSFilterCompactCorretion(const int r8, const int g8, const int b8, const int output_rgb_level);
    void InitMatrix(const int in_level, const int in_type, const int out_level, const int out_type);
    void InitVSFilterCompactCorretionMatrix();

private:
    std::array<std::array<const float*, COLOR_COUNT>, LEVEL_COUNT> MATRIX_DE_QUAN{};
    std::array<const float*, COLOR_COUNT> MATRIX_INV_TRANS{};
    std::array<const float*, COLOR_COUNT> MATRIX_TRANS{};
    std::array<std::array<const float*, COLOR_COUNT>, LEVEL_COUNT> MATRIX_QUAN{};

    // m_matrix[in_level][in_type][out_level][out_type]
    std::array<std::array<std::array<std::array<int*, COLOR_COUNT>, LEVEL_COUNT>, COLOR_COUNT>, LEVEL_COUNT> m_matrix{};

    std::array<std::array<std::array<int, 4U>, 3U>, LEVEL_COUNT> m_matrix_vsfilter_compact_corretion{};
};

ConvMatrix::ConvMatrix()
{
    std::memset(m_matrix.data(), 0, static_cast<int>(LEVEL_COUNT) * static_cast<int>(COLOR_COUNT) * static_cast<int>(LEVEL_COUNT) * static_cast<int>(COLOR_COUNT) * sizeof(float*));
}

ConvMatrix::~ConvMatrix()

{
    int** const p_matrix{ reinterpret_cast<int**>(m_matrix.data()) };
    for (int i{ 0 }; i < static_cast<int>(LEVEL_COUNT) * static_cast<int>(COLOR_COUNT) * static_cast<int>(LEVEL_COUNT) * static_cast<int>(COLOR_COUNT); ++i)
    {
        if (p_matrix[i])
        {
            delete[] p_matrix[i];
            p_matrix[i] = nullptr;
        }
    }
}

[[nodiscard]] bool ConvMatrix::Init()
{
    MATRIX_DE_QUAN[LEVEL_TV][COLOR_YUV_601] = &YUV_TV_INV[0U][0U];
    MATRIX_DE_QUAN[LEVEL_TV][COLOR_YUV_709] = &YUV_TV_INV[0U][0U];
    MATRIX_DE_QUAN[LEVEL_TV][COLOR_YUV_2020] = &YUV_TV_INV[0U][0U];
    MATRIX_DE_QUAN[LEVEL_TV][COLOR_RGB] = &RGB_TV_INV[0U][0U];

    MATRIX_DE_QUAN[LEVEL_PC][COLOR_YUV_601] = &YUV_PC_INV[0U][0U];
    MATRIX_DE_QUAN[LEVEL_PC][COLOR_YUV_709] = &YUV_PC_INV[0U][0U];
    MATRIX_DE_QUAN[LEVEL_PC][COLOR_YUV_2020] = &YUV_PC_INV[0U][0U];
    MATRIX_DE_QUAN[LEVEL_PC][COLOR_RGB] = &RGB_PC_INV[0U][0U];

    MATRIX_INV_TRANS[COLOR_YUV_601] = &MATRIX_BT_601_INV[0U][0U];
    MATRIX_INV_TRANS[COLOR_YUV_709] = &MATRIX_BT_709_INV[0U][0U];
    MATRIX_INV_TRANS[COLOR_YUV_2020] = &MATRIX_BT_2020_INV[0U][0U];
    MATRIX_INV_TRANS[COLOR_RGB] = &IDENTITY[0U][0U];

    MATRIX_TRANS[COLOR_YUV_601] = &MATRIX_BT_601[0U][0U];
    MATRIX_TRANS[COLOR_YUV_709] = &MATRIX_BT_709[0U][0U];
    MATRIX_TRANS[COLOR_YUV_2020] = &MATRIX_BT_2020[0U][0U];
    MATRIX_TRANS[COLOR_RGB] = &IDENTITY[0U][0U];

    MATRIX_QUAN[LEVEL_TV][COLOR_YUV_601] = &YUV_TV[0U][0U];
    MATRIX_QUAN[LEVEL_TV][COLOR_YUV_709] = &YUV_TV[0U][0U];
    MATRIX_QUAN[LEVEL_TV][COLOR_YUV_2020] = &YUV_TV[0U][0U];
    MATRIX_QUAN[LEVEL_TV][COLOR_RGB] = &RGB_TV[0U][0U];

    MATRIX_QUAN[LEVEL_PC][COLOR_YUV_601] = &YUV_PC[0U][0U];
    MATRIX_QUAN[LEVEL_PC][COLOR_YUV_709] = &YUV_PC[0U][0U];
    MATRIX_QUAN[LEVEL_PC][COLOR_YUV_2020] = &YUV_PC[0U][0U];
    MATRIX_QUAN[LEVEL_PC][COLOR_RGB] = &RGB_PC[0U][0U];

    InitVSFilterCompactCorretionMatrix();
    // InitMatrix(LEVEL_PC, COLOR_RGB, LEVEL_TV, COLOR_YUV_601);
    // InitMatrix(LEVEL_PC, COLOR_RGB, LEVEL_TV, COLOR_YUV_709);
    // InitMatrix(LEVEL_PC, COLOR_RGB, LEVEL_TV, COLOR_YUV_2020);
    // InitMatrix(LEVEL_TV, COLOR_YUV_601, LEVEL_PC, COLOR_RGB);
    // InitMatrix(LEVEL_TV, COLOR_YUV_709, LEVEL_PC, COLOR_RGB);
    // InitMatrix(LEVEL_TV, COLOR_YUV_2020, LEVEL_PC, COLOR_RGB);

    // InitMatrix(LEVEL_TV, COLOR_RGB, LEVEL_TV, COLOR_YUV_601);
    // InitMatrix(LEVEL_TV, COLOR_RGB, LEVEL_TV, COLOR_YUV_709);
    // InitMatrix(LEVEL_TV, COLOR_RGB, LEVEL_TV, COLOR_YUV_2020);
    // InitMatrix(LEVEL_TV, COLOR_YUV_601, LEVEL_TV, COLOR_RGB);
    // InitMatrix(LEVEL_TV, COLOR_YUV_709, LEVEL_TV, COLOR_RGB);
    // InitMatrix(LEVEL_TV, COLOR_YUV_2020, LEVEL_TV, COLOR_RGB);
    return true;
}

void ConvMatrix::InitMatrix(const int in_level, const int in_type, const int out_level, const int out_type)
{
    int*& out_matrix{ m_matrix[in_level][in_type][out_level][out_type] };
    if (out_matrix)
    {
        return;
    }
    out_matrix = DEBUG_NEW int[3U * 4];
    ASSERT(out_matrix);

    ConvMatrix3x4 matrix{};
    float* const p_matrix{ &matrix[0U][0U] };
    std::memcpy(p_matrix, MATRIX_QUAN[out_level][out_type], 3 * 4 * sizeof(float));
    MultiplyMatrix(p_matrix, MATRIX_TRANS[out_type]);
    MultiplyMatrix(p_matrix, MATRIX_INV_TRANS[in_type]);
    MultiplyMatrix(p_matrix, MATRIX_DE_QUAN[in_level][in_type]);
    for (int i{ 0 }; i < 3 * 4; ++i)
    {
        out_matrix[i] = p_matrix[i] * (1 << 16) + 0.5f;
        ASSERT(out_matrix[i] < (1 << 24));
    }
}

void ConvMatrix::InitVSFilterCompactCorretionMatrix()
{
    int* out_matrix{ &m_matrix_vsfilter_compact_corretion[LEVEL_PC][0U][0U] };

    ConvMatrix3x4 matrix{};
    float* const p_matrix{ &matrix[0U][0U] };
    std::memcpy(p_matrix, MATRIX_INV_TRANS[COLOR_YUV_709], 3 * 4 * sizeof(float));
    MultiplyMatrix(p_matrix, MATRIX_TRANS[COLOR_YUV_601]);
    for (int i{ 0 }; i < 3 * 4; ++i)
    {
        out_matrix[i] = p_matrix[i] * (1 << 16) + 0.5f;
        ASSERT(out_matrix[i] < (1 << 24));
    }

    out_matrix = &m_matrix_vsfilter_compact_corretion[LEVEL_TV][0U][0U];
    std::memcpy(p_matrix, MATRIX_QUAN[LEVEL_TV][COLOR_RGB], 3 * 4 * sizeof(float));
    MultiplyMatrix(p_matrix, MATRIX_INV_TRANS[COLOR_YUV_709]);
    MultiplyMatrix(p_matrix, MATRIX_TRANS[COLOR_YUV_601]);
    MultiplyMatrix(p_matrix, MATRIX_DE_QUAN[LEVEL_PC][COLOR_RGB]);
    for (int i{ 0 }; i < 3 * 4; ++i)
    {
        out_matrix[i] = p_matrix[i] * (1 << 16) + 0.5f;
        ASSERT(out_matrix[i] < (1 << 24));
    }
}

[[nodiscard]] DWORD ConvMatrix::Convert(const int x1, const int x2, const int x3, const int in_level, const int in_type, const int out_level, const int out_type)
{
    int* const& matrix_int{ m_matrix[in_level][in_type][out_level][out_type] };
    if (!matrix_int)
    {
        InitMatrix(in_level, in_type, out_level, out_type);
        ASSERT(matrix_int);
    }
    return DoConvert(x1, x2, x3, matrix_int);
}

[[nodiscard]] DWORD ConvMatrix::DoConvert(const int x1, const int x2, const int x3, const int* const matrix)
{
    ASSERT(matrix);
    int tmp1{ (E(matrix, 0, 0) * x1 + E(matrix, 0, 1) * x2 + E(matrix, 0, 2) * x3 + E(matrix, 0, 3) + (1 << 15)) >> 16 };
    int tmp2{ (E(matrix, 1, 0) * x1 + E(matrix, 1, 1) * x2 + E(matrix, 1, 2) * x3 + E(matrix, 1, 3) + (1 << 15)) >> 16 };
    int tmp3{ (E(matrix, 2, 0) * x1 + E(matrix, 2, 1) * x2 + E(matrix, 2, 2) * x3 + E(matrix, 2, 3) + (1 << 15)) >> 16 };
    tmp1 = clip(tmp1, 255);
    tmp2 = clip(tmp2, 255);
    tmp3 = clip(tmp3, 255);
    return (tmp1 << 16) | (tmp2 << 8) | tmp3;
}

[[nodiscard]] DWORD ConvMatrix::VSFilterCompactCorretion(const int r8, const int g8, const int b8, const int output_rgb_level)
{
    ASSERT(((output_rgb_level == LEVEL_PC) || (output_rgb_level == LEVEL_TV)));
    return DoConvert(r8, g8, b8, &m_matrix_vsfilter_compact_corretion[output_rgb_level][0U][0U]);
}

//////////////////////////////////////////////////////////////////////////

const int FRACTION_BITS{ 16 };
const int FRACTION_SCALE{ 1 << 16 };

struct RGBLevelInfo
{
    int low, size;
};
const RGBLevelInfo RGB_LVL_PC{ 0, 255 };
const RGBLevelInfo RGB_LVL_TV{ 16, 219 };

struct YUVLevelInfo
{
    int y_low, y_size;
    int u_mid, u_size;
};
const YUVLevelInfo YUV_LVL_PC{ 0, 255, 128, 255 };
const YUVLevelInfo YUV_LVL_TV{ 16, 219, 128, 224 };

namespace
{
    [[nodiscard]] int ScaleRange(const int value, const int output_size, const int input_size)
    {
        const int scaled{ value * output_size };
        if (scaled >= 0)
        {
            return (scaled + input_size / 2) / input_size;
        }
        return -((-scaled + input_size / 2) / input_size);
    }

    [[nodiscard]] int RoundFixed12(const std::int64_t value)
    {
        constexpr std::int64_t rounding{ 1LL << 11 };
        if (value >= 0)
        {
            return static_cast<int>((value + rounding) >> 12);
        }
        return -static_cast<int>((-value + rounding) >> 12);
    }
}

#define FLOAT_TO_FIXED(f, SCALE) static_cast<int>((f) * (SCALE) + 0.5)

#define DEFINE_RGB2YUV_FUNC(func, RGB_LEVEL, YUV_LEVEL, Kr, Kg, Kb, YUV_POS)                         \
    DWORD func(int r8, int g8, int b8)                                                               \
    {                                                                                                \
        r8 -= RGB_LEVEL.low;                                                                         \
        g8 -= RGB_LEVEL.low;                                                                         \
        b8 -= RGB_LEVEL.low;                                                                         \
        const int INT_Kr{ static_cast<int>(Kr * FRACTION_SCALE + 0.5) };                             \
        const int INT_Kg{ static_cast<int>(Kg * FRACTION_SCALE + 0.5) };                             \
        const int INT_Kb{ static_cast<int>(Kb * FRACTION_SCALE + 0.5) };                             \
        const int Y_CU{ static_cast<int>(0.5 / (1 - Kb) * 4096 + 0.5) };                             \
        const int Y_CV{ static_cast<int>(0.5 / (1 - Kr) * 4096 + 0.5) };                             \
        const int Y_SCALE{ static_cast<int>(1.0 * YUV_LEVEL.y_size / RGB_LEVEL.size * 4096 + 0.5) }; \
        const int U_SCALE{ static_cast<int>(1.0 * YUV_LEVEL.u_size / RGB_LEVEL.size * 4096 + 0.5) }; \
                                                                                                     \
        int y{ INT_Kr * r8 + INT_Kg * g8 + INT_Kb * b8 };                                            \
        int u{ RoundFixed12(((static_cast<std::int64_t>(b8) << FRACTION_BITS) - y) * Y_CU) };        \
        int v{ RoundFixed12(((static_cast<std::int64_t>(r8) << FRACTION_BITS) - y) * Y_CV) };        \
        y = Y_SCALE == 4096 ? y : RoundFixed12(static_cast<std::int64_t>(y) * Y_SCALE);              \
        u = U_SCALE == 4096 ? u : RoundFixed12(static_cast<std::int64_t>(u) * U_SCALE);              \
        v = U_SCALE == 4096 ? v : RoundFixed12(static_cast<std::int64_t>(v) * U_SCALE);              \
        y = (y + (YUV_LEVEL.y_low * FRACTION_SCALE + FRACTION_SCALE / 2)) >> FRACTION_BITS;          \
        u = (u + (YUV_LEVEL.u_mid * FRACTION_SCALE + FRACTION_SCALE / 2)) >> FRACTION_BITS;          \
        v = (v + (YUV_LEVEL.u_mid * FRACTION_SCALE + FRACTION_SCALE / 2)) >> FRACTION_BITS;          \
        y = clip(y, 255);                                                                            \
        u = clip(u, 255);                                                                            \
        v = clip(v, 255);                                                                            \
        return (y << YUV_POS.y) | (u << YUV_POS.u) | (v << YUV_POS.v);                               \
    }

#define DEFINE_YUV2RGB_FUNC(func, RGB_LEVEL, YUV_LEVEL, Kr, Kg, Kb)                                                     \
    DWORD func(int y8, int u8, int v8)                                                                                  \
    {                                                                                                                   \
        const int Y_SCALE{ static_cast<int>(1.0 * RGB_LEVEL.size / YUV_LEVEL.y_size * FRACTION_SCALE + 0.5) };          \
        const int U_SCALE{ static_cast<int>(1.0 * RGB_LEVEL.size / YUV_LEVEL.u_size * (FRACTION_SCALE / 4096) + 0.5) }; \
        y8 = (y8 - YUV_LEVEL.y_low) * Y_SCALE;                                                                          \
        u8 = (u8 - YUV_LEVEL.u_mid) * U_SCALE;                                                                          \
        v8 = (v8 - YUV_LEVEL.u_mid) * U_SCALE;                                                                          \
        const int INT_RV{ static_cast<int>(2 * (1 - Kr) * 4096 + 0.5) };                                                \
        const int INT_GU{ static_cast<int>(-2 * (1 - Kb) * Kb / Kg * 4096 + 0.5) };                                     \
        const int INT_GV{ static_cast<int>(-2 * (1 - Kr) * Kr / Kg * 4096 + 0.5) };                                     \
        const int INT_BU{ static_cast<int>(2 * (1 - Kb) * 4096 + 0.5) };                                                \
                                                                                                                        \
        int r{ (y8 + 0 + INT_RV * v8 + FRACTION_SCALE / 2) >> FRACTION_BITS };                                          \
        int g{ (y8 + INT_GU * u8 + INT_GV * v8 + FRACTION_SCALE / 2) >> FRACTION_BITS };                                \
        int b{ (y8 + INT_BU * u8 + 0 + FRACTION_SCALE / 2) >> FRACTION_BITS };                                          \
        r = clip(r, RGB_LEVEL.size);                                                                                    \
        g = clip(g, RGB_LEVEL.size);                                                                                    \
        b = clip(b, RGB_LEVEL.size);                                                                                    \
        r += RGB_LEVEL.low;                                                                                             \
        g += RGB_LEVEL.low;                                                                                             \
        b += RGB_LEVEL.low;                                                                                             \
        return (r << 16) | (g << 8) | b;                                                                                \
    }

#define DEFINE_PREMUL_ARGB2AYUV_FUNC(func, RGB_LEVEL, YUV_LEVEL, Kr, Kg, Kb, YUV_POS)                \
    DWORD func(const int a8, int r8, int g8, int b8)                                                       \
    {                                                                                                \
        r8 -= RGB_LEVEL.low;                                                                         \
        g8 -= RGB_LEVEL.low;                                                                         \
        b8 -= RGB_LEVEL.low;                                                                         \
        const int INT_Kr{ static_cast<int>(Kr * FRACTION_SCALE + 0.5) };                             \
        const int INT_Kg{ static_cast<int>(Kg * FRACTION_SCALE + 0.5) };                             \
        const int INT_Kb{ static_cast<int>(Kb * FRACTION_SCALE + 0.5) };                             \
        const int Y_CU{ static_cast<int>(0.5 / (1 - Kb) * 4096 + 0.5) };                             \
        const int Y_CV{ static_cast<int>(0.5 / (1 - Kr) * 4096 + 0.5) };                             \
        const int Y_SCALE{ static_cast<int>(1.0 * YUV_LEVEL.y_size / RGB_LEVEL.size * 4096 + 0.5) }; \
        const int U_SCALE{ static_cast<int>(1.0 * YUV_LEVEL.u_size / RGB_LEVEL.size * 4096 + 0.5) }; \
                                                                                                     \
        const int a{ (256 - a8) << (FRACTION_BITS - 8) };                                                  \
        int y{ INT_Kr * r8 + INT_Kg * g8 + INT_Kb * b8 };                                            \
        int u{ RoundFixed12(((static_cast<std::int64_t>(b8) << FRACTION_BITS) - y) * Y_CU) };        \
        int v{ RoundFixed12(((static_cast<std::int64_t>(r8) << FRACTION_BITS) - y) * Y_CV) };        \
        y = Y_SCALE == 4096 ? y : RoundFixed12(static_cast<std::int64_t>(y) * Y_SCALE);              \
        u = U_SCALE == 4096 ? u : RoundFixed12(static_cast<std::int64_t>(u) * U_SCALE);              \
        v = U_SCALE == 4096 ? v : RoundFixed12(static_cast<std::int64_t>(v) * U_SCALE);              \
        y = (y + YUV_LEVEL.y_low * a + FRACTION_SCALE / 2) >> FRACTION_BITS;                         \
        u = (u + YUV_LEVEL.u_mid * a + FRACTION_SCALE / 2) >> FRACTION_BITS;                         \
        v = (v + YUV_LEVEL.u_mid * a + FRACTION_SCALE / 2) >> FRACTION_BITS;                         \
        y = clip(y, 255);                                                                            \
        u = clip(u, 255);                                                                            \
        v = clip(v, 255);                                                                            \
        return (y << YUV_POS.y) | (u << YUV_POS.u) | (v << YUV_POS.v);                               \
    }

#define DEFINE_RGB2Y_FUNC(func, RGB_LEVEL, YUV_LEVEL, Kr, Kg, Kb)                                    \
    DWORD func(int r8, int g8, int b8)                                                               \
    {                                                                                                \
        const int INT_Kr{ static_cast<int>(Kr * FRACTION_SCALE + 0.5) };                             \
        const int INT_Kg{ static_cast<int>(Kg * FRACTION_SCALE + 0.5) };                             \
        const int INT_Kb{ static_cast<int>(Kb * FRACTION_SCALE + 0.5) };                             \
        const int Y_SCALE{ static_cast<int>(1.0 * YUV_LEVEL.y_size / RGB_LEVEL.size * 4096 + 0.5) }; \
                                                                                                     \
        int y{ INT_Kr * r8 + INT_Kg * g8 + INT_Kb * b8 - RGB_LEVEL.low };                            \
        y = Y_SCALE == 4096 ? y : RoundFixed12(static_cast<std::int64_t>(y) * Y_SCALE);              \
        y = (y + (YUV_LEVEL.y_low * FRACTION_SCALE + FRACTION_SCALE / 2)) >> FRACTION_BITS;          \
        y = clip(y, 255);                                                                            \
        return y;                                                                                    \
    }

[[nodiscard]] DWORD RGB_PC_TO_YUV_TV_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_YUV_PC_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_YUV_TV_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_YUV_PC_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_YUV_TV_2020(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_YUV_PC_2020(int r8, int g8, int b8);

[[nodiscard]] DWORD RGB_TV_TO_YUV_TV_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_YUV_PC_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_YUV_TV_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_YUV_PC_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_YUV_TV_2020(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_YUV_PC_2020(int r8, int g8, int b8);

[[nodiscard]] DWORD RGB_PC_TO_UYV_TV_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_UYV_PC_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_UYV_TV_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_UYV_PC_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_UYV_TV_2020(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_UYV_PC_2020(int r8, int g8, int b8);

[[nodiscard]] DWORD RGB_TV_TO_UYV_TV_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_UYV_PC_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_UYV_TV_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_UYV_PC_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_UYV_TV_2020(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_UYV_PC_2020(int r8, int g8, int b8);

[[nodiscard]] DWORD PREMUL_ARGB_PC_TO_AYUV_TV_601(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_PC_TO_AYUV_PC_601(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_PC_TO_AYUV_TV_709(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_PC_TO_AYUV_PC_709(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_PC_TO_AYUV_TV_2020(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_PC_TO_AYUV_PC_2020(int a8, int r8, int g8, int b8);

[[nodiscard]] DWORD PREMUL_ARGB_TV_TO_AYUV_TV_601(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_TV_TO_AYUV_PC_601(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_TV_TO_AYUV_TV_709(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_TV_TO_AYUV_PC_709(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_TV_TO_AYUV_TV_2020(int a8, int r8, int g8, int b8);
[[nodiscard]] DWORD PREMUL_ARGB_TV_TO_AYUV_PC_2020(int a8, int r8, int g8, int b8);

[[nodiscard]] DWORD RGB_PC_TO_Y_TV_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_Y_PC_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_Y_TV_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_Y_PC_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_Y_TV_2020(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_PC_TO_Y_PC_2020(int r8, int g8, int b8);

[[nodiscard]] DWORD RGB_TV_TO_Y_TV_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_Y_PC_601(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_Y_TV_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_Y_PC_709(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_Y_TV_2020(int r8, int g8, int b8);
[[nodiscard]] DWORD RGB_TV_TO_Y_PC_2020(int r8, int g8, int b8);

[[nodiscard]] DWORD YUV_TV_TO_RGB_PC_601(int y, int u, int v);
[[nodiscard]] DWORD YUV_PC_TO_RGB_PC_601(int y, int u, int v);
[[nodiscard]] DWORD YUV_TV_TO_RGB_PC_709(int y, int u, int v);
[[nodiscard]] DWORD YUV_PC_TO_RGB_PC_709(int y, int u, int v);
[[nodiscard]] DWORD YUV_TV_TO_RGB_PC_2020(int y, int u, int v);
[[nodiscard]] DWORD YUV_PC_TO_RGB_PC_2020(int y, int u, int v);

[[nodiscard]] DWORD YUV_TV_TO_RGB_TV_601(int y, int u, int v);
[[nodiscard]] DWORD YUV_PC_TO_RGB_TV_601(int y, int u, int v);
[[nodiscard]] DWORD YUV_TV_TO_RGB_TV_709(int y, int u, int v);
[[nodiscard]] DWORD YUV_PC_TO_RGB_TV_709(int y, int u, int v);
[[nodiscard]] DWORD YUV_TV_TO_RGB_TV_2020(int y, int u, int v);
[[nodiscard]] DWORD YUV_PC_TO_RGB_TV_2020(int y, int u, int v);

using YuvMatrixType = ColorConvTable::YuvMatrixType;
using YuvRangeType = ColorConvTable::YuvRangeType;

class ConvFunc
{
public:
    ConvFunc(const YuvMatrixType yuv_type, const YuvRangeType range);
    [[nodiscard]] bool InitConvFunc(const YuvMatrixType yuv_type, const YuvRangeType range);

    using R8G8B8ToYuvFunc = DWORD (*)(int r8, int g8, int b8);
    using PreMulArgbToAyuvFunc = DWORD (*)(int a8, int r8, int g8, int b8);
    using R8G8B8ToY = R8G8B8ToYuvFunc;
    using Y8U8V8ToRGBFunc = R8G8B8ToYuvFunc;

    R8G8B8ToYuvFunc r8g8b8_to_yuv_func;
    R8G8B8ToYuvFunc r8g8b8_to_uyv_func;
    PreMulArgbToAyuvFunc pre_mul_argb_to_ayuv_func;
    R8G8B8ToY r8g8b8_to_y_func;
    Y8U8V8ToRGBFunc y8u8v8_to_rgb_func;

    YuvMatrixType _yuv_type;
    YuvRangeType _range_type;

    ConvMatrix _conv_matrix; // for YUV to YUV or other complicated conversions
};

ConvFunc s_default_conv_set(ColorConvTable::BT601, ColorConvTable::RANGE_TV);

[[nodiscard]] bool ConvFunc::InitConvFunc(const YuvMatrixType yuv_type, const YuvRangeType range)

{
    const bool result{ true };

    if ((yuv_type == ColorConvTable::BT601) && (range == ColorConvTable::RANGE_TV))
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_TV_601;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_TV_601;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_TV_601;
        r8g8b8_to_y_func = RGB_PC_TO_Y_TV_601;
        y8u8v8_to_rgb_func = YUV_TV_TO_RGB_PC_601;

        _yuv_type = yuv_type;
        _range_type = range;
    }
    else if ((yuv_type == ColorConvTable::BT709) && (range == ColorConvTable::RANGE_TV))
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_TV_709;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_TV_709;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_TV_709;
        r8g8b8_to_y_func = RGB_PC_TO_Y_TV_709;
        y8u8v8_to_rgb_func = YUV_TV_TO_RGB_PC_709;

        _yuv_type = yuv_type;
        _range_type = range;
    }
    else if ((yuv_type == ColorConvTable::BT2020) && (range == ColorConvTable::RANGE_TV))
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_TV_2020;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_TV_2020;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_TV_2020;
        r8g8b8_to_y_func = RGB_PC_TO_Y_TV_2020;
        y8u8v8_to_rgb_func = YUV_TV_TO_RGB_PC_2020;

        _yuv_type = yuv_type;
        _range_type = range;
    }
    else if ((yuv_type == ColorConvTable::BT601) && (range == ColorConvTable::RANGE_PC))
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_PC_601;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_PC_601;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_PC_601;
        r8g8b8_to_y_func = RGB_PC_TO_Y_PC_601;
        y8u8v8_to_rgb_func = YUV_PC_TO_RGB_PC_601;

        _yuv_type = yuv_type;
        _range_type = range;
    }
    else if ((yuv_type == ColorConvTable::BT709) && (range == ColorConvTable::RANGE_PC))
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_PC_709;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_PC_709;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_PC_709;
        r8g8b8_to_y_func = RGB_PC_TO_Y_PC_709;
        y8u8v8_to_rgb_func = YUV_PC_TO_RGB_PC_709;

        _yuv_type = yuv_type;
        _range_type = range;
    }
    else if ((yuv_type == ColorConvTable::BT2020) && (range == ColorConvTable::RANGE_PC))
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_PC_2020;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_PC_2020;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_PC_2020;
        r8g8b8_to_y_func = RGB_PC_TO_Y_PC_2020;
        y8u8v8_to_rgb_func = YUV_PC_TO_RGB_PC_2020;

        _yuv_type = yuv_type;
        _range_type = range;
    }
    else
    {
        r8g8b8_to_yuv_func = RGB_PC_TO_YUV_TV_601;
        r8g8b8_to_uyv_func = RGB_PC_TO_UYV_TV_601;
        pre_mul_argb_to_ayuv_func = PREMUL_ARGB_PC_TO_AYUV_TV_601;
        r8g8b8_to_y_func = RGB_PC_TO_Y_TV_601;
        y8u8v8_to_rgb_func = YUV_TV_TO_RGB_PC_601;

        _yuv_type = ColorConvTable::BT601;
        _range_type = ColorConvTable::RANGE_TV;
    }

    return result;
}

ConvFunc::ConvFunc(const YuvMatrixType yuv_type, const YuvRangeType range)
{
    static_cast<void>(_conv_matrix.Init());

    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709);

    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020);

    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601);

    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020);

    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_601);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_601);

    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_TV, ConvMatrix::COLOR_YUV_709);
    _conv_matrix.InitMatrix(
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_2020,
        ConvMatrix::LEVEL_PC, ConvMatrix::COLOR_YUV_709);

    static_cast<void>(InitConvFunc(yuv_type, range));
}

//
// ColorConvTable
//
[[nodiscard]] ColorConvTable::YuvMatrixType ColorConvTable::GetDefaultYUVType()

{
    return s_default_conv_set._yuv_type;
}

[[nodiscard]] ColorConvTable::YuvRangeType ColorConvTable::GetDefaultRangeType()

{
    return s_default_conv_set._range_type;
}

void ColorConvTable::SetDefaultConvType(const YuvMatrixType yuv_type, const YuvRangeType range)

{
    if ((s_default_conv_set._yuv_type != yuv_type) || (s_default_conv_set._range_type != range))
    {
        static_cast<void>(s_default_conv_set.InitConvFunc(yuv_type, range));
    }
}

[[nodiscard]] DWORD ColorConvTable::Argb2Auyv(const DWORD argb)
{
    const int r{ (argb & 0x00ff0000) >> 16 };
    const int g{ (argb & 0x0000ff00) >> 8 };
    const int b{ (argb & 0x000000ff) };
    return (argb & 0xff000000) | s_default_conv_set.r8g8b8_to_uyv_func(r, g, b);
}

[[nodiscard]] DWORD ColorConvTable::Argb2Ayuv(const DWORD argb)
{
    const int r{ (argb & 0x00ff0000) >> 16 };
    const int g{ (argb & 0x0000ff00) >> 8 };
    const int b{ (argb & 0x000000ff) };
    return (argb & 0xff000000) | s_default_conv_set.r8g8b8_to_yuv_func(r, g, b);
}

[[nodiscard]] DWORD ColorConvTable::Argb2Ayuv_TV_BT601(const DWORD argb)
{
    const int r{ (argb & 0x00ff0000) >> 16 };
    const int g{ (argb & 0x0000ff00) >> 8 };
    const int b{ (argb & 0x000000ff) };
    return (argb & 0xff000000) | RGB_PC_TO_YUV_TV_601(r, g, b);
}

[[nodiscard]] DWORD ColorConvTable::Ayuv2Auyv(const DWORD ayuv)

{
    const int y{ static_cast<int>((ayuv & 0x00ff0000) >> 8) };
    const int u{ static_cast<int>((ayuv & 0x0000ff00) << 8) };
    return (ayuv & 0xff0000ff) | u | y;
}

[[nodiscard]] DWORD ColorConvTable::PreMulArgb2Ayuv(const int a8, const int r8, const int g8, const int b8)
{
    return s_default_conv_set.pre_mul_argb_to_ayuv_func(a8, r8, g8, b8);
}

[[nodiscard]] DWORD ColorConvTable::Rgb2Y(const int r8, const int g8, const int b8)
{
    return s_default_conv_set.r8g8b8_to_y_func(r8, g8, b8);
}

[[nodiscard]] DWORD ColorConvTable::Ayuv2Argb_TV_BT601(const DWORD ayuv)
{
    const int y{ (ayuv & 0x00ff0000) >> 16 };
    const int u{ (ayuv & 0x0000ff00) >> 8 };
    const int v{ (ayuv & 0x000000ff) };
    return (ayuv & 0xff000000) | YUV_TV_TO_RGB_PC_601(y, u, v);
}

[[nodiscard]] DWORD ColorConvTable::Ayuv2Argb_TV_BT709(const DWORD ayuv)
{
    const int y{ (ayuv & 0x00ff0000) >> 16 };
    const int u{ (ayuv & 0x0000ff00) >> 8 };
    const int v{ (ayuv & 0x000000ff) };
    return (ayuv & 0xff000000) | YUV_TV_TO_RGB_PC_709(y, u, v);
}

[[nodiscard]] DWORD ColorConvTable::Ayuv2Argb_TV_BT2020(const DWORD ayuv)
{
    const int y{ (ayuv & 0x00ff0000) >> 16 };
    const int u{ (ayuv & 0x0000ff00) >> 8 };
    const int v{ (ayuv & 0x000000ff) };
    return (ayuv & 0xff000000) | YUV_TV_TO_RGB_PC_2020(y, u, v);
}

[[nodiscard]] DWORD ColorConvTable::Ayuv2Argb(const DWORD ayuv)
{
    const int y{ (ayuv & 0x00ff0000) >> 16 };
    const int u{ (ayuv & 0x0000ff00) >> 8 };
    const int v{ (ayuv & 0x000000ff) };
    return (ayuv & 0xff000000) | s_default_conv_set.y8u8v8_to_rgb_func(y, u, v);
}

DWORD ColorConvTable::A8Y8U8V8_To_ARGB_TV_BT601(const int a8, const int y8, const int u8, const int v8)
{
    return (a8 << 24) | YUV_TV_TO_RGB_PC_601(y8, u8, v8);
}

DWORD ColorConvTable::A8Y8U8V8_To_ARGB_PC_BT601(const int a8, const int y8, const int u8, const int v8)
{
    return (a8 << 24) | YUV_PC_TO_RGB_PC_601(y8, u8, v8);
}

DWORD ColorConvTable::A8Y8U8V8_To_ARGB_TV_BT709(const int a8, const int y8, const int u8, const int v8)
{
    return (a8 << 24) | YUV_TV_TO_RGB_PC_709(y8, u8, v8);
}

DWORD ColorConvTable::A8Y8U8V8_To_ARGB_PC_BT709(const int a8, const int y8, const int u8, const int v8)
{
    return (a8 << 24) | YUV_PC_TO_RGB_PC_709(y8, u8, v8);
}

DWORD ColorConvTable::A8Y8U8V8_To_ARGB_TV_BT2020(const int a8, const int y8, const int u8, const int v8)
{
    return (a8 << 24) | YUV_TV_TO_RGB_PC_2020(y8, u8, v8);
}

DWORD ColorConvTable::A8Y8U8V8_To_ARGB_PC_BT2020(const int a8, const int y8, const int u8, const int v8)
{
    return (a8 << 24) | YUV_PC_TO_RGB_PC_2020(y8, u8, v8);
}

DWORD ColorConvTable::A8Y8U8V8_PC_To_TV(const int a8, int y8, int u8, int v8)
{
    constexpr int YUV_MIN{ 16 };
    y8 = ScaleRange(y8, 219, 255) + YUV_MIN;
    u8 = ScaleRange(u8, 224, 255) + YUV_MIN;
    v8 = ScaleRange(v8, 224, 255) + YUV_MIN;
    return (a8 << 24) | (y8 << 16) | (u8 << 8) | v8;
}

DWORD ColorConvTable::A8Y8U8V8_TV_To_PC(const int a8, int y8, int u8, int v8)
{
    constexpr int YUV_MIN{ 16 };
    y8 = ScaleRange(y8 - YUV_MIN, 255, 219);
    u8 = ScaleRange(u8 - YUV_MIN, 255, 224);
    v8 = ScaleRange(v8 - YUV_MIN, 255, 224);
    return (a8 << 24) | (y8 << 16) | (u8 << 8) | v8;
}

[[nodiscard]] DWORD ColorConvTable::RGB_PC_TO_TV(const DWORD argb)
{
    constexpr int MIN{ 16 };
    int r{ static_cast<int>((argb & 0x00ff0000) >> 16) };
    int g{ static_cast<int>((argb & 0x0000ff00) >> 8) };
    int b{ static_cast<int>(argb & 0x000000ff) };
    r = ScaleRange(r, 219, 255) + MIN;
    g = ScaleRange(g, 219, 255) + MIN;
    b = ScaleRange(b, 219, 255) + MIN;
    return (argb & 0xff000000) | (static_cast<DWORD>(r) << 16) | (static_cast<DWORD>(g) << 8) | static_cast<DWORD>(b);
}

DWORD ColorConvTable::A8Y8U8V8_TO_AYUV(const int a8, const int y8, const int u8, const int v8,
                                       const YuvRangeType in_range, const YuvMatrixType in_type, const YuvRangeType out_range, const YuvMatrixType out_type)
{
    const std::array<int, 3U> level_map{
        ConvMatrix::LEVEL_TV,
        ConvMatrix::LEVEL_TV,
        ConvMatrix::LEVEL_PC
    };
    const std::array<int, 4U> type_map{
        ConvMatrix::COLOR_YUV_601,
        ConvMatrix::COLOR_YUV_601,
        ConvMatrix::COLOR_YUV_709,
        ConvMatrix::COLOR_YUV_2020

    };
    // level_map[ColorConvTable::RANGE_NONE] = ConvMatrix::LEVEL_TV;
    // level_map[ColorConvTable::RANGE_TV]   = ConvMatrix::LEVEL_TV;
    // level_map[ColorConvTable::RANGE_PC]   = ConvMatrix::LEVEL_PC;
    // type_map[ColorConvTable::NONE]        = ConvMatrix::COLOR_YUV_601;
    // type_map[ColorConvTable::BT601]       = ConvMatrix::COLOR_YUV_601;
    // type_map[ColorConvTable::BT709]       = ConvMatrix::COLOR_YUV_709;
    // type_map[ColorConvTable::BT2020]      = ConvMatrix::COLOR_YUV_2020;
    if (in_type == out_type)
    {
        if ((in_range == RANGE_PC) && (out_range == RANGE_TV))
        {
            return A8Y8U8V8_PC_To_TV(a8, y8, u8, v8);
        }
        else if ((in_range == RANGE_TV) && (out_range == RANGE_PC))
        {
            return A8Y8U8V8_TV_To_PC(a8, y8, u8, v8);
        }
        else
        {
            return (a8 << 24) | (y8 << 16) | (u8 << 8) | v8;
        }
    }
    return (a8 << 24) | s_default_conv_set._conv_matrix.Convert(y8, u8, v8,
                                                                level_map[in_range], type_map[in_type], level_map[out_range], type_map[out_type]);
}

DWORD ColorConvTable::A8Y8U8V8_TO_CUR_AYUV(const int a8, const int y8, const int u8, const int v8, const YuvRangeType in_range, const YuvMatrixType in_type)
{
    return A8Y8U8V8_TO_AYUV(a8, y8, u8, v8, in_range, in_type,
                            s_default_conv_set._range_type, s_default_conv_set._yuv_type);
}

DWORD ColorConvTable::A8Y8U8V8_TO_ARGB(const int a8, const int y8, const int u8, const int v8, const YuvRangeType in_range, const YuvMatrixType in_type, const bool output_tv_level)
{
    const std::array<std::array<std::array<ConvFunc::Y8U8V8ToRGBFunc, 2U>, 3U>, 2U> funcs{{
        {{ {{ YUV_TV_TO_RGB_TV_601, YUV_TV_TO_RGB_PC_601 }},
           {{ YUV_TV_TO_RGB_TV_709, YUV_TV_TO_RGB_PC_709 }},
           {{ YUV_TV_TO_RGB_TV_2020, YUV_TV_TO_RGB_PC_2020 }} }},
        {{ {{ YUV_PC_TO_RGB_TV_601, YUV_PC_TO_RGB_PC_601 }},
           {{ YUV_PC_TO_RGB_TV_709, YUV_PC_TO_RGB_PC_709 }},
           {{ YUV_PC_TO_RGB_TV_2020, YUV_PC_TO_RGB_PC_2020 }} }}
    }};
    return (a8 << 24) | funcs[in_range == RANGE_PC ? 1 : 0][in_type == BT709 ? 1 : (in_type == BT2020 ? 2 : 0)][output_tv_level ? 0 : 1](y8, u8, v8);
}

[[nodiscard]] DWORD ColorConvTable::VSFilterCompactCorretion(const DWORD argb, const bool output_tv_level)
{
    const int r{ (argb & 0x00ff0000) >> 16 };
    const int g{ (argb & 0x0000ff00) >> 8 };
    const int b{ (argb & 0x000000ff) };
    return (argb & 0xff000000) |
           s_default_conv_set._conv_matrix.VSFilterCompactCorretion(r, g, b,
                                                                    output_tv_level ? ConvMatrix::LEVEL_TV : ConvMatrix::LEVEL_PC);
}

struct YuvPos
{
    int y;
    int u;
    int v;
};
const YuvPos POS_YUV{ 16, 8, 0 };
const YuvPos POS_UYV{ 8, 16, 0 };


DEFINE_RGB2YUV_FUNC(RGB_PC_TO_YUV_TV_601, RGB_LVL_PC, YUV_LVL_TV, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_YUV_PC_601, RGB_LVL_PC, YUV_LVL_PC, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_YUV_TV_709, RGB_LVL_PC, YUV_LVL_TV, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_YUV_PC_709, RGB_LVL_PC, YUV_LVL_PC, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_YUV_TV_2020, RGB_LVL_PC, YUV_LVL_TV, 0.2627, 0.678, 0.0593, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_YUV_PC_2020, RGB_LVL_PC, YUV_LVL_PC, 0.2627, 0.678, 0.0593, POS_YUV)

DEFINE_RGB2YUV_FUNC(RGB_TV_TO_YUV_TV_601, RGB_LVL_TV, YUV_LVL_TV, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_YUV_PC_601, RGB_LVL_TV, YUV_LVL_PC, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_YUV_TV_709, RGB_LVL_TV, YUV_LVL_TV, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_YUV_PC_709, RGB_LVL_TV, YUV_LVL_PC, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_YUV_TV_2020, RGB_LVL_TV, YUV_LVL_TV, 0.2627, 0.678, 0.0593, POS_YUV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_YUV_PC_2020, RGB_LVL_TV, YUV_LVL_PC, 0.2627, 0.678, 0.0593, POS_YUV)

DEFINE_RGB2YUV_FUNC(RGB_PC_TO_UYV_TV_601, RGB_LVL_PC, YUV_LVL_TV, 0.299, 0.587, 0.114, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_UYV_PC_601, RGB_LVL_PC, YUV_LVL_PC, 0.299, 0.587, 0.114, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_UYV_TV_709, RGB_LVL_PC, YUV_LVL_TV, 0.2126, 0.7152, 0.0722, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_UYV_PC_709, RGB_LVL_PC, YUV_LVL_PC, 0.2126, 0.7152, 0.0722, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_UYV_TV_2020, RGB_LVL_PC, YUV_LVL_TV, 0.2627, 0.678, 0.0593, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_PC_TO_UYV_PC_2020, RGB_LVL_PC, YUV_LVL_PC, 0.2627, 0.678, 0.0593, POS_UYV)

DEFINE_RGB2YUV_FUNC(RGB_TV_TO_UYV_TV_601, RGB_LVL_TV, YUV_LVL_TV, 0.299, 0.587, 0.114, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_UYV_PC_601, RGB_LVL_TV, YUV_LVL_PC, 0.299, 0.587, 0.114, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_UYV_TV_709, RGB_LVL_TV, YUV_LVL_TV, 0.2126, 0.7152, 0.0722, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_UYV_PC_709, RGB_LVL_TV, YUV_LVL_PC, 0.2126, 0.7152, 0.0722, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_UYV_TV_2020, RGB_LVL_TV, YUV_LVL_TV, 0.2627, 0.678, 0.0593, POS_UYV)
DEFINE_RGB2YUV_FUNC(RGB_TV_TO_UYV_PC_2020, RGB_LVL_TV, YUV_LVL_PC, 0.2627, 0.678, 0.0593, POS_UYV)

DEFINE_YUV2RGB_FUNC(YUV_TV_TO_RGB_PC_601, RGB_LVL_PC, YUV_LVL_TV, 0.299, 0.587, 0.114)
DEFINE_YUV2RGB_FUNC(YUV_PC_TO_RGB_PC_601, RGB_LVL_PC, YUV_LVL_PC, 0.299, 0.587, 0.114)
DEFINE_YUV2RGB_FUNC(YUV_TV_TO_RGB_PC_709, RGB_LVL_PC, YUV_LVL_TV, 0.2126, 0.7152, 0.0722)
DEFINE_YUV2RGB_FUNC(YUV_PC_TO_RGB_PC_709, RGB_LVL_PC, YUV_LVL_PC, 0.2126, 0.7152, 0.0722)
DEFINE_YUV2RGB_FUNC(YUV_TV_TO_RGB_PC_2020, RGB_LVL_PC, YUV_LVL_TV, 0.2627, 0.678, 0.0593)
DEFINE_YUV2RGB_FUNC(YUV_PC_TO_RGB_PC_2020, RGB_LVL_PC, YUV_LVL_PC, 0.2627, 0.678, 0.0593)

DEFINE_YUV2RGB_FUNC(YUV_TV_TO_RGB_TV_601, RGB_LVL_TV, YUV_LVL_TV, 0.299, 0.587, 0.114)
DEFINE_YUV2RGB_FUNC(YUV_PC_TO_RGB_TV_601, RGB_LVL_TV, YUV_LVL_PC, 0.299, 0.587, 0.114)
DEFINE_YUV2RGB_FUNC(YUV_TV_TO_RGB_TV_709, RGB_LVL_TV, YUV_LVL_TV, 0.2126, 0.7152, 0.0722)
DEFINE_YUV2RGB_FUNC(YUV_PC_TO_RGB_TV_709, RGB_LVL_TV, YUV_LVL_PC, 0.2126, 0.7152, 0.0722)
DEFINE_YUV2RGB_FUNC(YUV_TV_TO_RGB_TV_2020, RGB_LVL_TV, YUV_LVL_TV, 0.2627, 0.678, 0.0593)
DEFINE_YUV2RGB_FUNC(YUV_PC_TO_RGB_TV_2020, RGB_LVL_TV, YUV_LVL_PC, 0.2627, 0.678, 0.0593)

DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_PC_TO_AYUV_TV_601, RGB_LVL_PC, YUV_LVL_TV, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_PC_TO_AYUV_PC_601, RGB_LVL_PC, YUV_LVL_PC, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_PC_TO_AYUV_TV_709, RGB_LVL_PC, YUV_LVL_TV, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_PC_TO_AYUV_PC_709, RGB_LVL_PC, YUV_LVL_PC, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_PC_TO_AYUV_TV_2020, RGB_LVL_PC, YUV_LVL_TV, 0.2627, 0.678, 0.0593, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_PC_TO_AYUV_PC_2020, RGB_LVL_PC, YUV_LVL_PC, 0.2627, 0.678, 0.0593, POS_YUV)

DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_TV_TO_AYUV_TV_601, RGB_LVL_TV, YUV_LVL_TV, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_TV_TO_AYUV_PC_601, RGB_LVL_TV, YUV_LVL_PC, 0.299, 0.587, 0.114, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_TV_TO_AYUV_TV_709, RGB_LVL_TV, YUV_LVL_TV, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_TV_TO_AYUV_PC_709, RGB_LVL_TV, YUV_LVL_PC, 0.2126, 0.7152, 0.0722, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_TV_TO_AYUV_TV_2020, RGB_LVL_TV, YUV_LVL_TV, 0.2627, 0.678, 0.0593, POS_YUV)
DEFINE_PREMUL_ARGB2AYUV_FUNC(PREMUL_ARGB_TV_TO_AYUV_PC_2020, RGB_LVL_TV, YUV_LVL_PC, 0.2627, 0.678, 0.0593, POS_YUV)

DEFINE_RGB2Y_FUNC(RGB_PC_TO_Y_TV_601, RGB_LVL_PC, YUV_LVL_TV, 0.299, 0.587, 0.114)
DEFINE_RGB2Y_FUNC(RGB_PC_TO_Y_PC_601, RGB_LVL_PC, YUV_LVL_PC, 0.299, 0.587, 0.114)
DEFINE_RGB2Y_FUNC(RGB_PC_TO_Y_TV_709, RGB_LVL_PC, YUV_LVL_TV, 0.2126, 0.7152, 0.0722)
DEFINE_RGB2Y_FUNC(RGB_PC_TO_Y_PC_709, RGB_LVL_PC, YUV_LVL_PC, 0.2126, 0.7152, 0.0722)
DEFINE_RGB2Y_FUNC(RGB_PC_TO_Y_TV_2020, RGB_LVL_PC, YUV_LVL_TV, 0.2627, 0.678, 0.0593)
DEFINE_RGB2Y_FUNC(RGB_PC_TO_Y_PC_2020, RGB_LVL_PC, YUV_LVL_PC, 0.2627, 0.678, 0.0593)

DEFINE_RGB2Y_FUNC(RGB_TV_TO_Y_TV_601, RGB_LVL_TV, YUV_LVL_TV, 0.299, 0.587, 0.114)
DEFINE_RGB2Y_FUNC(RGB_TV_TO_Y_PC_601, RGB_LVL_TV, YUV_LVL_PC, 0.299, 0.587, 0.114)
DEFINE_RGB2Y_FUNC(RGB_TV_TO_Y_TV_709, RGB_LVL_TV, YUV_LVL_TV, 0.2126, 0.7152, 0.0722)
DEFINE_RGB2Y_FUNC(RGB_TV_TO_Y_PC_709, RGB_LVL_TV, YUV_LVL_PC, 0.2126, 0.7152, 0.0722)
DEFINE_RGB2Y_FUNC(RGB_TV_TO_Y_TV_2020, RGB_LVL_TV, YUV_LVL_TV, 0.2627, 0.678, 0.0593)
DEFINE_RGB2Y_FUNC(RGB_TV_TO_Y_PC_2020, RGB_LVL_TV, YUV_LVL_PC, 0.2627, 0.678, 0.0593)
