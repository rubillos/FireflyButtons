#include "homekit_buttons.h"
#include "pins.h"

#if !FIREFLY_STANDALONE_RECEIVER
#include <Arduino.h>
#include <HomeSpan.h>
#include <WiFi.h>
#include "button_gestures.h"
#include "led_strip.h"
#include "pins.h"

namespace {
void beginWiFi(const char *ssid, const char *password) {
    WiFi.begin(ssid, password);
    // Apply after the station starts, including on each HomeSpan retry.
    if (WiFi.setTxPower(static_cast<wifi_power_t>(wifi_tx_power_quarter_dbm))) {
        Serial.printf("WiFi maximum TX power: %.2f dBm.\n",
                      static_cast<int>(WiFi.getTxPower()) / 4.0f);
    } else {
        Serial.println("WiFi: failed to set maximum TX power.");
    }
}

void logWiFiDisconnect(arduino_event_id_t, arduino_event_info_t info) {
    const auto reason = static_cast<wifi_err_reason_t>(info.wifi_sta_disconnected.reason);
    Serial.printf("[%lu ms] WiFi disconnected: reason=%u (%s), reported RSSI=%d dBm.\n",
                  static_cast<unsigned long>(millis()), static_cast<unsigned>(reason),
                  WiFi.disconnectReasonName(reason), info.wifi_sta_disconnected.rssi);
}

// Uses the StatelessProgrammableSwitch/ServiceLabelIndex pattern from:
// https://github.com/HomeSpan/HomeSpan/tree/2.1.8/examples/16-ProgrammableSwitches
struct RfProgrammableButton : Service::StatelessProgrammableSwitch {
    SpanCharacteristic *switch_event;

    RfProgrammableButton(size_t index, const firefly::PanelButtonMapping &mapping) {
        char name[48];
        firefly::formatPanelButtonName(mapping, name, sizeof(name));
        switch_event = new Characteristic::ProgrammableSwitchEvent();
        if constexpr (!firefly::homekit_extended_presses) {
            switch_event->setValidValues(1, 0);  // Advertise SINGLE only to HomeKit.
        }
        new Characteristic::ServiceLabelIndex(index + 1);
        new Characteristic::Name(name);
    }
};

RfProgrammableButton *services[firefly::homekit_button_count] = {};
firefly::HomeKitButtonRouter router;

struct PendingEvent {
    size_t index;
    firefly::SwitchEvent event;
};
constexpr size_t event_queue_size = 16;
PendingEvent event_queue[event_queue_size];
size_t queue_head = 0;
size_t queue_count = 0;

void createAccessory(uint32_t accessory_id, const char *name, const char *model,
                     const char *serial_suffix) {
    new SpanAccessory(accessory_id);
    new Service::AccessoryInformation();
    new Characteristic::Identify();
    new Characteristic::Name(name);
    new Characteristic::Manufacturer(firefly::homekit_manufacturer);
    new Characteristic::Model(model);
    char serial_number[32];
    snprintf(serial_number, sizeof(serial_number), "%012llX-%s",
             static_cast<unsigned long long>(ESP.getEfuseMac()), serial_suffix);
    new Characteristic::SerialNumber(serial_number);
    new Characteristic::FirmwareRevision("1.2.0");
}

void emitHomeKitEvent(size_t index, firefly::SwitchEvent event) {
    if (queue_count == event_queue_size) {
        Serial.println("HomeKit event queue full; dropping newest event.");
        return;
    }
    event_queue[(queue_head + queue_count) % event_queue_size] = {index, event};
    ++queue_count;
}

void sendNextEvent() {
    if (queue_count == 0) return;
    const auto pending = event_queue[queue_head];
    queue_head = (queue_head + 1) % event_queue_size;
    --queue_count;
    const size_t index = pending.index;
    const auto event = pending.event;
    // HomeSpan stores characteristic references in its notification list. Send
    // only one queued event per poll cycle so a later LONG cannot overwrite a
    // pending SINGLE on the same characteristic before notification is sent.
    // Repeated identical values still notify (ProgrammableSwitchEvent is stateless).
    services[index]->switch_event->setVal(static_cast<uint8_t>(event));
    const char *name = event == firefly::SwitchEvent::single_press ? "SINGLE" :
                       event == firefly::SwitchEvent::double_press ? "DOUBLE" : "LONG";
    char button_name[48];
    firefly::formatPanelButtonName(firefly::homekit_buttons[index], button_name, sizeof(button_name));
    Serial.printf("  HomeKit button=%u (%s) %s\n", static_cast<unsigned>(index + 1),
                  button_name, name);
}
}  // namespace

void beginHomeKit() {
    static_assert(static_cast<int>(firefly::SwitchEvent::single_press) == SpanButton::SINGLE);
    static_assert(static_cast<int>(firefly::SwitchEvent::double_press) == SpanButton::DOUBLE);
    static_assert(static_cast<int>(firefly::SwitchEvent::long_press) == SpanButton::LONG);

    // Keep HomeSpan on this loop/thread and leave the RGB LED under RF control.
    // WiFi credentials and pairing codes are configured via HomeSpan's serial CLI.
    // Short retries can reconfigure the ESP32 while its previous attempt is active.
    // These are nonblocking retry intervals; local RF/button processing continues.
    homeSpan.setConnectionTimes(wifi_retry_min_seconds, wifi_retry_max_seconds, wifi_retry_steps);
    homeSpan.setWifiBegin(beginWiFi);
    WiFi.onEvent(logWiFiDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    homeSpan.begin(Category::Bridges, firefly::homekit_bridge_name);
    // A bridge's first accessory contains only AccessoryInformation.
    createAccessory(1, firefly::homekit_bridge_name, firefly::homekit_bridge_model, "bridge");

    createAccessory(2, firefly::homekit_buttons_name, firefly::homekit_buttons_model, "buttons");
    // Leave the removed local services' IIDs unused so shade characteristics
    // retain their previous IDs (events 17 and 21) without exposing local buttons.
    homeSpan.resetIID(16);
    for (size_t index = 0; index < firefly::homekit_button_count; ++index) {
        services[index] = new RfProgrammableButton(index, firefly::homekit_buttons[index]);
    }
    if constexpr (led_strip_enabled) {
        createAccessory(3, firefly::led_strip_name, firefly::led_strip_model, "led");
        beginLedStrip();
    }
    Serial.printf("HomeKit: %s with %u programmable buttons%s%s; enter W to configure WiFi.\n",
                  firefly::homekit_bridge_name, static_cast<unsigned>(firefly::homekit_button_count),
                  led_strip_enabled ? " and " : "", led_strip_enabled ? firefly::led_strip_name : "");
}

void handleHomeKitPacket(const firefly::Packet &packet) {
    router.onPacket(packet, millis(), emitHomeKitEvent);
}

void pollHomeKit() {
    homeSpan.poll();
    router.tick(millis(), emitHomeKitEvent);
    sendNextEvent();
}
#endif
