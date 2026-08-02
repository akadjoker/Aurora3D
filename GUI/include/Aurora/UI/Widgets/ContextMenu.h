#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class ContextMenu : public Element
{
public:
    struct Item
    {
        std::string text;
        int commandId;
        bool enabled;
        bool checked;
        bool autoChecking;
        bool separator;
        int pos;      // vertical position (Y) for ContextMenu; overridden for horizontal Menu
        int width;    // item width
        int height;   // item height
        ContextMenu* subMenu;
    };

    ContextMenu(Environment* env, Element* parent, int id, const IntRect& rect,
                bool getFocus = true, bool allowFocus = true);
    virtual ~ContextMenu();

    // Add a menu item. Returns the item index.
    int addItem(const std::string& text, int commandId = -1,
                bool enabled = true, bool hasSubMenu = false,
                bool checked = false, bool autoChecking = false);

    int insertItem(int index, const std::string& text, int commandId = -1,
                   bool enabled = true, bool hasSubMenu = false,
                   bool checked = false, bool autoChecking = false);

    void addSeparator();

    int getItemCount() const { return static_cast<int>(mItems.size()); }

    const std::string& getItemText(int index) const;
    void setItemText(int index, const std::string& text);

    bool isItemEnabled(int index) const;
    void setItemEnabled(int index, bool enabled);

    bool isItemChecked(int index) const;
    void setItemChecked(int index, bool checked);

    bool isItemAutoChecking(int index) const;
    void setItemAutoChecking(int index, bool autoChecking);

    int getItemCommandId(int index) const;
    void setItemCommandId(int index, int commandId);

    ContextMenu* getSubMenu(int index) const;
    void setSubMenu(int index, ContextMenu* menu);

    int getSelectedItem() const { return mHighlighted; }

    void removeItem(int index);
    void removeAllItems();

    int findItemWithCommandId(int commandId, int startIndex = 0) const;

    // Behavior when the menu is closed due to focus loss.
    enum class CloseHandling
    {
        Hide = 0,
        Nothing = 1
    };

    void setCloseHandling(CloseHandling handling) { mCloseHandling = handling; }
    CloseHandling getCloseHandling() const { return mCloseHandling; }

    virtual void setVisible(bool visible) override;

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

protected:
    virtual void recalculateSize();
    virtual bool highlight(int x, int y, bool canOpenSubMenu);
    virtual int sendClick(int x, int y);

    virtual IntRect getItemRect(const Item& item, const IntRect& absolute) const;
    virtual IntRect getItemHighlightRect(const Item& item, const IntRect& absolute) const;

    bool hasOpenSubMenu() const;
    void closeAllSubMenus();
    bool isMyChild(Element* element) const;
    void notifyParentRecalculate();

    std::vector<Item> mItems;
    int mHighlighted;
    CloseHandling mCloseHandling;
    bool mAllowFocus;

private:
    void onItemClicked(int index);
};

} // namespace UI
} // namespace Aurora
