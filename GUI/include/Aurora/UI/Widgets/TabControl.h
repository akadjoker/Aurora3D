#pragma once

#include "Aurora/UI/Element.h"
#include <vector>
#include <string>

namespace Aurora
{
namespace UI
{

 
class Tab : public Element
{
public:
    Tab(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;

    // Whether this tab shows a Qt-style "x" close button in its header.
    void setClosable(bool closable) { mClosable = closable; }
    bool isClosable() const { return mClosable; }

private:
    bool mClosable;
};

 
class TabControl : public Element
{
public:
    TabControl(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // closable defaults to false: fixed editor panels (Scene/Inspector/...)
    // typically shouldn't be closeable, only per-document tabs opt in.
    Tab* addTab(const std::string& text, int id = -1, bool closable = false);
    void removeTab(int index);
    void clear();

    int getTabCount() const { return static_cast<int>(mTabs.size()); }
    Tab* getTab(int index) const;

    bool setActiveTab(int index);
    bool setActiveTab(Tab* tab);
    int getActiveTab() const { return mActiveTab; }

    void setTabHeight(int height);
    int getTabHeight() const { return mTabHeight; }

private:
    int getTabAt(int x, int y) const;
    int getCloseButtonAt(int x, int y) const;
    IntRect calcTabPos() const;
    int calcTabWidth(const std::string& text, bool closable) const;

    std::vector<Tab*> mTabs;
    int mActiveTab;
    int mTabHeight;
    int mHoveredClose; // index of the tab whose close "x" the mouse is over, or -1
};

} // namespace UI
} // namespace Aurora
