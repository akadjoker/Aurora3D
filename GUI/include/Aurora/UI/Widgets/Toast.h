#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

enum class ToastSeverity
{
    Info,
    Success,
    Warning,
    Error,
};

// A small, self-dismissing notification ("Saved!", "Connection lost", ...) -
// stacks with other active toasts (newest at the bottom, pushing older ones
// up) in the bottom-right corner, and fades out over its last half-second
// before removing itself. Created and owned by Environment::showToast() -
// not meant to be constructed directly, since Environment manages the
// stack's lifetime/positions.
class Toast : public Element
{
public:
    Toast(Environment* env, Element* parent, const IntRect& rect,
          const std::string& text, ToastSeverity severity, float duration);

    virtual void draw() override;

    // Counts down toward removal - called once per frame by
    // Environment::update(). Returns false once its time is up (the
    // caller is expected to remove/delete it then).
    bool tick(float dt);

    ToastSeverity getSeverity() const { return mSeverity; }

private:
    ToastSeverity mSeverity;
    float mRemaining;
    float mDuration;
};

} // namespace UI
} // namespace Aurora
