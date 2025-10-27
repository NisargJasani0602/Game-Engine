#include "render_system.h"

#include <SDL3/SDL.h>

namespace
{
constexpr SDL_Color kBackgroundColor{55, 43, 77, 255};
constexpr SDL_Color kPauseOverlayColor{0, 0, 0, 160};
constexpr float kMovementTiltDegrees = 12.5f;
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

void RenderSystem::render(const std::vector<Entity>& entities, bool paused, const Camera& camera)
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
        if (const SDL_FRect* spriteFrame = e.component<SDL_FRect>("sprite_frame"))
        {
            src = *spriteFrame;
        }

        float scale = e.getScale();
        if (const float* compScale = e.component<float>("scale"))
        {
            scale = *compScale;
        }

        SDL_FRect dst{e.getX(), e.getY(), e.getWidth() * scale, e.getHeight() * scale};
        if (const SDL_FRect* renderBounds = e.component<SDL_FRect>("render_bounds"))
        {
            dst = *renderBounds;
        }
        else if (const SDL_FRect* boundsComp = e.component<SDL_FRect>("bounds"))
        {
            dst.x = boundsComp->x;
            dst.y = boundsComp->y;
            dst.w = boundsComp->w * scale;
            dst.h = boundsComp->h * scale;
        }

        dst.x -= static_cast<float>(camera.positionX);
        dst.y -= static_cast<float>(camera.positionY);

        if (SDL_Texture* tex = e.getTexture())
        {
            bool renderWithRotation = false;
            double rotationAngle = 0.0;
            SDL_FlipMode flipMode = SDL_FLIP_NONE;

            if (e.isControllable())
            {
                const Entity::InputCommand& input = e.getInputCommand();
                if (input.moveLeft && !input.moveRight)
                {
                    renderWithRotation = true;
                    rotationAngle = -kMovementTiltDegrees;
                    flipMode = SDL_FLIP_HORIZONTAL;
                }
                else if (input.moveRight && !input.moveLeft)
                {
                    renderWithRotation = true;
                    rotationAngle = kMovementTiltDegrees;
                }
            }

            if (renderWithRotation)
            {
                SDL_FPoint center{dst.w * 0.5f, dst.h * 0.5f};
                SDL_RenderTextureRotated(renderer_, tex, &src, &dst, rotationAngle, &center, flipMode);
            }
            else
            {
                SDL_RenderTexture(renderer_, tex, &src, &dst);
            }
        }
        else
        {
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
            if (const SDL_Color* colorComp = e.component<SDL_Color>("debug_color"))
            {
                SDL_SetRenderDrawColor(renderer_, colorComp->r, colorComp->g, colorComp->b, colorComp->a);
            }
            else if (e.isControllable())
            {
                SDL_SetRenderDrawColor(renderer_, 80, 220, 120, 255);
            }
            else if (e.isPlatform())
            {
                SDL_SetRenderDrawColor(renderer_, 160, 110, 80, 255);
            }
            else if (e.isEnemy())
            {
                SDL_SetRenderDrawColor(renderer_, 220, 60, 60, 255);
            }
            else
            {
                SDL_SetRenderDrawColor(renderer_, 240, 210, 40, 255);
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
