#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class ScrollBar;
class Switch;
class DragFloat;
class EditBox;
class ComboBox;
class VectorField;
class ColorField;

// Unity/Qt-style inspector: one row per property, label on the left, the
// right widget for the value on the right (Switch for bool, DragFloat for
// float/int, EditBox for string, ComboBox for enum) - built entirely from
// widgets this module already has, same as a real editor's property panel
// would be. Vec2/Vec3/Vec4 rows are the exception: a VectorField needs
// real room per component (X/Y/Z/W, each its own DragFloat), so those rows
// are twice as tall, with the name on its own line above and the
// VectorField spanning the row's *full* width below - cramming 3-4
// DragFloats into the narrow value column read as a confusing, squeezed
// mess (this is what the first version did).
//
// Property identity is an opaque int handle (same soft-delete-keeps-
// handles-stable convention as TreeView), with an optional userData
// pointer to map a row back to the app's own object/field.
//
// Fires PropertyChanged whenever any row's editor changes; the app reads
// getLastChangedProperty() to know which one, same role as
// ContextMenu::getSelectedItem()/TreeView::getLastMovedItem().
class PropertyGrid : public Element
{
public:
    enum class PropertyType
    {
        Bool,
        Float,
        Int,
        String,
        Enum,
        Vec2,
        Vec3,
        Vec4,
        Color,
    };

    PropertyGrid(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    int addBool(const std::string& name, bool value = false, void* userData = nullptr);
    int addFloat(const std::string& name, float value = 0.0f, void* userData = nullptr);
    int addFloatRange(const std::string& name, float value, float min, float max, void* userData = nullptr);
    int addInt(const std::string& name, int value = 0, void* userData = nullptr);
    int addString(const std::string& name, const std::string& value = "", void* userData = nullptr);
    int addEnum(const std::string& name, const std::vector<std::string>& options,
                int selected = 0, void* userData = nullptr);
    int addVec2(const std::string& name, const Vec2& value = Vec2(0.0f, 0.0f), void* userData = nullptr);
    int addVec3(const std::string& name, const Vec3& value = Vec3(0.0f, 0.0f, 0.0f), void* userData = nullptr);
    int addVec4(const std::string& name, const Vec4& value = Vec4(0.0f, 0.0f, 0.0f, 0.0f), void* userData = nullptr);
    int addColor(const std::string& name, const Color& value = Color(), bool useAlpha = true,
                void* userData = nullptr);

    void removeProperty(int handle);
    void clear();

    bool isValidProperty(int handle) const;
    PropertyType getPropertyType(int handle) const;
    const std::string& getPropertyName(int handle) const;

    bool getBool(int handle) const;
    float getFloat(int handle) const;
    int getInt(int handle) const;
    std::string getString(int handle) const;
    int getEnumSelected(int handle) const;
    Vec2 getVec2(int handle) const;
    Vec3 getVec3(int handle) const;
    Vec4 getVec4(int handle) const;
    Color getColor(int handle) const;

    void setUserData(int handle, void* userData);
    void* getUserData(int handle) const;

    // Handle of the row whose editor most recently fired a change, for an
    // app to query after receiving PropertyChanged.
    int getLastChangedProperty() const { return mLastChanged; }

    void setLabelWidth(int width) { mLabelWidth = width; relayout(); }
    int getLabelWidth() const { return mLabelWidth; }

private:
    struct Row
    {
        std::string name;
        PropertyType type;
        Element* editor = nullptr; // the single value-editor widget for this row (VectorField for vector types)
        void* userData = nullptr;
        bool alive = true;
    };

    int addRow(const std::string& name, PropertyType type, void* userData);
    int addVectorRow(const std::string& name, PropertyType type, int componentCount, void* userData);
    void relayout();
    void notifyChanged(int handle);
    int findRowByEditor(Element* editor) const;

    std::vector<Row> mRows;
    int mRowHeight;
    int mLabelWidth;
    ScrollBar* mScrollBar;
    int mLastChanged;
};

} // namespace UI
} // namespace Aurora
