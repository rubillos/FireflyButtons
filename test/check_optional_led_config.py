"""Compile/run local mapping checks with the strip enabled/disabled and 0/2 RF inputs."""

from pathlib import Path
import re
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
CHECK = r'''
#include <cassert>
#include "led_strip_logic.h"
#include "button_gestures.h"

int main() {
    static_assert(led_strip_enabled == EXPECT_STRIP);
    static_assert(firefly::local_led_button_count == EXPECT_INPUTS);
    static_assert(firefly::LedStripOffHold::wired_source == EXPECT_INPUTS);
    static_assert(firefly::mappedButtonMask(firefly::kitchen_panel_id) ==
                  (EXPECT_STRIP ? (EXPECT_INPUTS ? 0x40 : 0) : 0));
    static_assert(firefly::mappedButtonMask(firefly::sofa_panel_id) ==
                  (EXPECT_STRIP ? (EXPECT_INPUTS ? 0x46 : 0x44) : 0x44));

    firefly::LedStripButtonRouter local;
    assert(!local.isDown(0, 0));
    assert(!local.isDown(firefly::local_led_button_count, 0));
    size_t toggles = 0;
    for (const auto panel : {firefly::kitchen_panel_id, firefly::sofa_panel_id}) {
        const firefly::Packet press{panel, 0xFA, {0xFF, 0, 0, 0}};
        for (uint32_t timestamp = 100; timestamp <= 200; timestamp += 50) {
            local.onPacket(press, timestamp, [&](size_t) { ++toggles; });
        }
    }
    assert(toggles == EXPECT_INPUTS);

    // Zero RF inputs must not consume the wired input's off-hold source slot.
    firefly::LedStripOffHold hold;
    hold.begin(true, hold.wired_source, 100);
    assert(hold.source() == hold.wired_source);
    assert(hold.update(true, 901));

    // Shade events remain available in every local strip configuration.
    firefly::HomeKitButtonRouter homekit;
    size_t shade_events = 0;
    auto emit = [&](size_t index, firefly::SwitchEvent event) {
        assert(index == 0 && event == firefly::SwitchEvent::single_press);
        ++shade_events;
    };
    homekit.onPacket({firefly::sofa_panel_id, 0xFA, {0x04, 0, 0, 0}}, 100, emit);
    homekit.onPacket({firefly::sofa_panel_id, 0xFA, {0, 0, 0x04, 0}}, 150, emit);
    homekit.tick(600, emit);
    assert(shade_events == 1);
}
'''


def check_configuration(enabled, inputs):
    with tempfile.TemporaryDirectory(prefix="firefly-optional-led-") as directory:
        fixture = Path(directory)
        shutil.copytree(ROOT / "src", fixture / "src")
        pins = fixture / "src/pins.h"
        pins.write_text(re.sub(
            r"constexpr int8_t led_drive_pin = -?\d+;",
            f"constexpr int8_t led_drive_pin = {1 if enabled else -1};",
            pins.read_text()))
        if inputs == 0:
            definitions = fixture / "src/panel_defs.h"
            original = definitions.read_text()
            start = original.index("constexpr std::array<PanelButtonMapping, 2> local_led_buttons")
            end = original.index("}};", start) + len("}};")
            definitions.write_text(original[:start] +
                                   "constexpr std::array<PanelButtonMapping, 0> local_led_buttons = {};" +
                                   original[end:])
        source = fixture / "check.cpp"
        source.write_text(CHECK)
        executable = fixture / "check"
        subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic-errors",
                        f"-DEXPECT_STRIP={int(enabled)}", f"-DEXPECT_INPUTS={inputs}",
                        "-I", str(fixture / "src"), str(source), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], check=True)
        print(f"Passed: strip={'enabled' if enabled else 'disabled'}, local RF inputs={inputs}")


if __name__ == "__main__":
    for enabled in (True, False):
        for inputs in (2, 0):
            check_configuration(enabled, inputs)
