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

class Element
{
public:
    Element(Environment* env, Element* parent, int id, const IntRect& rect);
    virtual ~Element();

    virtual void draw();
    virtual bool onEvent(const Event& event);

    void addChild(Element* child);
    void removeChild(Element* child);
    void removeAllChildren();

    void updateAbsolutePosition();

    virtual void setVisible(bool visible) { mVisible = visible; }
    bool isVisible() const { return mVisible; }

    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool isEnabled() const { return mEnabled; }

    void setId(int id) { mId = id; }
    int getId() const { return mId; }

    void setText(const std::string& text) { mText = text; }
    const std::string& getText() const { return mText; }

    void setSubElement(bool subElement) { mSubElement = subElement; }
    bool isSubElement() const { return mSubElement; }

    void setNotClipped(bool notClipped) { mNotClipped = notClipped; updateAbsolutePosition(); }
    bool isNotClipped() const { return mNotClipped; }

    void setRelativeRect(const IntRect& rect);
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

    Environment* mEnvironment;
    Element* mParent;
    std::vector<Element*> mChildren;

    IntRect mRelativeRect;
    IntRect mAbsoluteRect;
    IntRect mAbsoluteClippingRect;

    int mId;
    bool mVisible;
    bool mEnabled;
    bool mSubElement;
    bool mNotClipped;
    std::string mText;
};

} // namespace UI
} // namespace Aurora
