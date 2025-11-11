#include "render_system.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace
{
constexpr SDL_Color kBackgroundColor{55, 43, 77, 255};
constexpr SDL_Color kPauseOverlayColor{0, 0, 0, 160};
constexpr float kMovementTiltDegrees = 12.5f;
constexpr float kBackgroundBaseY = 0.0f;
constexpr float bg2Scroll = 0.30f;
constexpr float bg3Scroll = 0.15f;
constexpr float bg4Scroll = 0.075f;
constexpr const char* kBackgroundLayer1Path = "media/bg/bg_layer1.png";
constexpr const char* kBackgroundLayer2Path = "media/bg/bg_layer2.png";
constexpr const char* kBackgroundLayer3Path = "media/bg/bg_layer3.png";
constexpr const char* kBackgroundLayer4Path = "media/bg/bg_layer4.png";
}

RenderSystem::RenderSystem(SDL_Renderer* renderer)
    : renderer_(renderer)
{
}

void RenderSystem::setRenderer(SDL_Renderer* renderer)
{
    auto destroyTexture = [](SDL_Texture*& tex) {
        if (tex)
        {
            SDL_DestroyTexture(tex);
            tex = nullptr;
        }
    };

    destroyTexture(backgroundLayer1);
    destroyTexture(backgroundLayer2);
    destroyTexture(backgroundLayer3);
    destroyTexture(backgroundLayer4);

    renderer_ = renderer;
    backgroundsLoaded = false;
    lastRenderCounter = 0;
    backgroundScroll2 = 0.0f;
    backgroundScroll3 = 0.0f;
    backgroundScroll4 = 0.0f;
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
    loadBackgroundTextures();
    const double deltaSeconds = advanceRenderTimer();
    const double parallaxDeltaSeconds = paused ? 0.0 : deltaSeconds;

    int logicalW = 0;
    int logicalH = 0;
    SDL_GetRenderLogicalPresentation(renderer_, &logicalW, &logicalH, nullptr);

    int outputW = 0;
    int outputH = 0;
    SDL_GetCurrentRenderOutputSize(renderer_, &outputW, &outputH);
    if (outputW <= 0 || outputH <= 0)
    {
        SDL_GetRenderOutputSize(renderer_, &outputW, &outputH);
    }

    if (logicalW <= 0 || logicalH <= 0)
    {
        logicalW = outputW;
        logicalH = outputH;
    }
    if (logicalW <= 0 || logicalH <= 0)
    {
        logicalW = camera.width;
        logicalH = camera.height;
    }
    if (logicalW <= 0 || logicalH <= 0)
    {
        logicalW = 1;
        logicalH = 1;
    }

    const float viewWidth = static_cast<float>(logicalW);
    const float viewHeight = static_cast<float>(logicalH);

    float playerVelocityX = 0.0f;
    for (const auto& entity : entities)
    {
        if (entity.isControllable())
        {
            playerVelocityX = entity.getVelocityX();
            break;
        }
    }

    if (backgroundLayer1)
    {
        float texW = 0.0f;
        float texH = 0.0f;
        if (SDL_GetTextureSize(backgroundLayer1, &texW, &texH) && texW > 0.0f && texH > 0.0f)
        {
            const float aspect = texW / texH;
            const float baseHeight = viewHeight;
            const float baseWidth = baseHeight * aspect;
            for (float x = 0.0f; x < viewWidth + baseWidth; x += baseWidth)
            {
                SDL_FRect dst{x, kBackgroundBaseY, baseWidth, baseHeight};
                SDL_RenderTexture(renderer_, backgroundLayer1, nullptr, &dst);
            }
        }
    }

    drawParalaxBackground(backgroundLayer4, playerVelocityX, backgroundScroll4, bg4Scroll, parallaxDeltaSeconds,
                          viewWidth, viewHeight);
    drawParalaxBackground(backgroundLayer3, playerVelocityX, backgroundScroll3, bg3Scroll, parallaxDeltaSeconds,
                          viewWidth, viewHeight);
    drawParalaxBackground(backgroundLayer2, playerVelocityX, backgroundScroll2, bg2Scroll, parallaxDeltaSeconds,
                          viewWidth, viewHeight);

    for (const auto& e : entities)
    {
        if (e.isDisabled())
        {
            continue;
        }

        SDL_FRect src{static_cast<float>(e.getCurrentFrameColumn()) * e.getWidth(),
                      e.getCurrentFrameRow() * e.getHeight(),
                      e.getWidth(), e.getHeight()};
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

        SDL_Texture* tex = e.getTexture();
        bool usingOverrideTexture = false;
        if (const bool* dieActive = e.component<bool>("enemy_die_active"))
        {
            if (*dieActive)
            {
                if (const std::uint64_t* diePtr = e.component<std::uint64_t>("enemy_die_texture_ptr"))
                {
                    SDL_Texture* dieTex = reinterpret_cast<SDL_Texture*>(static_cast<std::uintptr_t>(*diePtr));
                    if (dieTex)
                    {
                        tex = dieTex;
                        usingOverrideTexture = true;

                        const float* frameWComp = e.component<float>("enemy_die_frame_w");
                        const float frameW = frameWComp ? *frameWComp : e.getWidth();
                        const float* frameHComp = e.component<float>("enemy_die_frame_h");
                        const float frameH = frameHComp ? *frameHComp : e.getHeight();
                        const auto* colsComp = e.component<std::uint32_t>("enemy_die_cols");
                        const std::uint32_t cols = colsComp ? std::max<std::uint32_t>(1, *colsComp) : 1;
                        const auto* rowsComp = e.component<std::uint32_t>("enemy_die_rows");
                        const std::uint32_t rows = rowsComp ? std::max<std::uint32_t>(1, *rowsComp) : 1;
                        const std::uint32_t totalFrames = cols * rows;
                        std::uint32_t frameIndex = 0;
                        if (const auto* frameComp = e.component<std::uint32_t>("enemy_die_frame"))
                        {
                            const std::uint32_t maxFrame = totalFrames > 0 ? totalFrames - 1 : 0u;
                            frameIndex = std::min(*frameComp, maxFrame);
                        }
                        std::uint32_t frameCol = cols > 0 ? frameIndex % cols : 0;
                        std::uint32_t frameRow = cols > 0 ? frameIndex / cols : 0;

                        src = SDL_FRect{
                            frameCol * frameW,
                            frameRow * frameH,
                            frameW,
                            frameH
                        };

                        dst.w = frameW * scale;
                        dst.h = frameH * scale;
                    }
                }
            }
        }

        if (!usingOverrideTexture)
        {
            if (const bool* hitActive = e.component<bool>("enemy_hit_active"))
            {
                if (*hitActive)
                {
                    if (const std::uint64_t* hitPtr = e.component<std::uint64_t>("enemy_hit_texture_ptr"))
                    {
                    SDL_Texture* hitTex = reinterpret_cast<SDL_Texture*>(static_cast<std::uintptr_t>(*hitPtr));
                    if (hitTex)
                    {
                        tex = hitTex;
                    }
                }
            }
            }
        }

        if (tex)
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
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, kPauseOverlayColor.r, kPauseOverlayColor.g, kPauseOverlayColor.b, kPauseOverlayColor.a);
        SDL_FRect fade{0.0f, 0.0f, viewWidth, viewHeight};
        SDL_RenderFillRect(renderer_, &fade);
    }
    SDL_RenderPresent(renderer_);
}

void RenderSystem::loadBackgroundTextures()
{
    if (backgroundsLoaded || !renderer_)
    {
        return;
    }

    auto loadTexture = [&](const char* path) {
        SDL_Texture* tex = IMG_LoadTexture(renderer_, path);
        if (!tex)
        {
            SDL_Log("Failed to load %s: %s", path, SDL_GetError());
        }
        return tex;
    };

    backgroundLayer1 = loadTexture(kBackgroundLayer1Path);
    backgroundLayer2 = loadTexture(kBackgroundLayer2Path);
    backgroundLayer3 = loadTexture(kBackgroundLayer3Path);
    backgroundLayer4 = loadTexture(kBackgroundLayer4Path);

    backgroundsLoaded = true;
}

void RenderSystem::drawParalaxBackground(SDL_Texture* texture, float playerVelocityX, float& scrollPos,
                                         float scrollFactor, double deltaSeconds,
                                         float targetWidth, float targetHeight)
{
    if (!renderer_ || !texture)
    {
        return;
    }

    if (targetWidth <= 0.0f || targetHeight <= 0.0f)
    {
        return;
    }

    float texW = 0.0f;
    float texH = 0.0f;
    if (!SDL_GetTextureSize(texture, &texW, &texH) || texW <= 0.0f || texH <= 0.0f)
    {
        return;
    }

    const float aspect = texW / texH;
    const float scaledHeight = targetHeight;
    const float scaledWidth = scaledHeight * aspect;

    if (scaledWidth <= 0.0f)
    {
        return;
    }

    scrollPos -= playerVelocityX * scrollFactor * static_cast<float>(deltaSeconds);

    const float wrapWidth = scaledWidth;
    while (scrollPos <= -wrapWidth)
    {
        scrollPos += wrapWidth;
    }
    while (scrollPos >= wrapWidth)
    {
        scrollPos -= wrapWidth;
    }

    const int tileCount = static_cast<int>(std::ceil(targetWidth / scaledWidth)) + 1;
    float currentX = scrollPos;
    for (int i = 0; i < tileCount; ++i)
    {
        SDL_FRect dst{currentX, kBackgroundBaseY, scaledWidth, scaledHeight};
        SDL_RenderTexture(renderer_, texture, nullptr, &dst);
        currentX += scaledWidth;
    }
}

double RenderSystem::advanceRenderTimer()
{
    const Uint64 now = SDL_GetPerformanceCounter();
    if (lastRenderCounter == 0)
    {
        lastRenderCounter = now;
        return 0.0;
    }

    const Uint64 diff = now - lastRenderCounter;
    lastRenderCounter = now;
    return static_cast<double>(diff) / static_cast<double>(SDL_GetPerformanceFrequency());
}
