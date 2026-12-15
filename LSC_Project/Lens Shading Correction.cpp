
#include <stdio.h>

#define WIDTH  5
#define HEIGHT 5

// 模擬參數
#define FLAT_FIELD_LEVEL 200.0f
#define VIGNETTING_STRENGTH 0.40f
#define MAX_PIXEL_VALUE 255.0f

// 原始測試影像
float original_image[HEIGHT][WIDTH] =
{
    {100, 100, 100, 100, 100},
    {100, 100, 100, 100, 100},
    {100, 100, 100, 100, 100},
    {100, 100, 100, 100, 100},
    {100, 100, 100, 100, 100}
};


// 1. 建立模擬亮度衰減圖
void create_attenuation_map(
    float attenuation[HEIGHT][WIDTH])
{
    float center_x = (WIDTH - 1) / 2.0f;
    float center_y = (HEIGHT - 1) / 2.0f;

    float max_radius_sq =
        center_x * center_x +
        center_y * center_y;

    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            float dx = x - center_x;
            float dy = y - center_y;

            float radius_sq =
                (dx * dx + dy * dy) / max_radius_sq;

            attenuation[y][x] =
                1.0f - VIGNETTING_STRENGTH * radius_sq;
        }
    }
}


// 2. 模擬鏡頭造成的亮度衰減
void simulate_lens_shading(
    float original[HEIGHT][WIDTH],
    float attenuation[HEIGHT][WIDTH],
    float shaded[HEIGHT][WIDTH])
{
    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            shaded[y][x] =
                original[y][x] * attenuation[y][x];
        }
    }
}


// 3. 模擬拍攝均勻亮度的 Flat Field
void simulate_flat_field_capture(
    float attenuation[HEIGHT][WIDTH],
    float flat_field[HEIGHT][WIDTH])
{
    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            flat_field[y][x] =
                FLAT_FIELD_LEVEL * attenuation[y][x];
        }
    }
}


// 4. 根據 Flat Field 計算 Gain Map
void calculate_gain_map(
    float flat_field[HEIGHT][WIDTH],
    float gain_map[HEIGHT][WIDTH])
{
    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            if (flat_field[y][x] > 0.0f)
            {
                gain_map[y][x] =
                    FLAT_FIELD_LEVEL / flat_field[y][x];
            }
            else
            {
                gain_map[y][x] = 1.0f;
            }
        }
    }
}


// 5. 執行 Lens Shading Correction
void apply_lsc(
    float shaded[HEIGHT][WIDTH],
    float gain_map[HEIGHT][WIDTH],
    float corrected[HEIGHT][WIDTH])
{
    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            float value =
                shaded[y][x] * gain_map[y][x];

            // 限制像素範圍
            if (value < 0.0f)
            {
                value = 0.0f;
            }
            else if (value > MAX_PIXEL_VALUE)
            {
                value = MAX_PIXEL_VALUE;
            }

            corrected[y][x] = value;
        }
    }
}


// 印出影像矩陣
void print_image(
    const char *title,
    float image[HEIGHT][WIDTH])
{
    printf("\n%s\n", title);

    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            printf("%7.2f ", image[y][x]);
        }

        printf("\n");
    }
}


int main(void)
{
    float attenuation[HEIGHT][WIDTH];
    float shaded_image[HEIGHT][WIDTH];

    float flat_field[HEIGHT][WIDTH];
    float gain_map[HEIGHT][WIDTH];

    float corrected_image[HEIGHT][WIDTH];


    // Step 1：建立衰減圖
    create_attenuation_map(attenuation);

    // Step 2：人工製造暗角
    simulate_lens_shading(
        original_image,
        attenuation,
        shaded_image
    );

    // Step 3：模擬 Flat Field 拍攝
    simulate_flat_field_capture(
        attenuation,
        flat_field
    );

    // Step 4：產生 Gain Map
    calculate_gain_map(
        flat_field,
        gain_map
    );

    // Step 5：執行 LSC
    apply_lsc(
        shaded_image,
        gain_map,
        corrected_image
    );


    // 顯示結果
    print_image("Original Image:", original_image);

    print_image("Attenuation Map:", attenuation);

    print_image("Shaded Image:", shaded_image);

    print_image("Flat Field:", flat_field);

    print_image("Gain Map:", gain_map);

    print_image("Corrected Image:", corrected_image);

    return 0;
}
