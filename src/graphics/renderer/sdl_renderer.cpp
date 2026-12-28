#include "retronomicon/graphics/renderer/sdl_renderer.h"
#include "retronomicon/graphics/sdl_texture.h"
#include "retronomicon/graphics/renderer/quad_parameters.h"
#include <iostream>

namespace retronomicon::sdl::graphics::renderer {

using retronomicon::graphics::renderer::defaultClearColor;
using retronomicon::graphics::renderer::QuadParameters;

SDLRenderer::SDLRenderer(SDL_Window* window,
                         SDL_Renderer* renderer,
                         int width,
                         int height)
    : m_window(window),
      m_renderer(renderer),
      m_width(width),
      m_height(height)
{
}

SDLRenderer::~SDLRenderer() {
    shutdown();
}

void SDLRenderer::init() {
    if (!m_window || !m_renderer) {
        throw std::runtime_error("SDLRenderer::init() — window or renderer is null!");
    }

    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

    updateOutputSize();
    m_initialized = true;
    std::cout << "SDLRenderer initialized.\n";
}

void SDLRenderer::updateOutputSize() {
    // A logical size replaces output pixels as the drawing units.
    int width = 0, height = 0;
    SDL_RenderGetLogicalSize(m_renderer, &width, &height);
    if (width == 0 || height == 0) {
        if (SDL_GetRendererOutputSize(m_renderer, &width, &height) != 0) return;
    }
    // Keep the last usable size while the window is minimized.
    if (width <= 0 || height <= 0) return;
    m_width = width;
    m_height = height;
}

void SDLRenderer::clear() {
    if (!m_initialized) return;
    updateOutputSize();
    const auto bg = SDLColor(defaultClearColor).toNative();
    SDL_SetRenderDrawColor(m_renderer, bg.r, bg.g, bg.b, bg.a);
    SDL_RenderClear(m_renderer);
}

void SDLRenderer::render(std::shared_ptr<Texture> texture,
                         const Vec2& position,
                         const Vec2& scale,
                         float rotation,
                         float alpha)
{
    if (!texture) return;

    Rect target{
        position.x, position.y,
        texture->getWidth() * scale.x,
        texture->getHeight() * scale.y
    };

    Rect source{
        0, 0,
        static_cast<float>(texture->getWidth()),
        static_cast<float>(texture->getHeight())
    };

    renderQuad(texture, target, source, rotation, alpha, Color::White());
}

void SDLRenderer::renderQuad(std::shared_ptr<Texture> texture,
                             const Rect& target,
                             const Rect& source,
                             float rotation,
                             float alpha,
                             const Color& color)
{
    auto sdlTex = std::dynamic_pointer_cast<retronomicon::sdl::graphics::SDLTexture>(texture);
    if (!sdlTex) {
        std::cerr << "Texture isn't an SDLTexture!\n";
        return;
    }

    SDL_Texture* rawTex = sdlTex->getNativeTexture();
    if (!rawTex) return;

    const QuadParameters quad(target, source, alpha, color);
    if (!quad.fits(*texture)) return;
    SDLColor(quad.tint).applyToTexture(rawTex);

    // SDL batches copies. Finish pending copies before changing the filter
    // on a texture that is used both whole and as an atlas in this frame.
    const auto mode = quad.isCrop(*texture) ? SDL_ScaleModeNearest : SDL_ScaleModeLinear;
    SDL_ScaleMode current;
    if (SDL_GetTextureScaleMode(rawTex, &current) == 0 && mode != current) {
        SDL_RenderFlush(m_renderer);
        SDL_SetTextureScaleMode(rawTex, mode);
    }

    const SDL_Rect srcRect{
        static_cast<int>(quad.source.getX()), static_cast<int>(quad.source.getY()),
        static_cast<int>(quad.source.getWidth()), static_cast<int>(quad.source.getHeight())
    };
    const SDL_FRect dstRect{
        target.getX() - quad.pivot.x, target.getY() - quad.pivot.y,
        target.getWidth(), target.getHeight()
    };
    const SDL_FPoint center{quad.pivot.x, quad.pivot.y};

    SDL_RenderCopyExF(
        m_renderer,
        rawTex,
        &srcRect,
        &dstRect,
        rotation,
        &center,
        SDL_FLIP_NONE
    );
}

void SDLRenderer::show() {
    if (!m_initialized) return;
    SDL_RenderPresent(m_renderer);
}

void SDLRenderer::shutdown() {
    m_initialized = false;

    // ❗ DO NOT destroy renderer or window here
    // SDLWindow owns destruction
}

bool SDLRenderer::shouldClose() const {
    return false; // SDL doesn't track this like GLFW; engine loop handles SDL_QUIT
}

} // namespace retronomicon::sdl::graphics::renderer
