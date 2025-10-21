#include "entity.h"

#include <utility>

namespace
{
constexpr float kDefaultScale = 1.0f;
}

Entity::Entity(std::string name,
               float x,
               float y,
               float width,
               float height,
               SDL_Texture *texture,
               int frameColumnCount,
               int frameRowCount,
               int animationDelay,
               bool isAffectedByGravity,
               bool isEnemy,
               bool isPlatform,
               const std::function<void(Entity &)> &updateFunction)
    : name_(std::move(name))
    , texture_(texture)
    , frameColumnCount_(frameColumnCount)
    , frameRowCount_(frameRowCount)
    , currentFrameRow_(0)
    , currentFrameColumn_(0)
    , animationDelay_(animationDelay)
    , updateFunction_(updateFunction)
    , pathVectors_()
    , nextPathVectorIndex_(-1)
    , pathVectorUpdatesRemaining_(0)
    , inputCommand_()
{
    initializeComponentState(x,
                             y,
                             width,
                             height,
                             0.0f,
                             0.0f,
                             0.0f,
                             0.0f,
                             false,
                             false,
                             isEnemy,
                             isPlatform,
                             true,
                             isAffectedByGravity,
                             false,
                             false,
                             false,
                             kDefaultScale);
}

Entity::Entity(std::string name,
               float x,
               float y,
               float width,
               float height,
               float velocityX,
               float velocityY,
               float accelerationX,
               float accelerationY,
               bool isMovable,
               bool isControllable,
               bool isEnemy,
               bool isPlatform,
               bool isCollidable,
               SDL_Texture *texture,
               int frameColumnCount,
               int frameRowCount,
               int animationDelay,
               float scale,
               bool isAffectedByGravity,
               const std::function<void(Entity &)> &updateFunction)
    : name_(std::move(name))
    , texture_(texture)
    , frameColumnCount_(frameColumnCount)
    , frameRowCount_(frameRowCount)
    , currentFrameRow_(0)
    , currentFrameColumn_(0)
    , animationDelay_(animationDelay)
    , updateFunction_(updateFunction)
    , pathVectors_()
    , nextPathVectorIndex_(-1)
    , pathVectorUpdatesRemaining_(0)
    , inputCommand_()
{
    initializeComponentState(x,
                             y,
                             width,
                             height,
                             velocityX,
                             velocityY,
                             accelerationX,
                             accelerationY,
                             isMovable,
                             isControllable,
                             isEnemy,
                             isPlatform,
                             isCollidable,
                             isAffectedByGravity,
                             false,
                             false,
                             false,
                             scale);
}

std::string Entity::getName() const
{
    return name_;
}

float Entity::getX() const
{
    return positionComponent().x;
}

float Entity::getY() const
{
    return positionComponent().y;
}

float Entity::getWidth() const
{
    return boundsComponent().w;
}

float Entity::getHeight() const
{
    return boundsComponent().h;
}

float Entity::getVelocityX() const
{
    return velocityComponent().x;
}

float Entity::getVelocityY() const
{
    return velocityComponent().y;
}

float Entity::getAccelerationX() const
{
    return accelerationComponent().x;
}

float Entity::getAccelerationY() const
{
    return accelerationComponent().y;
}

bool Entity::isMovable() const
{
    return boolComponent("moveable", false);
}

bool Entity::isControllable() const
{
    return boolComponent("controllable", false);
}

bool Entity::isEnemy() const
{
    return boolComponent("enemy", false);
}

bool Entity::isJumping() const
{
    return boolComponent("jumping", false);
}

bool Entity::isReset() const
{
    return boolComponent("reset", false);
}

bool Entity::isPlatform() const
{
    return boolComponent("platform", false);
}

bool Entity::isCollidable() const
{
    return boolComponent("collidable", true);
}

bool Entity::isDisabled() const
{
    return boolComponent("disabled", false);
}

bool Entity::getisAffectedByGravity() const
{
    return boolComponent("affected_by_gravity", true);
}

SDL_Texture *Entity::getTexture() const
{
    return texture_;
}

int Entity::getFrameColumnCount() const
{
    return frameColumnCount_;
}

int Entity::getFrameRowCount() const
{
    return frameRowCount_;
}

int Entity::getCurrentFrameRow() const
{
    return currentFrameRow_;
}

int Entity::getCurrentFrameColumn() const
{
    return currentFrameColumn_;
}

int Entity::getAnimationDelay() const
{
    return animationDelay_;
}

std::function<void(Entity &)> Entity::getUpdateFunction() const
{
    return updateFunction_;
}

float Entity::getScale() const
{
    return floatComponent("scale", kDefaultScale);
}

const std::vector<Entity::PathVector> &Entity::getPathVectors() const
{
    return pathVectors_;
}

int Entity::getNextPathVectorIndex() const
{
    return nextPathVectorIndex_;
}

int Entity::getPathVectorUpdatesRemaining() const
{
    return pathVectorUpdatesRemaining_;
}

bool Entity::hasPathVectors() const
{
    return !pathVectors_.empty();
}

const Entity::InputCommand& Entity::getInputCommand() const
{
    return inputCommand_;
}

void Entity::setName(const std::string &name)
{
    name_ = name;
    assignRaw("name", name_);
}

void Entity::setX(float x)
{
    SDL_FPoint pos = positionComponent();
    pos.x = x;
    setComponent("position", pos);
}

void Entity::setY(float y)
{
    SDL_FPoint pos = positionComponent();
    pos.y = y;
    setComponent("position", pos);
}

void Entity::setWidth(float width)
{
    SDL_FRect rect = boundsComponent();
    rect.w = width;
    setComponent("bounds", rect);
}

void Entity::setHeight(float height)
{
    SDL_FRect rect = boundsComponent();
    rect.h = height;
    setComponent("bounds", rect);
}

void Entity::setVelocityX(float velocityX)
{
    SDL_FPoint vel = velocityComponent();
    vel.x = velocityX;
    setComponent("velocity", vel);
}

void Entity::setVelocityY(float velocityY)
{
    SDL_FPoint vel = velocityComponent();
    vel.y = velocityY;
    setComponent("velocity", vel);
}

void Entity::setAccelerationX(float accelerationX)
{
    SDL_FPoint acc = accelerationComponent();
    acc.x = accelerationX;
    setComponent("acceleration", acc);
}

void Entity::setAccelerationY(float accelerationY)
{
    SDL_FPoint acc = accelerationComponent();
    acc.y = accelerationY;
    setComponent("acceleration", acc);
}

void Entity::setTexture(SDL_Texture *texture)
{
    texture_ = texture;
}

void Entity::setMovable(bool isMovable)
{
    setComponent("moveable", isMovable);
}

void Entity::setControllable(bool isControllable)
{
    setComponent("controllable", isControllable);
}

void Entity::setisAffectedByGravity(bool val)
{
    setComponent("affected_by_gravity", val);
}

void Entity::setDisabled(bool val)
{
    setComponent("disabled", val);
}

void Entity::setEnemy(bool val)
{
    setComponent("enemy", val);
}

void Entity::setJumping(bool val)
{
    setComponent("jumping", val);
}

void Entity::setReset(bool val)
{
    setComponent("reset", val);
}

void Entity::isPlatform(bool val)
{
    setComponent("platform", val);
}

void Entity::isCollidable(bool val)
{
    setComponent("collidable", val);
}

void Entity::setFrameColumnCount(int frameColumnCount)
{
    frameColumnCount_ = frameColumnCount;
}

void Entity::setFrameRowCount(int frameRowCount)
{
    frameRowCount_ = frameRowCount;
}

void Entity::setCurrentFrameRow(int currentFrameRow)
{
    currentFrameRow_ = currentFrameRow;
}

void Entity::setCurrentFrameColumn(int currentFrameColumn)
{
    currentFrameColumn_ = currentFrameColumn;
}

void Entity::setAnimationDelay(int animationDelay)
{
    animationDelay_ = animationDelay;
}

void Entity::setUpdateFunction(const std::function<void(Entity &)> &updateFunction)
{
    updateFunction_ = updateFunction;
}

void Entity::setScale(float scale)
{
    setComponent("scale", scale);
}

void Entity::setPathVectors(const std::vector<PathVector> &vectors)
{
    pathVectors_ = vectors;
    if (pathVectors_.empty())
    {
        nextPathVectorIndex_ = -1;
        pathVectorUpdatesRemaining_ = 0;
    }
    else
    {
        nextPathVectorIndex_ = 0;
        pathVectorUpdatesRemaining_ = 0;
    }
}

void Entity::setNextPathVectorIndex(int index)
{
    nextPathVectorIndex_ = index;
}

void Entity::setPathVectorUpdatesRemaining(int updates)
{
    pathVectorUpdatesRemaining_ = updates;
}

void Entity::setInputCommand(const InputCommand& command)
{
    inputCommand_ = command;
}

void Entity::update()
{
    if (updateFunction_)
    {
        updateFunction_(*this);
    }
}

void Entity::setComponent(const std::string& key, component::Value value)
{
    if (key == "position")
    {
        if (const auto* pos = std::get_if<SDL_FPoint>(&value))
        {
            SDL_FRect rect = boundsComponent();
            rect.x = pos->x;
            rect.y = pos->y;
            assignRaw("bounds", rect);
        }
        assignRaw(key, std::move(value));
        return;
    }

    if (key == "bounds")
    {
        if (const auto* rect = std::get_if<SDL_FRect>(&value))
        {
            assignRaw("position", SDL_FPoint{rect->x, rect->y});
        }
        assignRaw(key, std::move(value));
        return;
    }

    if (key == "name")
    {
        if (const auto* name = std::get_if<std::string>(&value))
        {
            name_ = *name;
        }
        assignRaw(key, std::move(value));
        return;
    }

    assignRaw(key, std::move(value));
}

bool Entity::hasComponent(const std::string& key) const
{
    return components_.find(key) != components_.end();
}

const component::Value* Entity::componentValue(const std::string& key) const
{
    auto it = components_.find(key);
    if (it == components_.end())
    {
        return nullptr;
    }
    return &it->second;
}

component::Value* Entity::componentValue(const std::string& key)
{
    auto it = components_.find(key);
    if (it == components_.end())
    {
        return nullptr;
    }
    return &it->second;
}

void Entity::removeComponent(const std::string& key)
{
    components_.erase(key);
}

void Entity::initializeComponentState(float x,
                                      float y,
                                      float width,
                                      float height,
                                      float velocityX,
                                      float velocityY,
                                      float accelerationX,
                                      float accelerationY,
                                      bool movable,
                                      bool controllable,
                                      bool enemy,
                                      bool platform,
                                      bool collidable,
                                      bool affectedByGravity,
                                      bool disabled,
                                      bool jumping,
                                      bool reset,
                                      float scale)
{
    assignRaw("name", name_);
    assignRaw("position", SDL_FPoint{x, y});
    assignRaw("bounds", SDL_FRect{x, y, width, height});
    assignRaw("velocity", SDL_FPoint{velocityX, velocityY});
    assignRaw("acceleration", SDL_FPoint{accelerationX, accelerationY});
    assignRaw("moveable", movable);
    assignRaw("controllable", controllable);
    assignRaw("enemy", enemy);
    assignRaw("platform", platform);
    assignRaw("collidable", collidable);
    assignRaw("disabled", disabled);
    assignRaw("jumping", jumping);
    assignRaw("reset", reset);
    assignRaw("affected_by_gravity", affectedByGravity);
    assignRaw("scale", scale);
}

SDL_FPoint Entity::positionComponent() const
{
    if (const auto* pos = component<SDL_FPoint>("position"))
    {
        return *pos;
    }
    if (const auto* rect = component<SDL_FRect>("bounds"))
    {
        return SDL_FPoint{rect->x, rect->y};
    }
    return SDL_FPoint{0.0f, 0.0f};
}

SDL_FRect Entity::boundsComponent() const
{
    if (const auto* rect = component<SDL_FRect>("bounds"))
    {
        return *rect;
    }
    SDL_FPoint pos = positionComponent();
    return SDL_FRect{pos.x, pos.y, 0.0f, 0.0f};
}

SDL_FPoint Entity::velocityComponent() const
{
    if (const auto* vel = component<SDL_FPoint>("velocity"))
    {
        return *vel;
    }
    return SDL_FPoint{0.0f, 0.0f};
}

SDL_FPoint Entity::accelerationComponent() const
{
    if (const auto* acc = component<SDL_FPoint>("acceleration"))
    {
        return *acc;
    }
    return SDL_FPoint{0.0f, 0.0f};
}

bool Entity::boolComponent(const std::string& key, bool defaultValue) const
{
    if (const auto* value = component<bool>(key))
    {
        return *value;
    }
    return defaultValue;
}

float Entity::floatComponent(const std::string& key, float defaultValue) const
{
    if (const auto* value = component<float>(key))
    {
        return *value;
    }
    return defaultValue;
}
