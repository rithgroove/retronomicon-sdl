#pragma once

#include "retronomicon/input/raw_input.h"
#include "retronomicon/input/key.h"
#include "sdl_key.h"   // toSDLKey()
#include <SDL.h>
#include <bitset>
#include <vector>
#include <string>

namespace retronomicon::sdl::input {
    using namespace retronomicon::input;

    class SDLRawInput : public RawInput {
    public:
        explicit SDLRawInput(SDL_Window* window);
        ~SDLRawInput() override;

        SDLRawInput(const SDLRawInput&) = delete;
        SDLRawInput& operator=(const SDLRawInput&) = delete;

        void poll() override;
        void clear() override;

        const std::vector<std::string>& getEvents() const override;
        bool isQuitRequested() const override { return m_quitRequested; }

        bool isKeyPressed(Key key) const override;

        int getMouseX() const override;
        int getMouseY() const override;
        unsigned int getMouseButtons() const override;

    private:
        SDL_Window* m_window;
        std::vector<std::string> m_events;
        bool m_quitRequested = false;
        bool m_gamepadsReady = false;
        std::vector<SDL_GameController*> m_gamepads;
        std::bitset<static_cast<std::size_t>(Key::Count)> m_pressed; ///< As of the last poll.

        mutable int m_mouseX;
        mutable int m_mouseY;
        mutable unsigned int m_mouseButtons;
    };

} // namespace retronomicon::input
