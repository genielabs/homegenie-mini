/*
 * HomeGenie-Mini (c) 2018-2024 G-Labs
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

#include "ColorLight.h"

namespace Service { namespace API { namespace devices {

    ColorLight::ColorLight(const char* domain, const char* address, const char* name): Dimmer(domain, address, name) {
        module->type = ModuleApi::ModuleType::Color;

        // add properties
        module->setProperty(IOEventPaths::Status_ColorHsb, "0,0,0");
    }

    void ColorLight::loop() {
        Dimmer::loop(); // parent

        if (color.isAnimating()) {
            if (setColorCallback != nullptr) {
                setColorCallback(color);
            }
        }

    }

    bool ColorLight::handleRequest(APIRequest* command, ResponseCallback* responseCallback) {
        if (Dimmer::handleRequest(command, responseCallback)) return true;

        auto m = getModule(command->Domain.c_str(), command->Address.c_str());
        if (m != nullptr && command->Command == ControlApi::Control_ColorHsb) {

            auto hsvString = command->getOption(0);

            float o[4]{1.0f, 0.0f, 1.0f, 0.4f}; // h,s,v,t (0.4 is the default transition in seconds)
            int oi = 0;
            int ci;
            do {
                ci = hsvString.indexOf(",");
                if (ci <= 0) {
                    o[oi] = hsvString.toFloat();
                    break;
                }
                o[oi++] = hsvString.substring(0, ci).toFloat();
                hsvString = hsvString.substring(ci + 1);
            } while (oi < 4);

            setColor(o[0], o[1], o[2], o[3] * 1000);

            responseCallback->writeAll(ApiHandlerResponseText::OK);
            return true;

        }
        // not handled
        return false;
    }

    void ColorLight::setColor(float h, float s, float v, long transition) {

        color.setColor(h, s, v, transition >= 0 ? transition : getDefaultTransition());

        if (v != 0.0f) onLevel = v;
        setStatus(v == 0.0f ? SWITCH_STATUS_OFF : SWITCH_STATUS_ON);
    }

    void ColorLight::setStatus(SwitchStatus state) {
        // Publish the target once per command, not on every frame of the fade.
        const float h = color.getTargetHue();
        const float s = color.getTargetSaturation();
        const float v = state == SWITCH_STATUS_ON ? onLevel : 0.0f;
        if (color.getTargetValue() != v) {
            color.setColor(h, s, v, getDefaultTransition());
        }

        int size = snprintf(nullptr, 0, "%f,%f,%f", h, s, v);
        char eventValue[size + 1];
        sprintf(eventValue, "%f,%f,%f", h, s, v);
        module->setProperty(IOEventPaths::Status_ColorHsb, eventValue);

        // Event Stream Message Enqueue (for MQTT/SSE/WebSocket propagation)
        auto eventsDisable = module->getProperty(IOEventPaths::Events_Disabled);
        if (eventsDisable == nullptr || eventsDisable->value == nullptr || eventsDisable->value != "1") {
            // color
            auto msgColor = std::make_shared<QueuedMessage>(module, IOEventPaths::Status_ColorHsb, String(eventValue).c_str());
            HomeGenie::getInstance()->getEventRouter().signalEvent(msgColor);
        }
        Dimmer::setStatus(state);
    }

}}}
