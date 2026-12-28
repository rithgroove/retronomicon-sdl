#pragma once

#include "retronomicon/graphics/renderer/i_renderer.h"
#include "retronomicon/graphics/sdl_color.h"
#include <SDL.h>
#include <string>

namespace retronomicon::sdl::graphics::renderer {

using retronomicon::graphics::Texture;
using retronomicon::graphics::Color;
using retronomicon::math::Vec2;
using retronomicon::math::Rect;
using retronomicon::sdl::graphics::SDLColor;

class SDLRenderer : public retronomicon::graphics::renderer::IRenderer {
public:
    // 🚀 NEW: We receive an existing window + renderer
    SDLRenderer(SDL_Window* window, SDL_Renderer* renderer, int width, int height);
    ~SDLRenderer() override;

    void init() override;
    void clear() override;
    void show() override;
    void shutdown() override;

    void render(std::shared_ptr<Texture> texture,
                const Vec2& position,
                const Vec2& scale,
                float rotation = 0.0f,
                float alpha = 1.0f) override;

    void renderQuad(std::shared_ptr<Texture> texture,
                    const Rect& target,
                    const Rect& source,
                    float rotation = 0.0f,
                    float alpha = 1.0f,
                    const Color& color = Color::White()) override;

    void renderBatch(const retronomicon::graphics::renderer::DrawCommand* commands,
                     std::size_t count) override;

    void setViewport(const retronomicon::graphics::renderer::Viewport& viewport,
                     const Vec2& units) override;
    void setClip(const std::optional<retronomicon::graphics::renderer::Viewport>& area) override;

    int getWidth() const override { return m_width; }
    int getHeight() const override { return m_height; }

    SDL_Renderer* getRawRenderer() { return m_renderer; }

    bool shouldClose() const;

private:
    void updateOutputSize();
    void drawQuad(const std::shared_ptr<Texture>& texture, const Rect& target, const Rect& source,
                  float rotation, float alpha, const Color& color, bool flipX);

    SDL_Window*   m_window   = nullptr;
    SDL_Renderer* m_renderer = nullptr;

    int m_width;
    int m_height;
    SDL_Point m_viewportOrigin{0, 0};
    Vec2 m_scale{1, 1}; // output pixels per drawing unit

    bool m_initialized = false;
    bool m_software = false;
};

} // namespace retronomicon::sdl::graphics::renderer
