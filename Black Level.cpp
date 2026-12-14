
#include <stdio.h>
#include <stdint.h>

#define WIDTH  4
#define HEIGHT 4

// RGGB 四個位置的 Black Level
#define BLACK_R  65
#define BLACK_GR 64
#define BLACK_GB 66
#define BLACK_B  63

// 模擬 4x4 Bayer RAW 影像
uint16_t raw_image[HEIGHT][WIDTH] =
{
    { 60,  70,  80,  90},
    {100, 110, 120, 130},
    {140, 150, 160, 170},
    {180, 190, 200, 210}
};

// Black Level Correction
uint16_t black_level_correction(
    uint16_t raw,
    uint16_t black_level)
{
    if (raw > black_level)
    {
        return raw - black_level;
    }
    else
    {
        return 0;
    }
}

// 處理整張 RGGB RAW 影像
void process_blc(
    uint16_t input[HEIGHT][WIDTH],
    uint16_t output[HEIGHT][WIDTH])
{
    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            uint16_t black_level;

            // 判斷 Bayer Pattern 的位置
            if (y % 2 == 0 && x % 2 == 0)
            {
                // R
                black_level = BLACK_R;
            }
            else if (y % 2 == 0 && x % 2 == 1)
            {
                // Gr
                black_level = BLACK_GR;
            }
            else if (y % 2 == 1 && x % 2 == 0)
            {
                // Gb
                black_level = BLACK_GB;
            }
            else
            {
                // B
                black_level = BLACK_B;
            }

            // 執行黑位校正
            output[y][x] =
                black_level_correction(
                    input[y][x],
                    black_level
                );
        }
    }
}

// 印出影像矩陣
void print_image(uint16_t image[HEIGHT][WIDTH])
{
    for (int y = 0; y < HEIGHT; y++)
    {
        for (int x = 0; x < WIDTH; x++)
        {
            printf("%4u ", image[y][x]);
        }

        printf("\n");
    }
}

int main(void)
{
    uint16_t corrected_image[HEIGHT][WIDTH];

    printf("Original RAW Image:\n");
    print_image(raw_image);

    process_blc(raw_image, corrected_image);

    printf("\nCorrected RAW Image:\n");
    print_image(corrected_image);

    return 0;
}
