#include "ch32fun.h"
#include "board_config.h"
#include "aht20.h"
#include "i2c_soft.h"
#include "proto.h"
#include "ssd1306.h"
#include "uart.h"
#include "ui.h"
#include "ws2812.h"

// ============================================================
//  CH32V003 环境监测终端
//  AHT20 温湿度 + SSD1306 OLED + WS2812 状态灯 + 115200 串口协议
// ============================================================

static void board_gpio_init(void) {
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOD;

    // PC0 状态灯：推挽输出
    LED_PORT->CFGLR &= ~(0xFu << (4 * PIN_LED));
    LED_PORT->CFGLR |= (uint32_t)(GPIO_Speed_10MHz | GPIO_CNF_OUT_PP) << (4 * PIN_LED);
    LED_PORT->BSHR = (1u << (PIN_LED + 16));  // off

    // PD3 按键：上拉输入
    BTN_PORT->CFGLR &= ~(0xFu << (4 * PIN_BTN));
    BTN_PORT->CFGLR |= (uint32_t)(GPIO_Speed_In | GPIO_CNF_IN_PUPD) << (4 * PIN_BTN);
    BTN_PORT->BSHR = (1u << PIN_BTN);  // ODR=1 -> pull-up
}

static void iwdg_setup_4s(void) {
    // LSI ~40kHz，/32 -> 1250Hz，4095 计数约 3.3s
    IWDG->CTLR = 0x5555;
    IWDG->PSCR = 3;  // /32
    IWDG->CTLR = 0x5555;
    IWDG->RLDR = 0x0FFF;
    IWDG->CTLR = 0xCCCC;
}

static void iwdg_feed(void) { IWDG->CTLR = 0xAAAA; }

int main(void) {
    SystemInit();
    Delay_Ms(50);

    board_gpio_init();
    uart_init();
    i2c_init();

    const uint8_t oled_ok = oled_init();
    const uint8_t aht_ok = aht20_init();

    ws2812_init();
    ws2812_set_brightness(180);

    proto_init();
    ui_init();

    uart_write_str("\r\nCH32V003 ENV TERMINAL v1.0\r\n");

    int16_t temp = 0;
    uint16_t hum = 0;
    uint8_t sensor_ok = aht20_read(&temp, &hum);
    if (sensor_ok) ui_push_temp(temp);

    uint32_t now_ms = 0;
    uint32_t last_sample = 0;
    uint32_t last_auto = 0;
    uint32_t hold_until = 0;
    uint32_t led_manual_until = 0;
    uint16_t interval = 2000;
    uint8_t dirty = 1;

    uint8_t btn_level = 1;
    uint8_t btn_cnt = 0;
    uint32_t press_ms = 0;

    if (aht_ok == 0) {
        // 传感器没接好也继续跑，屏幕会显示 ERR
        sensor_ok = 0;
    }

    iwdg_setup_4s();

    while (1) {
        iwdg_feed();
        proto_poll();

        // ---- 主机下发的命令 ----
        const uint8_t page = proto_take_page();
        if (page != 0xFF) {
            ui_set_page(page);
            hold_until = now_ms + 8000;
            last_auto = now_ms;
            dirty = 1;
        }

        const uint8_t bright = proto_take_brightness();
        if (bright != 0xFF) {
            ui_set_brightness(bright);
        }

        const uint16_t iv = proto_take_interval_ms();
        if (iv != 0) {
            interval = iv;
        }

        uint8_t r, g, b;
        if (proto_take_led(&r, &g, &b)) {
            ws2812_set(r, g, b);
            led_manual_until = now_ms + 5000;
        }

        // ---- 按键：短按翻页，长按开关夜间模式 ----
        const uint8_t raw = (BTN_PORT->INDR & (1u << PIN_BTN)) ? 1 : 0;
        if (raw != btn_level) {
            if (++btn_cnt >= 4) {
                btn_cnt = 0;
                btn_level = raw;
                if (raw == 0) {
                    press_ms = now_ms;
                } else {
                    if ((now_ms - press_ms) >= 1200) {
                        ui_toggle_dim();
                    } else {
                        ui_next_page();
                        dirty = 1;
                    }
                    hold_until = now_ms + 8000;
                    last_auto = now_ms;
                }
            }
        } else {
            btn_cnt = 0;
        }

        // ---- 周期采样 ----
        if ((uint32_t)(now_ms - last_sample) >= interval) {
            LED_PORT->BSHR = (1u << PIN_LED);  // 采样时点亮，方便看节奏

            sensor_ok = aht20_read(&temp, &hum);
            if (sensor_ok) ui_push_temp(temp);

            uint8_t flags = (uint8_t)((sensor_ok ? 0x01 : 0x00) | (temp >= 3000 ? 0x04 : 0x00));
            proto_report(temp, hum, flags, (uint16_t)(now_ms / 1000));

            if (now_ms > led_manual_until) {
                if (!sensor_ok) {
                    ws2812_set(0, 0, 60);        // 蓝色：传感器异常
                } else if (temp < 2400) {
                    ws2812_set(0, 45, 0);        // 绿色：舒适
                } else if (temp < 2800) {
                    ws2812_set(60, 45, 0);       // 黄色：偏热
                } else {
                    ws2812_set(80, 0, 0);        // 红色：过热
                }
            }

            last_sample = now_ms;
            dirty = 1;
            LED_PORT->BSHR = (1u << (PIN_LED + 16));
        }

        // ---- 无操作时自动轮播 ----
        if (now_ms > hold_until && (uint32_t)(now_ms - last_auto) >= 6000) {
            ui_next_page();
            last_auto = now_ms;
            dirty = 1;
        }

        if (dirty && oled_ok) {
            ui_render(temp, hum, sensor_ok, now_ms / 1000, proto_frames(), uart_rx_overflow());
            dirty = 0;
        }

        Delay_Ms(5);
        now_ms += 5;
    }
}
