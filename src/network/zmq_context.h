#pragma once

#include <zmq.hpp>

class ZmqContext
{
public:
    ZmqContext();

    zmq::context_t& context();

private:
    zmq::context_t context_;
};

