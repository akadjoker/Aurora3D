#pragma once

#include "Aurora/UI/Element.h"
#include "Aurora/UI/Widgets/SidePanel.h"

namespace Aurora
{
namespace UI
{

class Panel;
class BottomPanel;

// Deterministic, non-draggable editor layout. It owns at most one left
// panel, one right panel, one bottom panel and one always-present centre
// panel. This class is the sole authority for their rectangles; the dock
// widgets only keep their expanded/collapsed state and request relayout.
class EditorWorkspace : public Element
{
public:
    EditorWorkspace(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void setRelativeRect(const IntRect& rect) override;
    virtual void removeChild(Element* child) override;

    SidePanel* addSidePanel(DockSide side, int expandedWidth, int id = -1,
                            const std::string& title = "",
                            SidePanelMode mode = SidePanelMode::Collapsible);
    BottomPanel* addBottomPanel(int expandedHeight, int id = -1,
                                const std::string& title = "");

    SidePanel* getLeftPanel() const { return mLeft; }
    SidePanel* getRightPanel() const { return mRight; }
    BottomPanel* getBottomPanel() const { return mBottom; }
    Panel* getCenterPanel() const { return mCenter; }

    // Refit the workspace itself to the Environment's Menu/Toolbar/
    // StatusBar-free area when it is a root child. For a nested workspace,
    // it simply fills its parent.
    void refreshWorkspaceRect();
    void relayout();

private:
    SidePanel* mLeft;
    SidePanel* mRight;
    BottomPanel* mBottom;
    Panel* mCenter;
    bool mRelayouting;
};

} // namespace UI
} // namespace Aurora
