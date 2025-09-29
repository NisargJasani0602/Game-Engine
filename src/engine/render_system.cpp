#include "render_system.h"

#include <SDL3/SDL.h>

namespace
{
// Deep charcoal navy background for a modern dark theme
constexpr SDL_Color kBackgroundColor{55, 43, 77, 255};
constexpr SDL_Color kPauseOverlayColor{0, 0, 0, 160};
}

RenderSystem::RenderSystem(SDL_Renderer* renderer)
    : renderer_(renderer)
{
}

void RenderSystem::setRenderer(SDL_Renderer* renderer)
{
    renderer_ = renderer;
}

SDL_Renderer* RenderSystem::renderer() const
{
    return renderer_;
}

void RenderSystem::render(const std::vector<Entity>& entities, bool paused)
{
    if (!renderer_)
    {
        return;
    }

    SDL_SetRenderDrawColor(renderer_, kBackgroundColor.r, kBackgroundColor.g, kBackgroundColor.b, kBackgroundColor.a);
    SDL_RenderClear(renderer_);

    for (const auto& e : entities)
    {
        if (e.isDisabled())
        {
            continue;
        }

        SDL_FRect src{static_cast<float>(e.getCurrentFrameColumn()) * e.getWidth(),
                      e.getCurrentFrameRow() * e.getHeight(),
                      e.getWidth(),
                      e.getHeight()};

        const float scale = e.getScale();
        SDL_FRect dst{e.getX(), e.getY(), e.getWidth() * scale, e.getHeight() * scale};

        if (SDL_Texture* tex = e.getTexture())
        {
            SDL_RenderTexture(renderer_, tex, &src, &dst);
        }
        else
        {
            // Fallback: draw colored rects if no texture is available
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
            if (e.isControllable())
            {
                SDL_SetRenderDrawColor(renderer_, 80, 220, 120, 255); // green
            }
            else if (e.isPlatform())
            {
                SDL_SetRenderDrawColor(renderer_, 160, 110, 80, 255); // brownish
            }
            else if (e.isEnemy())
            {
                SDL_SetRenderDrawColor(renderer_, 220, 60, 60, 255); // red
            }
            else
            {
                SDL_SetRenderDrawColor(renderer_, 240, 210, 40, 255); // yellow
            }
            SDL_RenderFillRect(renderer_, &dst);
            SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
            SDL_RenderRect(renderer_, &dst);
        }
    }

    if (paused)
    {
        int irw = 0, irh = 0;
        SDL_GetRenderOutputSize(renderer_, &irw, &irh);
        const float rw = static_cast<float>(irw);
        const float rh = static_cast<float>(irh);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, kPauseOverlayColor.r, kPauseOverlayColor.g, kPauseOverlayColor.b, kPauseOverlayColor.a);
        SDL_FRect fade{0.0f, 0.0f, rw, rh};
        SDL_RenderFillRect(renderer_, &fade);
    }

    SDL_RenderPresent(renderer_);
}
