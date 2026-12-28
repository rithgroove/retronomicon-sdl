#include <catch2/catch_test_macros.hpp>

#include "retronomicon/input/sdl_raw_input.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {
using retronomicon::input::Key;
using retronomicon::sdl::input::SDLRawInput;

// No display, keyboard or gamepad is needed. SDL simulates the gamepad.
struct Fixture {
    Fixture() {
        SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        REQUIRE(SDL_Init(SDL_INIT_VIDEO) == 0);
        window = SDL_CreateWindow("test", 0, 0, 64, 64, 0);
        REQUIRE(window);
        input = std::make_unique<SDLRawInput>(window);
        input->poll();
    }
    ~Fixture() {
        input.reset();
        SDL_DestroyWindow(window);
        SDL_Quit();
    }

    // Queue events as they would arrive between two polls.
    static void key(Uint32 type, SDL_Scancode scancode) {
        SDL_Event event{};
        event.type = type;
        event.key.keysym.scancode = scancode;
        event.key.keysym.sym = SDL_GetKeyFromScancode(scancode);
        REQUIRE(SDL_PushEvent(&event) == 1);
    }

    SDL_Window* window = nullptr;
    std::unique_ptr<SDLRawInput> input;
};

struct Gamepad {
    Gamepad() {
        index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                          SDL_CONTROLLER_BUTTON_MAX, 0);
        REQUIRE(index >= 0);
        joystick = SDL_JoystickOpen(index);
        REQUIRE(joystick);
        id = SDL_JoystickInstanceID(joystick);
        // Triggers rest at the low end of their axis.
        set(SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_JOYSTICK_AXIS_MIN);
        set(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_JOYSTICK_AXIS_MIN);
    }
    ~Gamepad() { detach(); }

    void detach() {
        if (!joystick) return;
        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            if (SDL_JoystickGetDeviceInstanceID(i) == id) SDL_JoystickDetachVirtual(i);
        }
        SDL_JoystickClose(joystick);
        joystick = nullptr;
    }
    // Make SDL notice each change, so that a press and release both become events.
    void set(SDL_GameControllerButton button, bool down) {
        REQUIRE(SDL_JoystickSetVirtualButton(joystick, button, down) == 0);
        SDL_GameControllerUpdate();
    }
    void set(SDL_GameControllerAxis axis, Sint16 value) {
        REQUIRE(SDL_JoystickSetVirtualAxis(joystick, axis, value) == 0);
        SDL_GameControllerUpdate();
    }

    int index = -1;
    SDL_JoystickID id = -1;
    SDL_Joystick* joystick = nullptr;
};
} // namespace

TEST_CASE_METHOD(Fixture, "SDL keeps a key tap shorter than a frame for one frame", "[input]") {
    key(SDL_KEYDOWN, SDL_SCANCODE_RETURN);
    key(SDL_KEYUP, SDL_SCANCODE_RETURN);
    REQUIRE_FALSE(input->isKeyPressed(Key::Enter));
    input->poll();
    REQUIRE(input->isKeyPressed(Key::Enter));
    REQUIRE(input->isKeyPressed(Key::Enter)); // Reading does not consume it.
    REQUIRE_FALSE(input->isKeyPressed(Key::Space));
    input->poll();
    REQUIRE_FALSE(input->isKeyPressed(Key::Enter));
}

TEST_CASE_METHOD(Fixture, "SDL keeps a mouse click shorter than a frame", "[input]") {
    SDL_Event event{};
    event.type = SDL_MOUSEBUTTONDOWN;
    event.button.button = SDL_BUTTON_RIGHT;
    REQUIRE(SDL_PushEvent(&event) == 1);
    input->poll();
    REQUIRE(input->isKeyPressed(Key::MouseRight));
    REQUIRE(input->getMouseButtons() == 1u << 1);
    REQUIRE_FALSE(input->isKeyPressed(Key::MouseLeft));
    input->poll();
    REQUIRE(input->getMouseButtons() == 0);
}

TEST_CASE_METHOD(Fixture, "SDL reads every gamepad button", "[input]") {
    Gamepad gamepad;
    input->poll();
    const std::pair<Key, SDL_GameControllerButton> buttons[] = {
        {Key::PadA, SDL_CONTROLLER_BUTTON_A}, {Key::PadB, SDL_CONTROLLER_BUTTON_B},
        {Key::PadX, SDL_CONTROLLER_BUTTON_X}, {Key::PadY, SDL_CONTROLLER_BUTTON_Y},
        {Key::PadUp, SDL_CONTROLLER_BUTTON_DPAD_UP}, {Key::PadDown, SDL_CONTROLLER_BUTTON_DPAD_DOWN},
        {Key::PadLeft, SDL_CONTROLLER_BUTTON_DPAD_LEFT}, {Key::PadRight, SDL_CONTROLLER_BUTTON_DPAD_RIGHT},
        {Key::PadL1, SDL_CONTROLLER_BUTTON_LEFTSHOULDER}, {Key::PadR1, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
        {Key::PadSelect, SDL_CONTROLLER_BUTTON_BACK}, {Key::PadStart, SDL_CONTROLLER_BUTTON_START},
        {Key::PadMenu, SDL_CONTROLLER_BUTTON_GUIDE},
    };
    const auto pressedCount = [&] {
        int count = 0;
        for (int i = 0; i < static_cast<int>(Key::Count); ++i) count += input->isKeyPressed(static_cast<Key>(i));
        return count;
    };
    REQUIRE(pressedCount() == 0);
    for (const auto& [key, button] : buttons) {
        CAPTURE(button);
        gamepad.set(button, true);
        for (int frame = 0; frame < 2; ++frame) { // Stays pressed while held.
            input->poll();
            REQUIRE(input->isKeyPressed(key));
            REQUIRE(pressedCount() == 1);
        }
        gamepad.set(button, false);
        input->poll();
        REQUIRE(pressedCount() == 0);
    }
}

TEST_CASE_METHOD(Fixture, "SDL triggers press past halfway", "[input]") {
    Gamepad gamepad;
    input->poll();
    for (const auto& [key, axis] : {std::pair{Key::PadL2, SDL_CONTROLLER_AXIS_TRIGGERLEFT},
                                    std::pair{Key::PadR2, SDL_CONTROLLER_AXIS_TRIGGERRIGHT}}) {
        gamepad.set(axis, SDL_JOYSTICK_AXIS_MIN / 2);
        input->poll();
        REQUIRE_FALSE(input->isKeyPressed(key));
        gamepad.set(axis, SDL_JOYSTICK_AXIS_MAX);
        input->poll();
        REQUIRE(input->isKeyPressed(key));
        gamepad.set(axis, SDL_JOYSTICK_AXIS_MIN);
        input->poll();
        REQUIRE_FALSE(input->isKeyPressed(key));
    }
}

TEST_CASE_METHOD(Fixture, "SDL keeps a gamepad tap shorter than a frame", "[input]") {
    Gamepad gamepad;
    input->poll();
    gamepad.set(SDL_CONTROLLER_BUTTON_A, true);
    gamepad.set(SDL_CONTROLLER_BUTTON_A, false);
    input->poll();
    REQUIRE(input->isKeyPressed(Key::PadA));
    input->poll();
    REQUIRE_FALSE(input->isKeyPressed(Key::PadA));
}

TEST_CASE_METHOD(Fixture, "SDL releases held buttons when a gamepad disconnects", "[input]") {
    Gamepad first;
    Gamepad second;
    input->poll();
    first.set(SDL_CONTROLLER_BUTTON_A, true);
    second.set(SDL_CONTROLLER_BUTTON_B, true);
    input->poll();
    REQUIRE(input->isKeyPressed(Key::PadA));
    REQUIRE(input->isKeyPressed(Key::PadB));
    first.detach();
    input->poll();
    REQUIRE_FALSE(input->isKeyPressed(Key::PadA));
    REQUIRE(input->isKeyPressed(Key::PadB));

    Gamepad third;
    input->poll();
    third.set(SDL_CONTROLLER_BUTTON_X, true);
    input->poll();
    REQUIRE(input->isKeyPressed(Key::PadX));
}

// The RG35XX SP has no sticks. muOS maps its D-pad from a hat and L2 and R2 from buttons.
TEST_CASE_METHOD(Fixture, "SDL reads the muOS mapping of the RG35XX SP", "[input]") {
    // SDL must know the mapping before the gamepad connects, as it does on muOS. Attach the
    // device once to learn its GUID.
    int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 0, 15, 1);
    REQUIRE(index >= 0);
    char guid[33];
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(index), guid, sizeof(guid));
    REQUIRE(SDL_JoystickDetachVirtual(index) == 0);
    const std::string mapping = std::string(guid) +
        ",muOS-Keys,a:b2,b:b3,x:b4,y:b5,leftshoulder:b6,rightshoulder:b7,lefttrigger:b8,"
        "righttrigger:b9,guide:b12,start:b11,back:b10,dpup:h0.1,dpleft:h0.8,dpright:h0.2,dpdown:h0.4,";
    REQUIRE(SDL_GameControllerAddMapping(mapping.c_str()) >= 0);
    index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 0, 15, 1);
    REQUIRE(index >= 0);
    auto* joystick = SDL_JoystickOpen(index);
    REQUIRE(joystick);
    input->poll();

    const auto pressed = [&] {
        SDL_GameControllerUpdate();
        input->poll();
        std::vector<Key> keys;
        for (int i = 0; i < static_cast<int>(Key::Count); ++i) {
            if (input->isKeyPressed(static_cast<Key>(i))) keys.push_back(static_cast<Key>(i));
        }
        return keys;
    };
    using Keys = std::vector<Key>;
    REQUIRE(pressed().empty());

    const Key buttons[] = {Key::PadA, Key::PadB, Key::PadX, Key::PadY, Key::PadL1, Key::PadR1,
                           Key::PadL2, Key::PadR2, Key::PadSelect, Key::PadStart, Key::PadMenu};
    for (int i = 0; i < 11; ++i) {
        CAPTURE(i);
        SDL_JoystickSetVirtualButton(joystick, i + 2, 1);
        REQUIRE(pressed() == Keys{buttons[i]});
        SDL_JoystickSetVirtualButton(joystick, i + 2, 0);
        REQUIRE(pressed().empty());
    }
    SDL_JoystickSetVirtualHat(joystick, 0, SDL_HAT_LEFTUP);
    REQUIRE(pressed() == Keys{Key::PadUp, Key::PadLeft});
    SDL_JoystickSetVirtualHat(joystick, 0, SDL_HAT_RIGHTDOWN);
    REQUIRE(pressed() == Keys{Key::PadDown, Key::PadRight});
    SDL_JoystickSetVirtualHat(joystick, 0, SDL_HAT_CENTERED);
    REQUIRE(pressed().empty());
    SDL_JoystickClose(joystick);
}

TEST_CASE("SDL input can outlive the window that shut SDL down", "[input]") {
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO) == 0);
    auto* window = SDL_CreateWindow("test", 0, 0, 64, 64, 0);
    auto input = std::make_unique<SDLRawInput>(window);
    REQUIRE(SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                      SDL_CONTROLLER_BUTTON_MAX, 0) >= 0);
    input->poll();
    SDL_DestroyWindow(window);
    SDL_Quit();
    input.reset();
}
