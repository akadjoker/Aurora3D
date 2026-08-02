#pragma once

#include "Aurora/UI/Widgets/ContextMenu.h"

namespace Aurora
{
namespace UI
{

//! Horizontal menu bar item (File / Edit / View ...).
class Menu : public ContextMenu
{
public:
    Menu(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

protected:
    virtual void recalculateSize() override;
    virtual IntRect getItemRect(const Item& item, const IntRect& absolute) const override;
    virtual IntRect getItemHighlightRect(const Item& item, const IntRect& absolute) const override;
};

} // namespace UI
} // namespace Aurora
