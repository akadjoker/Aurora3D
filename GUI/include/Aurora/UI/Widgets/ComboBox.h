#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class Button;
class ListBox;

class ComboBox : public Element
{
public:
    ComboBox(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    int addItem(const std::string& text);
    void removeItem(int index);
    void clear();

    int getItemCount() const { return static_cast<int>(mItems.size()); }
    const std::string& getItem(int index) const;
    const std::string& getText() const { return getItem(mSelected); }

    int getSelected() const { return mSelected; }
    void setSelected(int index);

    void setMaxSelectionRows(int rows) { mMaxSelectionRows = rows; }
    int getMaxSelectionRows() const { return mMaxSelectionRows; }

    bool isOpen() const { return mListBox != nullptr; }
    void openCloseMenu();

    static const int ListButtonId = -300;

private:
    void updateSelectedText();
    void sendSelectionChanged();
    void closeMenu();

    std::vector<std::string> mItems;
    int mSelected;
    int mMaxSelectionRows;
    Button* mListButton;
    ListBox* mListBox;

    // True only while openCloseMenu() is inside its own
    // mEnvironment->setFocus(mListBox) call. Focusing the new listbox
    // fires ElementFocusLost on whatever had focus before (the dropdown
    // button, or this ComboBox) - that event bubbles back into
    // onEvent(ElementFocusLost) below, which would otherwise see mListBox
    // already set and immediately closeMenu() it (deleting the very object
    // setFocus() is about to finish focusing - a use-after-free). This
    // guard is the difference between "focus left because we just opened
    // the dropdown" (ignore) and "focus left because the user clicked/
    // tabbed away" (really close it).
    bool mOpening = false;
};

} // namespace UI
} // namespace Aurora
