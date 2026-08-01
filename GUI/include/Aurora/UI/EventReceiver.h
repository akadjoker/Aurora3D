#pragma once

#include "Aurora/UI/Event.h"

namespace Aurora
{
namespace UI
{

class EventReceiver
{
public:
    virtual ~EventReceiver() {}
    virtual bool onEvent(const Event& event) = 0;
};

} // namespace UI
} // namespace Aurora
