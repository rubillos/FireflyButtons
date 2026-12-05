#include "homekit_buttons.h"

#include <Arduino.h>
#include <HomeSpan.h>
#include "button_gestures.h"

namespace {
// Uses the StatelessProgrammableSwitch/ServiceLabelIndex pattern from:
// https://github.com/HomeSpan/HomeSpan/tree/2.1.8/examples/16-ProgrammableSwitches
struct RfProgrammableButton : Service::StatelessProgrammableSwitch {
    SpanCharacteristic *switch_event;

    RfProgrammableButton(size_t index, const char *name) {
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
    Serial.printf("  HomeKit button=%u (%s) %s\n", static_cast<unsigned>(index + 1),
                  firefly::homekit_buttons[index].name, name);
}
}  // namespace

void beginHomeKit() {
    static_assert(static_cast<int>(firefly::SwitchEvent::single_press) == SpanButton::SINGLE);
    static_assert(static_cast<int>(firefly::SwitchEvent::double_press) == SpanButton::DOUBLE);
    static_assert(static_cast<int>(firefly::SwitchEvent::long_press) == SpanButton::LONG);

    // Keep HomeSpan on this loop/thread and leave the RGB LED under RF control.
    // WiFi credentials and pairing codes are configured via HomeSpan's serial CLI.
    homeSpan.begin(Category::ProgrammableSwitches, "Firefly Buttons");
    new SpanAccessory();
    new Service::AccessoryInformation();
    new Characteristic::Identify();
    new Characteristic::Name("Firefly Buttons");
    new Characteristic::Manufacturer("DIY");
    new Characteristic::Model("TinyS3 CC1101 Receiver");
    char serial_number[17];
    snprintf(serial_number, sizeof(serial_number), "%012llX",
             static_cast<unsigned long long>(ESP.getEfuseMac()));
    new Characteristic::SerialNumber(serial_number);
    new Characteristic::FirmwareRevision("1.0.0");
    for (size_t index = 0; index < firefly::homekit_button_count; ++index) {
        services[index] = new RfProgrammableButton(index, firefly::homekit_buttons[index].name);
    }
    Serial.printf("HomeKit: %u programmable buttons; enter W in the serial monitor to configure WiFi.\n",
                  static_cast<unsigned>(firefly::homekit_button_count));
}

void handleHomeKitPacket(const firefly::Packet &packet) {
    router.onPacket(packet, millis(), emitHomeKitEvent);
}

void pollHomeKit() {
    homeSpan.poll();
    router.tick(millis(), emitHomeKitEvent);
    sendNextEvent();
}
