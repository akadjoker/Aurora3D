#include "Aurora/UI/Widgets/FileOpenDialog.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"
#include "Aurora/Texture.h"
#include <cctype>

namespace Aurora
{
namespace UI
{

namespace
{
    const float kIconLineThickness = 2.2f;

    bool hasImageExtension(const std::string& path)
    {
        size_t dot = path.find_last_of('.');
        if (dot == std::string::npos)
            return false;
        std::string ext = path.substr(dot + 1);
        for (char& c : ext)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        return ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "tga";
    }

    void drawListIcon(BatchRenderer* batch, const IntRect& rect, const Color& c)
    {
        batch->SetColor(c.r, c.g, c.b, c.a);
        float x = rect.x + rect.width * 0.22f;
        float w = rect.width * 0.56f;
        float dotSize = rect.width * 0.06f;
        for (int i = 0; i < 3; ++i)
        {
            float y = rect.y + rect.height * (0.3f + i * 0.2f);
            batch->DrawRect(x - dotSize * 2.2f, y - dotSize * 0.5f, dotSize, dotSize, true);
            batch->DrawThickLine(x, y, x + w, y, kIconLineThickness);
        }
    }

    void drawDetailsIcon(BatchRenderer* batch, const IntRect& rect, const Color& c)
    {
        batch->SetColor(c.r, c.g, c.b, c.a);
        float x0 = rect.x + rect.width * 0.2f;
        float x1 = rect.x + rect.width * 0.8f;
        float xm = rect.x + rect.width * 0.5f;
        float gap = rect.width * 0.08f;
        for (int i = 0; i < 3; ++i)
        {
            float y = rect.y + rect.height * (0.3f + i * 0.2f);
            batch->DrawThickLine(x0, y, xm - gap * 0.5f, y, kIconLineThickness);
            batch->DrawThickLine(xm + gap * 0.5f, y, x1, y, kIconLineThickness);
        }
    }

    void drawIconsIcon(BatchRenderer* batch, const IntRect& rect, const Color& c)
    {
        batch->SetColor(c.r, c.g, c.b, c.a);
        float cx = rect.x + rect.width * 0.5f;
        float cy = rect.y + rect.height * 0.5f;
        float s = rect.width * 0.2f;
        float gap = rect.width * 0.1f;
        for (int row = 0; row < 2; ++row)
        {
            for (int col = 0; col < 2; ++col)
            {
                float x = cx - s - gap * 0.5f + col * (s + gap);
                float y = cy - s - gap * 0.5f + row * (s + gap);
                batch->DrawRect(x, y, s, s, true);
            }
        }
    }

    // Plain function pointers for Button::setIconDraw — no std::function, no
    // captured state; userData is the Environment* so colors are pulled from
    // the live Skin on every draw instead of being baked in at setup time.
    Color pickIconColor(void* userData, bool pressed)
    {
        Environment* env = static_cast<Environment*>(userData);
        Skin* skin = env ? env->getSkin() : nullptr;
        if (!skin)
            return pressed ? Color(255, 255, 255, 255) : Color(60, 60, 60, 255);
        return pressed ? skin->getColor(DefaultColor::HighlightText) : skin->getColor(DefaultColor::ButtonText);
    }

    void drawListIconCb(BatchRenderer* b, const IntRect& r, bool pressed, bool, void* userData)
    {
        drawListIcon(b, r, pickIconColor(userData, pressed));
    }

    void drawDetailsIconCb(BatchRenderer* b, const IntRect& r, bool pressed, bool, void* userData)
    {
        drawDetailsIcon(b, r, pickIconColor(userData, pressed));
    }

    void drawIconsIconCb(BatchRenderer* b, const IntRect& r, bool pressed, bool, void* userData)
    {
        drawIconsIcon(b, r, pickIconColor(userData, pressed));
    }
}

FileOpenDialog::FileOpenDialog(Environment* env, Element* parent, int id, const IntRect& rect)
    : Window(env, parent, id, rect)
    , mOkButton(nullptr)
    , mCancelButton(nullptr)
    , mListViewButton(nullptr)
    , mDetailsViewButton(nullptr)
    , mIconsViewButton(nullptr)
    , mFileBox(nullptr)
    , mPathBox(nullptr)
    , mFolderMode(false)
    , mShowPreview(false)
    , mPreviewImage(nullptr)
    , mPreviewTexture(nullptr)
{
    setType(ElementType::FileOpenDialog);
    setResizable(true);

    IntRect placeholder(0, 0, 10, 10);

    mPathBox = mEnvironment->addEditBox(placeholder, this, -1, "", true);
    if (mPathBox)
        mPathBox->setSubElement(true);

    mListViewButton = mEnvironment->addButton(placeholder, this, -1, "");
    if (mListViewButton)
    {
        mListViewButton->setSubElement(true);
        mListViewButton->setPushButton(true);
        mListViewButton->setPressed(true);
        mListViewButton->setIconDraw(&drawListIconCb, mEnvironment);
    }

    mDetailsViewButton = mEnvironment->addButton(placeholder, this, -1, "");
    if (mDetailsViewButton)
    {
        mDetailsViewButton->setSubElement(true);
        mDetailsViewButton->setPushButton(true);
        mDetailsViewButton->setIconDraw(&drawDetailsIconCb, mEnvironment);
    }

    mIconsViewButton = mEnvironment->addButton(placeholder, this, -1, "");
    if (mIconsViewButton)
    {
        mIconsViewButton->setSubElement(true);
        mIconsViewButton->setPushButton(true);
        mIconsViewButton->setIconDraw(&drawIconsIconCb, mEnvironment);
    }

    mFileBox = mEnvironment->addFileListView(placeholder, this, -1);
    if (mFileBox)
        mFileBox->setSubElement(true);

    mOkButton = mEnvironment->addButton(placeholder, this, -1, "OK");
    if (mOkButton)
        mOkButton->setSubElement(true);

    mCancelButton = mEnvironment->addButton(placeholder, this, -1, "Cancel");
    if (mCancelButton)
        mCancelButton->setSubElement(true);

    relayout();
    fillListBox();
}

FileOpenDialog::~FileOpenDialog()
{
    clearPreview();
}

void FileOpenDialog::onResized()
{
    relayout();
}

void FileOpenDialog::setFolderMode(bool folderMode)
{
    if (mFolderMode == folderMode)
        return;
    mFolderMode = folderMode;
    fillListBox();
}

void FileOpenDialog::setShowPreview(bool show)
{
    if (mShowPreview == show)
        return;
    mShowPreview = show;

    if (mShowPreview && !mPreviewImage)
    {
        IntRect placeholder(0, 0, 10, 10);
        mPreviewImage = mEnvironment->addImage(placeholder, this, -1);
        if (mPreviewImage)
            mPreviewImage->setSubElement(true);
    }
    relayout();
}

void FileOpenDialog::clearPreview()
{
    if (mPreviewTexture)
    {
        mPreviewTexture->release();
        delete mPreviewTexture;
        mPreviewTexture = nullptr;
    }
    if (mPreviewImage)
        mPreviewImage->setTexture(0);
}

void FileOpenDialog::updatePreview(const std::string& filePath)
{
    if (!mShowPreview || !mPreviewImage)
        return;

    clearPreview();

    if (!hasImageExtension(filePath))
        return;

    Texture* tex = new Texture(filePath);
    if (tex->loadFromFile(filePath))
    {
        mPreviewTexture = tex;
        mPreviewImage->setTexture(tex->getHandle(), tex->getWidth(), tex->getHeight());
    }
    else
    {
        delete tex;
    }
}

void FileOpenDialog::relayout()
{
    IntRect client = getClientArea();

    const int margin = 8;
    const int buttonW = 80;
    const int viewButtonW = 64;
    const int buttonH = 24;
    const int pathH = 26;

    IntRect pathRect(client.x + margin, client.y + margin, client.width - margin * 2, pathH);
    if (mPathBox)
        mPathBox->setRelativeRect(pathRect);

    int viewRowY = pathRect.y + pathH + margin;
    if (mListViewButton)
        mListViewButton->setRelativeRect(IntRect(client.x + margin, viewRowY, viewButtonW, buttonH));
    if (mDetailsViewButton)
        mDetailsViewButton->setRelativeRect(IntRect(client.x + margin + viewButtonW + 4, viewRowY, viewButtonW, buttonH));
    if (mIconsViewButton)
        mIconsViewButton->setRelativeRect(IntRect(client.x + margin + (viewButtonW + 4) * 2, viewRowY, viewButtonW, buttonH));

    int bottomRowY = client.y + client.height - margin - buttonH;
    int listTop = viewRowY + buttonH + margin;
    int listBottom = bottomRowY - margin;
    int listHeight = Max(20, listBottom - listTop);

    int listWidth = client.width - margin * 2;
    int previewWidth = 0;
    if (mShowPreview)
    {
        previewWidth = Min(160, listWidth / 3);
        listWidth -= previewWidth + margin;
    }

    IntRect listRect(client.x + margin, listTop, listWidth, listHeight);
    if (mFileBox)
    {
        mFileBox->setRelativeRect(listRect);
        mFileBox->refreshLayout();
    }

    if (mShowPreview && mPreviewImage)
    {
        IntRect previewRect(client.x + margin + listWidth + margin, listTop, previewWidth, listHeight);
        mPreviewImage->setRelativeRect(previewRect);
    }

    if (mOkButton)
        mOkButton->setRelativeRect(IntRect(client.x + client.width - margin - buttonW * 2 - margin, bottomRowY, buttonW, buttonH));
    if (mCancelButton)
        mCancelButton->setRelativeRect(IntRect(client.x + client.width - margin - buttonW, bottomRowY, buttonW, buttonH));
}

void FileOpenDialog::fillListBox()
{
    if (!mFileBox)
        return;

    FileSystem& fs = FileSystem::getSingleton();
    std::string cwd = fs.getWorkingDirectory();
    if (mPathBox)
        mPathBox->setText(cwd);

    std::vector<FileSystem::DirEntry> raw = fs.listDirectory(cwd);

    std::vector<FileListView::FileEntry> entries;
    entries.reserve(raw.size() + 1);

    if (!cwd.empty() && cwd != "/")
    {
        FileListView::FileEntry up;
        up.name = "..";
        up.fullPath = cwd + "/..";
        up.isDirectory = true;
        up.size = 0;
        up.modifiedTime = 0;
        entries.push_back(up);
    }

    for (const FileSystem::DirEntry& e : raw)
    {
        // Folder-picker mode: files can't be picked anyway, so don't list
        // them at all — matches the usual OS folder-browser behaviour.
        if (mFolderMode && !e.isDirectory)
            continue;

        FileListView::FileEntry fe;
        fe.name = e.name;
        fe.fullPath = cwd + "/" + e.name;
        fe.isDirectory = e.isDirectory;
        fe.size = e.size;
        fe.modifiedTime = e.modifiedTime;
        entries.push_back(fe);
    }

    mFileBox->setEntries(std::move(entries));

    mFileName.clear();
    mFileDirectory = cwd;
    clearPreview();
}

void FileOpenDialog::navigateInto(const std::string& dirFullPath)
{
    if (FileSystem::getSingleton().setWorkingDirectory(dirFullPath))
        fillListBox();
}

void FileOpenDialog::sendSelected(EventType type)
{
    Event evt;
    evt.type = type;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

void FileOpenDialog::sendCancel()
{
    sendSelected(EventType::FileDialogCancelled);
}

bool FileOpenDialog::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ButtonClicked:
            if (event.caller == mOkButton)
            {
                if (mFolderMode)
                {
                    if (!mFileDirectory.empty())
                    {
                        sendSelected(EventType::DirectorySelected);
                        setVisible(false);
                    }
                }
                else if (!mFileName.empty())
                {
                    sendSelected(EventType::FileSelected);
                    setVisible(false);
                }
                else if (!mFileDirectory.empty())
                {
                    sendSelected(EventType::DirectorySelected);
                }
                return true;
            }
            if (event.caller == mCancelButton)
            {
                sendCancel();
                setVisible(false);
                return true;
            }
            if (event.caller == mListViewButton || event.caller == mDetailsViewButton ||
                event.caller == mIconsViewButton)
            {
                mListViewButton->setPressed(event.caller == mListViewButton);
                mDetailsViewButton->setPressed(event.caller == mDetailsViewButton);
                mIconsViewButton->setPressed(event.caller == mIconsViewButton);

                if (event.caller == mListViewButton)
                    mFileBox->setViewMode(FileListView::ViewMode::List);
                else if (event.caller == mDetailsViewButton)
                    mFileBox->setViewMode(FileListView::ViewMode::Details);
                else
                    mFileBox->setViewMode(FileListView::ViewMode::Icons);
                return true;
            }
            break;

        case EventType::ListBoxChanged:
            if (event.caller == mFileBox)
            {
                const FileListView::FileEntry* e = mFileBox->getEntry(mFileBox->getSelected());
                if (e)
                {
                    if (e->name == "..")
                    {
                        navigateInto(e->fullPath);
                    }
                    else if (e->isDirectory)
                    {
                        mFileDirectory = e->fullPath;
                        mFileName.clear();
                        if (mPathBox)
                            mPathBox->setText(mFileDirectory);
                        clearPreview();
                    }
                    else if (!mFolderMode)
                    {
                        mFileName = e->fullPath;
                        mFileDirectory.clear();
                        if (mPathBox)
                            mPathBox->setText(mFileName);
                        updatePreview(mFileName);
                    }
                }
                return true;
            }
            break;

        case EventType::ListBoxSelectedAgain:
            if (event.caller == mFileBox)
            {
                const FileListView::FileEntry* e = mFileBox->getEntry(mFileBox->getSelected());
                if (e)
                {
                    if (e->isDirectory)
                    {
                        navigateInto(e->fullPath);
                    }
                    else if (!mFolderMode)
                    {
                        mFileName = e->fullPath;
                        sendSelected(EventType::FileSelected);
                        setVisible(false);
                    }
                }
                return true;
            }
            break;

        case EventType::MouseWheel:
            if (mFileBox)
                return mFileBox->onEvent(event);
            break;

        case EventType::EditBoxEnter:
            if (event.caller == mPathBox)
            {
                navigateInto(mPathBox->getText());
                return true;
            }
            break;

        default:
            break;
    }

    return Window::onEvent(event);
}

} // namespace UI
} // namespace Aurora
