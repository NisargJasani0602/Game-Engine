#include "client_app.h"
#include "../engine/engine.h"
#include "../game/scene_factory.h"
#include "../input_handler.h"
#include "../network/client_network.h"

#include <iostream>
#include <string>
#include <vector>
#include <map>

int main(int argc, char** argv)
{
    bool p2p_mode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--p2p") {
            p2p_mode = true;
            break;
        }
    }

    if (p2p_mode) {
        std::cout << "Client starting in P2P mode." << std::endl;
    } else {
        std::cout << "Client starting in Client-Server mode." << std::endl;
    }

    Engine engine;
    if (!engine.init("Client", 1200, 800))
    {
        std::cerr << "Failed to init engine" << std::endl;
        return 1;
    }

    net::ClientNetwork network;

    std::string gameServerCmdAddr, gameServerSnapAddr;
    std::map<int, std::string> roster;
    std::string p2p_publish_addr = "";

    if (p2p_mode) {
        // In P2P mode, we must first bind our publish socket to get the real port from the OS
        // before we can register it with the discovery server.
        net::PeerNetwork temp_p2p_network;
        if (temp_p2p_network.start("tcp://*:0", {})) {
            p2p_publish_addr = temp_p2p_network.getPublishEndpoint();
            std::cout << "[P2P] Bound to ephemeral port: " << p2p_publish_addr << std::endl;
        }
        // We will restart the peer network properly inside the engine later.
        temp_p2p_network.stop();
    }

    if (!network.discoverAndRegister("tcp://localhost:5550", p2p_mode ? p2p_publish_addr : "none", gameServerCmdAddr, gameServerSnapAddr, roster)) {
        std::cerr << "Failed to connect to discovery server." << std::endl;
        return 1;
    }

    PlayerId playerId = network.connect(gameServerCmdAddr, gameServerSnapAddr);
    if (playerId.value == 0)
    {
        std::cerr << "Failed to register with server" << std::endl;
        return 1;
    }
    engine.setClientNetwork(&network, playerId);

    if (p2p_mode) {
        std::vector<std::string> peer_endpoints;
        for (const auto& [id, addr] : roster) {
            // Find our own address in the roster using the ID from the discovery server
            if (id != network.discoveryId() && addr != "none") {
                peer_endpoints.push_back(addr);
            }
        }
        // Use the actual address we bound to earlier
        engine.enableP2P(p2p_publish_addr, peer_endpoints);
    }

    if (Entity* player = scene::populateClientScene(engine.simulation(), engine.getRenderer()))
    {
        input_handler::setControlledEntity(player);
        engine.setLocalPlayer(player, playerId);
    }

    // Add a polling mechanism to the engine's update loop
    Uint64 lastPollTime = 0;
    const Uint64 pollInterval = 500; // 500 milliseconds

    engine.addUpdateCallback([&](Uint64 currentTime) {
        if (p2p_mode && (currentTime > lastPollTime + pollInterval)) {
            lastPollTime = currentTime;
            std::vector<std::string> newPeers;
            if (network.pollRosterUpdate(newPeers)) {
                if (!newPeers.empty()) {
                    net::PeerNetwork* p2p_net = engine.getP2PNetwork();
                    if (p2p_net) {
                        for (const auto& peer_addr : newPeers) {
                            p2p_net->addPeer(peer_addr);
                        }
                    }
                }
            }
        }
    });

    engine.run();
    network.disconnect();
    engine.cleanup();
    return 0;
}
