#include <zmq_addon.hpp>
#include <iostream>
#include <string>
#include <map>
#include <sstream>
#include <vector>

const std::string DISCOVERY_PORT = "5550";

// Helper to split a string by a delimiter
std::vector<std::string> split(const std::string& s, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }
    // Handle case where the string has no delimiter
    if (tokens.empty() && !s.empty()) {
        tokens.push_back(s);
    }
    return tokens;
}

// Helper to serialize the client map into a string
// Format: "id1:addr1,id2:addr2,..."
std::string serialize_roster(const std::map<int, std::string>& clients) {
    if (clients.empty()) {
        return "EMPTY";
    }

    std::stringstream ss;
    for (auto const& [id, addr] : clients) {
        ss << id << ":" << addr << ",";
    }
    std::string result = ss.str();
    // Remove trailing comma
    return result.substr(0, result.length() - 1);
}

int main() {
    zmq::context_t context(1);
    zmq::socket_t socket(context, zmq::socket_type::rep);

    std::string bind_address = "tcp://*:" + DISCOVERY_PORT;
    std::cout << "Discovery Server starting..." << std::endl;
    std::cout << "Binding to " << bind_address << std::endl;
    socket.bind(bind_address);

    std::map<int, std::string> clients;
    int next_client_id = 1;

    while (true) {
        zmq::message_t request;
        auto result = socket.recv(request, zmq::recv_flags::none);
        if (!result) {
            std::cerr << "Error receiving message" << std::endl;
            continue;
        }

        std::string request_str = request.to_string();

        std::string response_str;
        
        auto parts = split(request_str, ' ');
        if (parts.empty()) {
            response_str = "ERROR empty_command";
            std::cerr << "Received empty command." << std::endl;
            continue;
        }

        std::string command = parts[0];
        

        if (command == "REGISTER" && parts.size() == 2) {
            std::string client_addr = parts[1];
            int assigned_id = next_client_id++;
            clients[assigned_id] = client_addr;

            std::cout << "Registered client " << assigned_id << " at " << client_addr << std::endl;

            // Respond with the assigned ID and the full current roster
            response_str = "ID " + std::to_string(assigned_id) + " ROSTER " + serialize_roster(clients);

        } else if (command == "GET_ROSTER") {
            // Respond with just the roster
            response_str = "ROSTER " + serialize_roster(clients);

        } else if (command == "UNREGISTER" && parts.size() == 2) {
            try {
                int client_id_to_remove = std::stoi(parts[1]);
                if (clients.erase(client_id_to_remove)) {
                    std::cout << "Unregistered client " << client_id_to_remove << std::endl;
                    response_str = "OK";
                } else {
                    response_str = "ERROR client_not_found";
                }
            } catch (const std::invalid_argument& e) {
                response_str = "ERROR invalid_id";
            }
        }
        else {
            response_str = "ERROR unknown_command";
            std::cerr << "Received unknown or malformed command: " << request_str << std::endl;
        }

        zmq::message_t reply(response_str.begin(), response_str.end());
        socket.send(reply, zmq::send_flags::none);
        // std::cout << "Sent reply: " << response_str << std::endl;
    }

    return 0;
}