#pragma once

#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device
{
    lgfx::Panel_GC9A01 _panel;
    lgfx::Bus_SPI _bus;
    lgfx::Light_PWM _light;

public:
    LGFX(void)
    {
        {
            auto cfg = _bus.config();
            cfg.spi_host = SPI2_HOST;
            cfg.freq_write = 27000000;
            cfg.pin_miso = -1;
            cfg.pin_mosi = 7; // GPIO07
            cfg.pin_sclk = 6; // GPIO06
            cfg.pin_dc = 2; // GPIO02
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs = 10; // GPIO10
            cfg.pin_rst = 1; // GPIO01 BUG: also used by touch panel
            cfg.pin_busy = -1;
            // cfg.rgb_order = true;
            _panel.config(cfg);
        }
        {
            auto cfg = _light.config();
            cfg.pin_bl = 3; // GPIO03
            cfg.invert = true; 
            cfg.freq = 44100; // PWM frequency in Hz (e.g., 44100 or 12000)
            cfg.pwm_channel = 7; // PWM channel (0–7 on ESP32; avoid channels used elsewhere)
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        setPanel(&_panel);
    }
};