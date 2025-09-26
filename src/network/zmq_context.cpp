#include "zmq_context.h"

ZmqContext::ZmqContext()
    : context_(1)
{
}

zmq::context_t& ZmqContext::context()
{
    return context_;
}

