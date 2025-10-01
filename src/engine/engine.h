#ifndef ENGINE_H
#define ENGINE_H

#include "render_system.h"
#include "simulation.h"
#include "../client/client_app.h"
#include "scaling.h"
#include "net_types.h"
#include "../network/peer_network.h"
#include "../network/dedicated_client.h"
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
    scaling::Controller scaler_; // Rendering scaling controller
    Simulation simulation_;
    RenderSystem renderSystem_;
    client::ClientApp clientApp_;
    net::ClientNetwork* clientNetwork_;
    PlayerId localPlayerId_{};
    Entity* localPlayer_ = nullptr;

    bool p2pEnabled_ = false;
    bool p2pStarted_ = false;
    net::PeerNetwork peerNetwork_;
    std::string p2pPublishBind_;
    std::vector<std::string> p2pPeerEndpoints_;
    net::DedicatedClient dedicatedClient_;
    bool dedicatedReady_ = false;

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
    void setDedicatedEndpoint(const std::string& endpoint);

    // Enable hybrid P2P mode: server controls environment; players are exchanged P2P
    bool enableP2P(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints);

    // Expose renderer for texture creation (read-only access)
    SDL_Renderer* getRenderer() const { return renderer_; }

    // Read-only access to entities for collision checks
    const std::vector<Entity>& getEntities() const { return simulation_.world().entities(); }
};

#endif
