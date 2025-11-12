#ifndef ENGINE_H
#define ENGINE_H

#include "render_system.h"
#include "simulation.h"
#include "camera.h"
#include "../client/client_app.h"
#include "scaling.h"
#include "net_types.h"
#include "event_manager.h"
#include "time/timeline.h"
#include "../input.h"
#include "../input_handler.h"
#include "../network/client_network.h"
#include "../network/peer_network.h"
#include "../game/scene_factory.h"
#include <utility>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include <iostream>
#include <functional>
#include <vector>

namespace net { class ClientNetwork; }

class Engine
{
private:
    SDL_Window *window_;
    SDL_Renderer *renderer_;
    scaling::Controller scaler_;
    Simulation simulation_;
    RenderSystem renderSystem_;
    client::ClientApp clientApp_;
    Camera camera;
    net::ClientNetwork* clientNetwork_;
    PlayerId localPlayerId_{};
    Entity* localPlayer_ = nullptr;

    bool p2pEnabled_ = false;
    net::PeerNetwork peerNetwork_;
    std::string p2pPublishBind_;
    std::vector<std::string> p2pPeerEndpoints_;

    std::vector<std::function<void(Uint64)>> updateCallbacks_;

public:
    Engine();
    ~Engine();

    bool init(const char* title, int width, int height);
    void run();
    void cleanup();

    Entity* addEntity(const Entity &entity);
    Simulation& simulation() { return simulation_; }
    const Simulation& simulation() const { return simulation_; }

    void setClientNetwork(net::ClientNetwork* network, PlayerId playerId);
    void setLocalPlayer(Entity* entity, PlayerId playerId);
    PlayerId localPlayerId() const { return localPlayerId_; }

    void enableP2P(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints);

    SDL_Renderer* getRenderer() const { return renderer_; }
    
    void addUpdateCallback(std::function<void(Uint64)> callback);
    net::PeerNetwork* getP2PNetwork();

    const std::vector<Entity>& getEntities() const { return simulation_.world().entities(); }
};

#endif
