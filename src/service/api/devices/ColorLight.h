/*
 * HomeGenie-Mini (c) 2018-2025 G-Labs
 *
 *
 * This file is part of HomeGenie-Mini (HGM).
 *
 *  HomeGenie-Mini is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  HomeGenie-Mini is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with HomeGenie-Mini.  If not, see <http://www.gnu.org/licenses/>.
 *
 *
 * Authors:
 * - Generoso Martello <gene@homegenie.it>
 *
 */

#ifndef HOMEGENIE_MINI_COLORLIGHT_H
#define HOMEGENIE_MINI_COLORLIGHT_H

#include <HomeGenie.h>
#include <Utility.h>

#include "Dimmer.h"

namespace Service { namespace API { namespace devices {

    class LightColor {
    public:
        void setColor(float hue, float saturation, float value, unsigned long transitionMs) {
            oh = getHue();
            os = getSaturation();
            ov = getValue();

            // constraints
            if (hue > 1) hue = 1;
            if (saturation > 1) saturation = 1;
            if (value > 1) value = 1;

            h = hue;
            s = saturation;
            v = value;

            duration = transitionMs;
            if (duration == 0) {
                oh = h;
                os = s;
                ov = v;
            }
            startTime = millis();
        }
        bool isAnimating() const {
            return (millis() - startTime) <= duration + 100;
        }
        float getProgress() const {
            float p = (float)(millis() - startTime) / ((float)duration + 1);
            return p < 1 ? p : 1;
        }
        float getHue() const {
            return oh + ((h - oh) * getProgress());
        }
        float getSaturation() const {
            return os + ((s - os) * getProgress());
        }
        float getValue() const {
            return ov + ((v - ov) * getProgress());
        }
        void setValue(float val) {
            v = val;
        }
        float getRed() const {
            auto orgb = ::Utility::hsv2rgb(oh, os, ov);
            auto crgb =  ::Utility::hsv2rgb(h, s, v);
            float r = (float)orgb.r + ((float)(crgb.r - orgb.r) * getProgress());
            return r;
        }
        float getGreen() const {
            auto orgb = ::Utility::hsv2rgb(oh, os, ov);
            auto crgb =  ::Utility::hsv2rgb(h, s, v);
            float g = (float)orgb.g + ((float)(crgb.g - orgb.g) * getProgress());
            return g;
        }
        float getBlue() const {
            auto orgb = ::Utility::hsv2rgb(oh, os, ov);
            auto crgb =  ::Utility::hsv2rgb(h, s, v);
            float b = (float)orgb.b + ((float)(crgb.b - orgb.b) * getProgress());
            return b;
        }
        float getTargetHue() const {
            return h;
        }
        float getTargetSaturation() const {
            return s;
        }
        float getTargetValue() const {
            return v;
        }
        uint32_t getColor(float power = 1.0f) const {
            uint8_t r = static_cast<int>(round(getRed() * power));
            uint8_t g = static_cast<int>(round(getGreen() * power));
            uint8_t b = static_cast<int>(round(getBlue() * power));
            return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
    private:
        float h = 0, s = 0, v = 0;
        float oh = 0, os = 0, ov = 0;
        unsigned long startTime = -1;
        unsigned long duration = 0;

    };

    class ColorLight: public Dimmer {
    public:
        ColorLight(const char* domain, const char* address, const char* name);

        void loop() override;
        bool handleRequest(APIRequest*, ResponseCallback*) override;

        void setColor(float h, float s, float v, long transition = -1);

        void onSetColor(std::function<void(LightColor)> callback) {
            setColorCallback = std::move(callback);
        }
    private:
        void setStatus(SwitchStatus s) override;
        LightColor color;
        std::function<void(LightColor)> setColorCallback = nullptr;
    };

}}}

#endif //HOMEGENIE_MINI_COLORLIGHT_H
