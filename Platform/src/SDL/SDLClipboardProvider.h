#pragma once

#include "Aurora/UI/ClipboardProvider.h"

namespace Aurora
{
namespace Platform
{

class SDLClipboardProvider : public Aurora::UI::ClipboardProvider
{
public:
    virtual std::string getText() override;
    virtual void setText(const std::string& text) override;
};

} // namespace Platform
} // namespace Aurora
