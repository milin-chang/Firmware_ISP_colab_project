
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <math.h>

// =====================================================
// STB Library Implementation
// 這兩個 IMPLEMENTATION 只能在一個 .c 檔案中定義
// =====================================================

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"


// =====================================================
// 1. Configuration
// =====================================================

// 輸入圖片：相對於程式執行時的工作目錄
#define INPUT_PNG_PATH "images/27340.png"

// 輸出圖片
#define OUTPUT_SHADED_PATH    "output/lsc_shaded.png"
#define OUTPUT_CORRECTED_PATH "output/lsc_corrected.png"
#define OUTPUT_GAIN_PATH      "output/lsc_gain_map.png"

// 人工暗角強度
// 0.0 = 沒有暗角
// 0.4 = 四個角落保留 60% 亮度
#define VIGNETTING_STRENGTH 0.40f

// 模擬 Flat Field 的目標亮度（Linear RGB）
#define FLAT_FIELD_TARGET 0.50f


// =====================================================
// 2. Utility Functions
// =====================================================

// 限制數值範圍到 0.0 ~ 1.0
static float clamp01(float value)
{
    if (value < 0.0f)
        return 0.0f;

    if (value > 1.0f)
        return 1.0f;

    return value;
}


// sRGB -> Linear RGB
static float srgb_to_linear(float value)
{
    if (value <= 0.04045f)
        return value / 12.92f;

    return powf(
        (value + 0.055f) / 1.055f,
        2.4f
    );
}


// Linear RGB -> sRGB
static float linear_to_srgb(float value)
{
    value = clamp01(value);

    if (value <= 0.0031308f)
        return value * 12.92f;

    return 1.055f * powf(value, 1.0f / 2.4f) - 0.055f;
}


// Linear RGB -> 8-bit pixel
static unsigned char linear_to_uint8(float value)
{
    float srgb = linear_to_srgb(value);

    int result = (int)(srgb * 255.0f + 0.5f);

    if (result < 0)
        result = 0;

    if (result > 255)
        result = 255;

    return (unsigned char)result;
}


// =====================================================
// 3. Generate Artificial Vignetting
// =====================================================

// 根據像素座標計算亮度保留比例
static float get_attenuation(
    int x,
    int y,
    int width,
    int height)
{
    float center_x = (width - 1) / 2.0f;
    float center_y = (height - 1) / 2.0f;

    float dx = x - center_x;
    float dy = y - center_y;

    float max_radius_sq =
        center_x * center_x +
        center_y * center_y;

    if (max_radius_sq <= 0.0f)
        return 1.0f;

    float radius_sq =
        (dx * dx + dy * dy) / max_radius_sq;

    if (radius_sq > 1.0f)
        radius_sq = 1.0f;

    float attenuation =
        1.0f - VIGNETTING_STRENGTH * radius_sq;

    return clamp01(attenuation);
}


// 將人工暗角加入原始 PNG
// 輸入：8-bit sRGB
// 中間：Linear RGB
// 輸出：暗角後的 Linear RGB 與 PNG
static void simulate_lens_shading(
    const unsigned char *input,
    float *shaded_linear,
    unsigned char *shaded_png,
    int width,
    int height)
{
    size_t pixel_count =
        (size_t)width * (size_t)height;

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            size_t pixel_index =
                (size_t)y * (size_t)width + (size_t)x;

            float attenuation =
                get_attenuation(x, y, width, height);

            for (int c = 0; c < 3; c++)
            {
                size_t index = pixel_index * 3 + (size_t)c;

                float srgb =
                    input[index] / 255.0f;

                float linear =
                    srgb_to_linear(srgb);

                float shaded =
                    linear * attenuation;

                shaded_linear[index] = shaded;

                shaded_png[index] =
                    linear_to_uint8(shaded);
            }
        }
    }

    (void)pixel_count;
}


// =====================================================
// 4. Simulate Flat Field Calibration
// =====================================================

// 模擬均勻光源拍攝
// 假設每個位置原本都接收到相同的亮度
// 但受到相同的鏡頭暗角影響
static void simulate_flat_field_capture(
    float *flat_field,
    int width,
    int height)
{
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            size_t index =
                (size_t)y * (size_t)width + (size_t)x;

            float attenuation =
                get_attenuation(x, y, width, height);

            flat_field[index] =
                FLAT_FIELD_TARGET * attenuation;
        }
    }
}


// 根據 Flat Field 計算 Gain Map
static void calculate_gain_map(
    const float *flat_field,
    float *gain_map,
    size_t pixel_count)
{
    for (size_t i = 0; i < pixel_count; i++)
    {
        if (flat_field[i] > 0.000001f)
        {
            gain_map[i] =
                FLAT_FIELD_TARGET / flat_field[i];
        }
        else
        {
            gain_map[i] = 1.0f;
        }
    }
}


// =====================================================
// 5. Apply Lens Shading Correction
// =====================================================

// 將 Gain Map 套用到暗角影像
static void apply_lsc(
    const float *shaded_linear,
    const float *gain_map,
    unsigned char *corrected_png,
    size_t pixel_count)
{
    for (size_t i = 0; i < pixel_count; i++)
    {
        float gain = gain_map[i];

        for (int c = 0; c < 3; c++)
        {
            size_t index = i * 3 + (size_t)c;

            float corrected =
                shaded_linear[index] * gain;

            // 限制線性亮度不能超過 1.0
            corrected = clamp01(corrected);

            corrected_png[index] =
                linear_to_uint8(corrected);
        }
    }
}


// =====================================================
// 6. Generate Gain Map Preview
// =====================================================

// 將 Gain Map 轉成灰階 PNG，方便視覺觀察
static void generate_gain_preview(
    const float *gain_map,
    unsigned char *preview,
    size_t pixel_count)
{
    float max_gain =
        1.0f / (1.0f - VIGNETTING_STRENGTH);

    for (size_t i = 0; i < pixel_count; i++)
    {
        float normalized = 0.0f;

        if (max_gain > 1.0f)
        {
            normalized =
                (gain_map[i] - 1.0f) /
                (max_gain - 1.0f);
        }

        normalized = clamp01(normalized);

        preview[i] =
            (unsigned char)(normalized * 255.0f + 0.5f);
    }
}


// =====================================================
// 7. Main
// =====================================================

int main(void)
{
    int width = 0;
    int height = 0;
    int source_channels = 0;

    unsigned char *input_rgb = NULL;

    float *shaded_linear = NULL;
    float *flat_field = NULL;
    float *gain_map = NULL;

    unsigned char *shaded_png = NULL;
    unsigned char *corrected_png = NULL;
    unsigned char *gain_preview = NULL;

    int exit_code = 1;

    // ---------------------------------------------
    // Step 1. Load PNG
    // ---------------------------------------------

    if (stbi_is_16_bit(INPUT_PNG_PATH))
    {
        printf("Error: 16-bit PNG is not supported in this version.\n");
        return 1;
    }

    input_rgb = stbi_load(
        INPUT_PNG_PATH,
        &width,
        &height,
        &source_channels,
        STBI_rgb
    );

    if (input_rgb == NULL)
    {
        printf("Failed to load PNG: %s\n", INPUT_PNG_PATH);
        printf("Reason: %s\n", stbi_failure_reason());
        return 1;
    }

    printf("========== LSC Simulation ==========\n");

    printf("Input: %s\n", INPUT_PNG_PATH);
    printf("Resolution: %d x %d\n", width, height);
    printf("Original Channels: %d\n", source_channels);
    printf("Processing Channels: 3 (RGB)\n");

    // ---------------------------------------------
    // Step 2. Check memory size
    // ---------------------------------------------

    if (width <= 0 || height <= 0 || width > INT_MAX / 3)
    {
        printf("Invalid image dimensions.\n");
        goto cleanup;
    }

    size_t pixel_count =
        (size_t)width * (size_t)height;

    if (pixel_count > SIZE_MAX / (3 * sizeof(float)))
    {
        printf("Image is too large.\n");
        goto cleanup;
    }

    size_t rgb_bytes = pixel_count * 3;

    // ---------------------------------------------
    // Step 3. Allocate memory
    // ---------------------------------------------

    shaded_linear =
        (float *)malloc(rgb_bytes * sizeof(float));

    flat_field =
        (float *)malloc(pixel_count * sizeof(float));

    gain_map =
        (float *)malloc(pixel_count * sizeof(float));

    shaded_png =
        (unsigned char *)malloc(rgb_bytes);

    corrected_png =
        (unsigned char *)malloc(rgb_bytes);

    gain_preview =
        (unsigned char *)malloc(pixel_count);

    if (
        shaded_linear == NULL ||
        flat_field == NULL ||
        gain_map == NULL ||
        shaded_png == NULL ||
        corrected_png == NULL ||
        gain_preview == NULL
    )
    {
        printf("Memory allocation failed.\n");
        goto cleanup;
    }

    // ---------------------------------------------
    // Step 4. Generate artificial lens shading
    // ---------------------------------------------

    printf("\n[1] Simulating lens shading...\n");

    simulate_lens_shading(
        input_rgb,
        shaded_linear,
        shaded_png,
        width,
        height
    );

    // ---------------------------------------------
    // Step 5. Simulate flat field calibration
    // ---------------------------------------------

    printf("[2] Simulating flat field capture...\n");

    simulate_flat_field_capture(
        flat_field,
        width,
        height
    );

    // ---------------------------------------------
    // Step 6. Calculate gain map
    // ---------------------------------------------

    printf("[3] Calculating gain map...\n");

    calculate_gain_map(
        flat_field,
        gain_map,
        pixel_count
    );

    // ---------------------------------------------
    // Step 7. Apply LSC
    // ---------------------------------------------

    printf("[4] Applying LSC...\n");

    apply_lsc(
        shaded_linear,
        gain_map,
        corrected_png,
        pixel_count
    );

    // ---------------------------------------------
    // Step 8. Generate gain map preview
    // ---------------------------------------------

    generate_gain_preview(
        gain_map,
        gain_preview,
        pixel_count
    );

    // ---------------------------------------------
    // Step 9. Save output images
    // ---------------------------------------------

    printf("\n[5] Saving output images...\n");

    if (!stbi_write_png(
        OUTPUT_SHADED_PATH,
        width,
        height,
        3,
        shaded_png,
        width * 3))
    {
        printf("Failed to save: %s\n", OUTPUT_SHADED_PATH);
        goto cleanup;
    }

    if (!stbi_write_png(
        OUTPUT_CORRECTED_PATH,
        width,
        height,
        3,
        corrected_png,
        width * 3))
    {
        printf("Failed to save: %s\n", OUTPUT_CORRECTED_PATH);
        goto cleanup;
    }

    if (!stbi_write_png(
        OUTPUT_GAIN_PATH,
        width,
        height,
        1,
        gain_preview,
        width))
    {
        printf("Failed to save: %s\n", OUTPUT_GAIN_PATH);
        goto cleanup;
    }

    printf("\n========== Finished ==========\n");
    printf("Shaded Image: %s\n", OUTPUT_SHADED_PATH);
    printf("Corrected Image: %s\n", OUTPUT_CORRECTED_PATH);
    printf("Gain Map: %s\n", OUTPUT_GAIN_PATH);

    exit_code = 0;

cleanup:

    stbi_image_free(input_rgb);

    free(shaded_linear);
    free(flat_field);
    free(gain_map);

    free(shaded_png);
    free(corrected_png);
    free(gain_preview);

    return exit_code;
}
