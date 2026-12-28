#include "retronomicon/graphics/renderer/sdl_renderer.h"
#include "retronomicon/graphics/sdl_texture.h"
#include "retronomicon/graphics/renderer/quad_parameters.h"
#include <cmath>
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

    SDL_RendererInfo info{};
    m_software = SDL_GetRendererInfo(m_renderer, &info) == 0 && (info.flags & SDL_RENDERER_SOFTWARE);
    updateOutputSize();
    m_initialized = true;
    std::cout << "SDLRenderer initialized.\n";
}

void SDLRenderer::updateOutputSize() {
    int width = 0, height = 0;
    if (SDL_GetRendererOutputSize(m_renderer, &width, &height) != 0) return;
    // Keep the last usable size while the window is minimized.
    if (width <= 0 || height <= 0) return;
    m_width = width;
    m_height = height;
}

void SDLRenderer::setViewport(const retronomicon::graphics::renderer::Viewport& viewport, const Vec2& units) {
    if (viewport.width <= 0 || viewport.height <= 0 || units.x <= 0 || units.y <= 0) return;
    // Scale quads here instead of using SDL_RenderSetScale. SDL's software
    // renderer misplaces rotated copies when it combines scale and viewport.
    const SDL_Rect area{viewport.x, viewport.y, viewport.width, viewport.height};
    SDL_RenderSetViewport(m_renderer, &area);
    m_viewportOrigin = {viewport.x, viewport.y};
    m_scale = Vec2(viewport.width / units.x, viewport.height / units.y);
}

void SDLRenderer::setClip(const std::optional<retronomicon::graphics::renderer::Viewport>& area) {
    if (!area) {
        SDL_RenderSetClipRect(m_renderer, nullptr);
        return;
    }
    // SDL measures the clip from the viewport.
    const SDL_Rect clip{area->x - m_viewportOrigin.x, area->y - m_viewportOrigin.y, area->width, area->height};
    SDL_RenderSetClipRect(m_renderer, &clip);
}

void SDLRenderer::clear() {
    if (!m_initialized) return;
    setClip(std::nullopt);
    updateOutputSize();
    setViewport({0, 0, m_width, m_height}, Vec2(m_width, m_height));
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
    drawQuad(texture, target, source, rotation, alpha, color, false);
}

void SDLRenderer::renderBatch(const retronomicon::graphics::renderer::DrawCommand* commands, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i) {
        const auto& command = commands[i];
        drawQuad(command.texture, command.destination, command.source, command.rotation,
                 1.0f, command.tint, command.flipX);
    }
}

void SDLRenderer::drawQuad(const std::shared_ptr<Texture>& texture, const Rect& target, const Rect& source,
                           float rotation, float alpha, const Color& color, bool flipX)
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
    SDL_FRect dstRect{
        (target.getX() - quad.pivot.x) * m_scale.x, (target.getY() - quad.pivot.y) * m_scale.y,
        target.getWidth() * m_scale.x, target.getHeight() * m_scale.y
    };
    if ((m_software || quad.isCrop(*texture)) && rotation == 0) {
        // The software renderer truncates position and size separately, which
        // opens gaps between touching quads. On a GPU, an edge on the centre of
        // a pixel can show the next picture of an atlas. Whole pixels avoid both.
        const float right = std::round(dstRect.x + dstRect.w), bottom = std::round(dstRect.y + dstRect.h);
        dstRect.x = std::round(dstRect.x);
        dstRect.y = std::round(dstRect.y);
        dstRect.w = right - dstRect.x;
        dstRect.h = bottom - dstRect.y;
    }
    const SDL_FPoint center{quad.pivot.x * m_scale.x, quad.pivot.y * m_scale.y};

    SDL_RenderCopyExF(
        m_renderer,
        rawTex,
        &srcRect,
        &dstRect,
        rotation,
        &center,
        flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE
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
