// SPDX-License-Identifier: MIT
#include <stdio.h>
#include "pico/stdlib.h"

/* ==== LED マトリクス配線 ==== */
#define NUM_ROWS 8
#define NUM_COLS 8

const uint8_t ROW_GPIO[NUM_ROWS] = {16,17,18,19,20,21,22,26};    // カソード Row1→Row8
const uint8_t COL_GPIO[NUM_COLS] = { 9, 8, 7, 6, 5, 4, 3, 2};    // アノード Col1(左)→Col8(右)

/* ==== タクトスイッチ ==== */
#define SW_NUM 4
const uint8_t SW_GPIO[SW_NUM] = {10, 11, 12, 13};  // SW1〜SW4

/* ==== 「3」の初期ビットパターン ==== */
static uint8_t pattern[NUM_ROWS] = {
    0b01111110,
    0b00000110,
    0b00000110,
    0b00111110,
    0b00000110,
    0b00000110,
    0b01111110,
    0b00000000
};

/* ==== ヘルパ関数 ==== */
static inline void rows_all_high(void)
{
    for (int r = 0; r < NUM_ROWS; ++r) gpio_put(ROW_GPIO[r], 1);
}

static inline void set_columns(uint8_t bits)
{
    for (int c = 0; c < NUM_COLS; ++c)
        gpio_put(COL_GPIO[c], (bits >> c) & 1u);
}

/* === パターン変形 === */
static inline uint8_t rot_l(uint8_t v) { return (v << 1) | (v >> 7); } // 左循環
static inline uint8_t rot_r(uint8_t v) { return (v >> 1) | (v << 7); } // 右循環

static uint8_t reverse_bits(uint8_t b)  // 左右反転
{
    uint8_t r = 0;
    for (int i = 0; i < 8; ++i) { r = (r << 1) | (b & 1); b >>= 1; }
    return r;
}

static void shift_left(void)
{
    for (int i = 0; i < NUM_ROWS; ++i) pattern[i] = rot_l(pattern[i]);
}

static void shift_right(void)
{
    for (int i = 0; i < NUM_ROWS; ++i) pattern[i] = rot_r(pattern[i]);
}

static void mirror_lr(void)
{
    for (int i = 0; i < NUM_ROWS; ++i) pattern[i] = reverse_bits(pattern[i]);
}

static void invert_onoff(void)
{
    for (int i = 0; i < NUM_ROWS; ++i) pattern[i] ^= 0xFF;   // 8 bit 反転
}

/* ==== GPIO 初期化 ==== */
static void init_led_pins(void)
{
    for (int r = 0; r < NUM_ROWS; ++r) {
        gpio_init(ROW_GPIO[r]);
        gpio_set_dir(ROW_GPIO[r], GPIO_OUT);
        gpio_put(ROW_GPIO[r], 1);
    }
    for (int c = 0; c < NUM_COLS; ++c) {
        gpio_init(COL_GPIO[c]);
        gpio_set_dir(COL_GPIO[c], GPIO_OUT);
        gpio_put(COL_GPIO[c], 0);
    }
}

static void init_switches(void)
{
    for (int i = 0; i < SW_NUM; ++i) {
        gpio_init(SW_GPIO[i]);
        gpio_set_dir(SW_GPIO[i], GPIO_IN);
        gpio_pull_up(SW_GPIO[i]);           // 内部プルアップ
    }
}

/* ==== メイン ==== */
int main(void)
{
    stdio_init_all();
    init_led_pins();
    init_switches();

    bool prev_state[SW_NUM] = {true,true,true,true};   // 前回の状態 (true=リリース)

    const uint32_t HOLD_US = 1000; // 1 行 = 1 ms → 125 Hz

    while (true)
    {
        /* 1 フレーム走査 */
        for (int row = 0; row < NUM_ROWS; ++row) {
            rows_all_high();
            gpio_put(ROW_GPIO[row], 0);        // 選択 (LOW)
            set_columns(pattern[row]);
            sleep_us(HOLD_US);
        }

        /* スイッチのエッジ検出（1 フレームに 1 回） */
        for (int i = 0; i < SW_NUM; ++i) {
            bool now = gpio_get(SW_GPIO[i]);   // 押すと LOW
            if (prev_state[i] && !now) {       // 押下エッジ検出
                switch (i) {
                    case 0: shift_right();  break;   // SW1
                    case 1: shift_left();   break;   // SW2
                    case 2: mirror_lr();    break;   // SW3
                    case 3: invert_onoff(); break;   // SW4
                }
            }
            prev_state[i] = now;
        }
    }
}
