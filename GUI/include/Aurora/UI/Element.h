#pragma once

#include "Aurora/UI/Event.h"
#include "Aurora/UI/Types.h"
#include <string>
#include <vector>

namespace Aurora
{
class BatchRenderer;

namespace UI
{

class Environment;

// Widget kind tag, set once by each widget's constructor via setType().
// Lets code identify a widget (e.g. Environment::bringChromeToFront(),
// event receivers) with a plain integer comparison + static_cast instead of
// dynamic_cast/RTTI - same tagged-type pattern Irrlicht's IGUIElement uses
// (EGUI_ELEMENT_TYPE + getType()).
enum class ElementType
{
    Generic,
    Button,
    StaticText,
    CheckBox,
    RadioButton,
    GroupBox,
    Window,
    ScrollBar,
    Slider,
    ProgressBar,
    Switch,
    DragFloat,
    VectorField,
    ColorField,
    ListBox,
    TreeView,
    PropertyGrid,
    ComboBox,
    TabControl,
    Tab,
    EditBox,
    FileOpenDialog,
    FileListView,
    Image,
    Toolbar,
    Menu,
    ContextMenu,
    Toast,
    SidePanel,
    MessageBox,
    Timeline,
    StatusBar,
    Panel,
    BottomPanel,
    EditorWorkspace,
    Timer,
    CircularDial,
};

class Element
{
public:
    Element(Environment* env, Element* parent, int id, const IntRect& rect);
    virtual ~Element();

    virtual void draw();
    virtual bool onEvent(const Event& event);
    virtual void update(float dt);

    // Virtual so Panel can auto-reapply its Layout whenever a child is
    // added/removed, instead of the caller having to remember to re-stack
    // things by hand after every change.
    virtual void addChild(Element* child);
    virtual void removeChild(Element* child);
    void removeAllChildren();

    void updateAbsolutePosition();

    virtual void setVisible(bool visible) { mVisible = visible; }
    bool isVisible() const { return mVisible; }

    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool isEnabled() const { return mEnabled; }

    void setId(int id) { mId = id; }
    int getId() const { return mId; }

    ElementType getType() const { return mType; }

    void setText(const std::string& text) { mText = text; }
    const std::string& getText() const { return mText; }

    // Tooltip text shown by Environment after the mouse hovers this element
    // for a short delay (see Environment::update()/drawAll()). Static per
    // element by default; a composite widget with several logical regions
    // under one Element (e.g. Timeline's per-row track names) overrides
    // getHintAt() instead to report something specific to the point hovered.
    void setHint(const std::string& hint) { mHint = hint; }
    const std::string& getHint() const { return mHint; }
    virtual std::string getHintAt(int /*absoluteX*/, int /*absoluteY*/) const { return mHint; }

    void setSubElement(bool subElement) { mSubElement = subElement; }
    bool isSubElement() const { return mSubElement; }

    void setNotClipped(bool notClipped) { mNotClipped = notClipped; updateAbsolutePosition(); }
    bool isNotClipped() const { return mNotClipped; }

    // Classic anchor system: which edges of this element stay a fixed
    // distance (the margin captured right here, from its rect at the
    // moment anchors are set) from the matching edge of its PARENT -
    // e.g. left+right anchored stretches this element to track the
    // parent's width, keeping both margins constant. Default: no anchors,
    // so nothing changes for the many widgets built with fixed pixel
    // layouts - this is opt-in per widget. Reflowed automatically whenever
    // the parent's own setRelativeRect() runs (see Element::setRelativeRect),
    // so e.g. a PropertyGrid anchored to fill its Window keeps fitting
    // after the window is resized/un-maximized/re-maximized, without the
    // Window needing an onResized() override at all.
    void setAnchors(bool left, bool top, bool right, bool bottom);
    bool hasAnchors() const { return mAnchorLeft || mAnchorTop || mAnchorRight || mAnchorBottom; }

    // Virtual so a composite widget (VectorField, ComboBox, ...) that lays
    // out internal child Elements based on its own size can re-layout them
    // when resized after construction - PropertyGrid resizes its editor
    // widgets through a base Element* pointer, so a non-virtual override
    // would never be called there.
    virtual void setRelativeRect(const IntRect& rect);
    const IntRect& getRelativeRect() const { return mRelativeRect; }
    const IntRect& getAbsoluteRect() const { return mAbsoluteRect; }
    const IntRect& getAbsoluteClippingRect() const { return mAbsoluteClippingRect; }

    Element* getParent() const { return mParent; }
    const std::vector<Element*>& getChildren() const { return mChildren; }

    void bringToFront(Element* child);
    void sendToBack(Element* child);

    Environment* getEnvironment() const { return mEnvironment; }

    bool isPointInside(int x, int y) const;

protected:
    // Sets the batch's soft-clip rect to this element's mAbsoluteClippingRect
    // (already intersected with the ancestor chain by updateAbsolutePosition).
    // Widgets call this at the top of their own draw() override, before any
    // Skin/Font draw call, so their own content clips to their visible area.
    void applyClip(BatchRenderer* batch) const;

    // Called once by each widget's constructor body with its own kind.
    void setType(ElementType type) { mType = type; }

    // Recomputes this element's rect from its stored anchor margins against
    // the (new) parent size, then applies it via setRelativeRect() - which
    // in turn reflows any of ITS OWN anchored children, cascading down the
    // tree. No-op if hasAnchors() is false.
    void reflowAnchors(int parentWidth, int parentHeight);

    Environment* mEnvironment;
    Element* mParent;
    std::vector<Element*> mChildren;

    IntRect mRelativeRect;
    IntRect mAbsoluteRect;
    IntRect mAbsoluteClippingRect;

    int mId;
    ElementType mType;
    bool mVisible;
    bool mEnabled;
    bool mSubElement;
    bool mNotClipped;
    std::string mText;
    std::string mHint;

    bool mAnchorLeft, mAnchorTop, mAnchorRight, mAnchorBottom;
    int mAnchorMarginLeft, mAnchorMarginTop, mAnchorMarginRight, mAnchorMarginBottom;
};

} // namespace UI
} // namespace Aurora
