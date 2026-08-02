#pragma once

#include "Aurora/UI/Widgets/Window.h"
#include "Aurora/UI/Widgets/FileListView.h"
#include "Aurora/UI/Widgets/Image.h"
#include <string>

namespace Aurora
{
class Texture;

namespace UI
{

class Button;
class EditBox;

class FileOpenDialog : public Window
{
public:
    FileOpenDialog(Environment* env, Element* parent, int id, const IntRect& rect);
    virtual ~FileOpenDialog();

    virtual bool onEvent(const Event& event) override;

    const std::string& getFileName() const { return mFileName; }
    const std::string& getDirectoryName() const { return mFileDirectory; }

    // Folder-picker mode: file entries in the list can't be picked (clicking
    // one is a no-op), and OK confirms whatever directory is being browsed
    // and closes the dialog (the normal Open-file OK doesn't close on a
    // directory-only pick, since browsing into it is the expected action).
    void setFolderMode(bool folderMode);
    bool isFolderMode() const { return mFolderMode; }

    // Adds a live thumbnail preview panel (loads the selected file as a
    // texture when its extension looks like an image). The dialog owns the
    // Aurora::Texture it loads and releases/deletes it whenever the
    // selection changes or the dialog is destroyed.
    void setShowPreview(bool show);
    bool isShowingPreview() const { return mShowPreview; }

protected:
    virtual void onResized() override;

private:
    void relayout();
    void fillListBox();
    void navigateInto(const std::string& dirFullPath);
    void sendSelected(EventType type);
    void sendCancel();
    void updatePreview(const std::string& filePath);
    void clearPreview();

    std::string mFileName;
    std::string mFileDirectory;

    Button* mOkButton;
    Button* mCancelButton;
    Button* mListViewButton;
    Button* mDetailsViewButton;
    Button* mIconsViewButton;
    FileListView* mFileBox;
    EditBox* mPathBox;
    bool mFolderMode;

    bool mShowPreview;
    Image* mPreviewImage;
    Texture* mPreviewTexture;
};

} // namespace UI
} // namespace Aurora
