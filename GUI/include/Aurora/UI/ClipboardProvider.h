#pragma once

#include <string>

namespace Aurora
{
namespace UI
{

// Lets EditBox do copy/cut/paste without AuroraUI depending on SDL/Platform
// (see the GUI golden rules) — the app wires a concrete backend in (e.g. an
// SDL-backed one from AuroraPlatform) via Environment::setClipboardProvider.
class ClipboardProvider
{
public:
    virtual ~ClipboardProvider() {}
    virtual std::string getText() = 0;
    virtual void setText(const std::string& text) = 0;
};

} // namespace UI
} // namespace Aurora
