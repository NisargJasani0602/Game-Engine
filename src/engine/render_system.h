#pragma once

#include <SDL3/SDL.h>
#include <vector>
#include "entity.h"
#include "camera.h"

class RenderSystem
{
public:
    explicit RenderSystem(SDL_Renderer* renderer = nullptr);

    void setRenderer(SDL_Renderer* renderer);
    SDL_Renderer* renderer() const;

    void render(const std::vector<Entity>& entities, bool paused, const Camera& camera);

private:
    void loadBackgroundTextures();
    void drawParalaxBackground(SDL_Texture* texture, float playerVelocityX, float& scrollPos,
                               float scrollFactor, double deltaSeconds,
                               float targetWidth, float targetHeight);
    double advanceRenderTimer();

    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* crosshairTexture = nullptr;
    SDL_Texture* backgroundLayer1 = nullptr;
    SDL_Texture* backgroundLayer2 = nullptr;
    SDL_Texture* backgroundLayer3 = nullptr;
    SDL_Texture* backgroundLayer4 = nullptr;
    float backgroundScroll2 = 0.0f;
    float backgroundScroll3 = 0.0f;
    float backgroundScroll4 = 0.0f;
    bool backgroundsLoaded = false;
    Uint64 lastRenderCounter = 0;
};
