#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class Button;

class Toolbar : public Element
{
public:
    Toolbar(Environment* env, Element* parent, int id);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    Button* addButton(int id = -1, const std::string& text = "", bool pushButton = false);

    // A thin vertical divider after the last button added, to group related
    // buttons (e.g. New/Open/Save | Cut/Copy/Paste).
    void addSeparator();

private:
    int mButtonX;
    std::vector<int> mSeparatorX;
};

} // namespace UI
} // namespace Aurora
