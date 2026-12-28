#include "retronomicon/input/sdl_raw_input.h"
#include "retronomicon/input/sdl_key.h"
#include <SDL.h>
#include <algorithm>
#include <iostream>
namespace retronomicon::sdl::input {

    namespace {
        // SDL reports triggers from 0 to 32767.
        constexpr int triggerThreshold = SDL_JOYSTICK_AXIS_MAX / 2;
    }

    SDLRawInput::SDLRawInput(SDL_Window* window)
        : m_window(window), m_mouseX(0), m_mouseY(0), m_mouseButtons(0) {
        m_gamepadsReady = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;
        if (!m_gamepadsReady) {
            std::cerr << "[SDLRawInput] Gamepads are unavailable: " << SDL_GetError() << "\n";
        }
        // Gamepads that are already connected are announced as events and opened in poll().
    }

    SDLRawInput::~SDLRawInput() {
        // SDL_Quit() closes the gamepads itself if the window is destroyed first.
        if (!m_gamepadsReady || !SDL_WasInit(SDL_INIT_GAMECONTROLLER)) return;
        for (auto* gamepad : m_gamepads) SDL_GameControllerClose(gamepad);
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    }

    void SDLRawInput::poll() {
        m_events.clear();
        m_mouseButtons = 0;

        // Presses since the last poll. The key may already be up again.
        std::bitset<SDL_NUM_SCANCODES> tappedKeys;
        std::bitset<SDL_CONTROLLER_BUTTON_MAX> tappedButtons;
        std::bitset<SDL_CONTROLLER_AXIS_MAX> tappedTriggers;
        Uint32 tappedMouse = 0;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {

            switch (event.type) {

                case SDL_QUIT:
                    m_events.push_back("QUIT");
                    m_quitRequested = true;
                    break;

                case SDL_KEYDOWN:
                    if (event.key.keysym.sym == SDLK_ESCAPE) {
                        m_events.push_back("ESCAPE_PRESSED");
                    }
                    if (event.key.keysym.scancode < SDL_NUM_SCANCODES) {
                        tappedKeys.set(event.key.keysym.scancode);
                    }
                    break;

                case SDL_MOUSEBUTTONDOWN:
                    tappedMouse |= SDL_BUTTON(event.button.button);
                    break;

                case SDL_CONTROLLERBUTTONDOWN:
                    if (event.cbutton.button < SDL_CONTROLLER_BUTTON_MAX) {
                        tappedButtons.set(event.cbutton.button);
                    }
                    break;

                case SDL_CONTROLLERAXISMOTION:
                    if (event.caxis.axis < SDL_CONTROLLER_AXIS_MAX && event.caxis.value > triggerThreshold) {
                        tappedTriggers.set(event.caxis.axis);
                    }
                    break;

                case SDL_CONTROLLERDEVICEADDED:
                    if (auto* gamepad = SDL_GameControllerOpen(event.cdevice.which)) {
                        // SDL returns the same pointer if it is already open.
                        if (std::find(m_gamepads.begin(), m_gamepads.end(), gamepad) == m_gamepads.end()) {
                            m_gamepads.push_back(gamepad);
                        } else {
                            SDL_GameControllerClose(gamepad);
                        }
                    }
                    break;

                case SDL_CONTROLLERDEVICEREMOVED: {
                    auto* gamepad = SDL_GameControllerFromInstanceID(event.cdevice.which);
                    const auto found = std::find(m_gamepads.begin(), m_gamepads.end(), gamepad);
                    if (found != m_gamepads.end()) {
                        SDL_GameControllerClose(gamepad);
                        m_gamepads.erase(found);
                    }
                    break;
                }
            }
        }

        // --- Mouse position & buttons (same as GLFWRawInput::poll) ---
        const Uint32 state = SDL_GetMouseState(&m_mouseX, &m_mouseY) | tappedMouse;
        // Report output pixels, which differ from window units on high-DPI displays.
        int windowWidth = 0, windowHeight = 0, outputWidth = 0, outputHeight = 0;
        SDL_GetWindowSize(m_window, &windowWidth, &windowHeight);
        SDL_Renderer* renderer = SDL_GetRenderer(m_window);
        if (renderer && windowWidth > 0 && windowHeight > 0 &&
            SDL_GetRendererOutputSize(renderer, &outputWidth, &outputHeight) == 0) {
            m_mouseX = static_cast<int>(double(m_mouseX) * outputWidth / windowWidth);
            m_mouseY = static_cast<int>(double(m_mouseY) * outputHeight / windowHeight);
        }

        if (state & SDL_BUTTON(SDL_BUTTON_LEFT))
            m_mouseButtons |= (1 << 0);

        if (state & SDL_BUTTON(SDL_BUTTON_RIGHT))
            m_mouseButtons |= (1 << 1);

        if (state & SDL_BUTTON(SDL_BUTTON_MIDDLE))
            m_mouseButtons |= (1 << 2);

        // --- Keyboard, mouse and gamepad buttons ---
        const Uint8* keyboard = SDL_GetKeyboardState(nullptr);
        const auto isDown = [&](Key key) {
            if (key == Key::MouseLeft) return (m_mouseButtons & (1 << 0)) != 0;
            if (key == Key::MouseRight) return (m_mouseButtons & (1 << 1)) != 0;
            if (key == Key::MouseMiddle) return (m_mouseButtons & (1 << 2)) != 0;

            const auto button = toSDLButton(key);
            if (button != SDL_CONTROLLER_BUTTON_INVALID) {
                return tappedButtons.test(button) ||
                    std::any_of(m_gamepads.begin(), m_gamepads.end(), [&](auto* gamepad) {
                        return SDL_GameControllerGetButton(gamepad, button) != 0;
                    });
            }
            const auto trigger = toSDLTrigger(key);
            if (trigger != SDL_CONTROLLER_AXIS_INVALID) {
                return tappedTriggers.test(trigger) ||
                    std::any_of(m_gamepads.begin(), m_gamepads.end(), [&](auto* gamepad) {
                        return SDL_GameControllerGetAxis(gamepad, trigger) > triggerThreshold;
                    });
            }

            const auto scancode = SDL_GetScancodeFromKey(toSDLKey(key));
            return scancode != SDL_SCANCODE_UNKNOWN && (keyboard[scancode] != 0 || tappedKeys.test(scancode));
        };
        for (std::size_t i = 0; i < m_pressed.size(); ++i) {
            m_pressed.set(i, isDown(static_cast<Key>(i)));
        }
    }

    void SDLRawInput::clear() {
        m_events.clear();
    }

    const std::vector<std::string>& SDLRawInput::getEvents() const {
        return m_events;
    }

    bool SDLRawInput::isKeyPressed(Key key) const {
        const auto index = static_cast<std::size_t>(key);
        return index < m_pressed.size() && m_pressed.test(index);
    }

    int SDLRawInput::getMouseX() const {
        return m_mouseX;
    }

    int SDLRawInput::getMouseY() const {
        return m_mouseY;
    }

    unsigned int SDLRawInput::getMouseButtons() const {
        return m_mouseButtons;
    }

} // namespace retronomicon::sdl::input
