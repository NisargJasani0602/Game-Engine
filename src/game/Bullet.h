#ifndef BULLET_HPP
#define BULLET_HPP

#include <SDL3/SDL.h>

/**
 * Bullet: A simple projectile object
 */
class Bullet {
public:
    // State
    float x, y;
    float vx, vy;
    bool active;
    int size;
    float width;
    float height;
    int columns;
    int currentFrame;
    float frameTimer;
    float frameDuration;
    SDL_Texture* texture;

    /**
     * Constructor: Initialize a bullet
     */
    Bullet(float startX,
           float startY,
           float velX,
           float velY,
           SDL_Texture* tex = nullptr,
           int frameColumns = 1,
           float frameDurationSeconds = 0.08f,
           float frameWidth = 0.0f,
           float frameHeight = 0.0f);

    /**
     * Destructor: Clean up resources
     */
    ~Bullet();

    /**
     * Update the bullet's position and state
     */
    void update(float dt);

    /**
     * Render the bullet to the screen
     */
    void render(SDL_Renderer* renderer, float cameraOffsetX = 0.0f, float cameraOffsetY = 0.0f);
};

#endif // BULLET_HPP
