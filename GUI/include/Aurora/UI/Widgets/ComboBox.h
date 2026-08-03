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

    // Re-lays-out the dropdown button to fit the new size - overridden
    // because a container like PropertyGrid resizes this widget after
    // creating it, and the button's position otherwise stays stuck at
    // wherever the construction-time width put it.
    virtual void setRelativeRect(const IntRect& rect) override;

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

    void setTextAlign(TextAlign align) { mTextAlign = align; }
    TextAlign getTextAlign() const { return mTextAlign; }

    bool isOpen() const { return mListBox != nullptr; }
    void openCloseMenu();

    static const int ListButtonId = -300;

private:
    void updateSelectedText();
    void sendSelectionChanged();
    void closeMenu();
    void layoutListButton();

    std::vector<std::string> mItems;
    int mSelected;
    int mMaxSelectionRows;
    Button* mListButton;
    ListBox* mListBox;

    bool mOpening = false;

    TextAlign mTextAlign = TextAlign::Left;
};

} // namespace UI
} // namespace Aurora
