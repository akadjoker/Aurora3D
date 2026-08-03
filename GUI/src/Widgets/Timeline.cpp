#include "Aurora/UI/Widgets/Timeline.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <cstdio>

namespace Aurora
{
namespace UI
{

namespace
{
int iabs(int v) { return v < 0 ? -v : v; }

// Blender/Godot-style track name truncation: shorten with a trailing
// "..." instead of just clipping mid-glyph, so long bone/sprite names
// always end cleanly rather than getting chopped off raggedly.
std::string truncateToWidth(Font* font, BatchRenderer* batch, const std::string& text, int maxWidth, int fontSize)
{
    if (!font || font->getTextWidth(batch, text, fontSize) <= maxWidth)
        return text;

    const std::string ellipsis = "...";
    for (size_t len = text.size(); len > 0; --len)
    {
        std::string candidate = text.substr(0, len) + ellipsis;
        if (font->getTextWidth(batch, candidate, fontSize) <= maxWidth)
            return candidate;
    }
    return ellipsis;
}
}

Timeline::Timeline(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mDuration(1.0f)
    , mTime(0.0f)
    , mDragging(false)
{
    setType(ElementType::Timeline);
}

void Timeline::setDuration(float seconds)
{
    mDuration = Max(seconds, 0.0f);
    mTime = Clamp(mTime, 0.0f, mDuration);
}

void Timeline::setTime(float seconds)
{
    mTime = Clamp(seconds, 0.0f, mDuration);
}

Timeline::Track& Timeline::addTrack(const std::string& name)
{
    mTracks.emplace_back(name);
    return mTracks.back();
}

size_t Timeline::addTrackAndGetIndex(const std::string &name)
{
    mTracks.emplace_back(name);
    return mTracks.size() - 1;
}

void Timeline::clearTracks()
{
    mTracks.clear();
}

void Timeline::setTrackName(size_t index, const std::string &name)
{
    if (index < mTracks.size())
        mTracks[index].mName = name;
}

void Timeline::setTrackKeyframes(size_t index, const std::vector<float> &times)
{
    if (index < mTracks.size())
        mTracks[index].setKeyframes(times);
}

void Timeline::clearTrackKeyframes(size_t index)
{
    if (index < mTracks.size())
        mTracks[index].clearKeyframes();
}

void Timeline::removeTrack(size_t index)
{
    if (index < mTracks.size())
        mTracks.erase(mTracks.begin() + index);
}

void Timeline::setTrackKeyframe(size_t trackIndex, size_t keyIndex, float time)
{
    if (trackIndex < mTracks.size())
        mTracks[trackIndex].setKeyframeTime(keyIndex, time);
}

void Timeline::removeTrackKeyframe(size_t trackIndex, size_t keyIndex)
{
    if (trackIndex < mTracks.size())
        mTracks[trackIndex].removeKeyframe(keyIndex);
}

float Timeline::getTrackKeyframeTime(size_t trackIndex, size_t keyIndex) const
{
    if (trackIndex < mTracks.size())
        return mTracks[trackIndex].getKeyframeTime(keyIndex);
    return 0.0f;
}

size_t Timeline::getTrackKeyframeCount(size_t trackIndex) const
{
    if (trackIndex < mTracks.size())
        return mTracks[trackIndex].getKeyframeCount();
    return 0;
}

size_t Timeline::addTrackKeyframe(size_t trackIndex, float time)
{
    if (trackIndex < mTracks.size())
    {
        mTracks[trackIndex].addKeyframe(time);
        return mTracks[trackIndex].getKeyframeCount() - 1;
    }
    return 0;
}

int Timeline::timeToX(float t) const
{
    int areaW = Max(0, mRelativeRect.width - kLabelWidth - 2 * kLanePadding);
    float frac = mDuration > 0.0f ? Clamp(t / mDuration, 0.0f, 1.0f) : 0.0f;
    return rectLeft(mAbsoluteRect) + kLabelWidth + kLanePadding + static_cast<int>(frac * static_cast<float>(areaW));
}

float Timeline::xToTime(int absoluteX) const
{
    int areaW = Max(0, mRelativeRect.width - kLabelWidth - 2 * kLanePadding);
    if (areaW <= 0 || mDuration <= 0.0f)
        return 0.0f;
    int local = absoluteX - rectLeft(mAbsoluteRect) - kLabelWidth - kLanePadding;
    float frac = Clamp(static_cast<float>(local) / static_cast<float>(areaW), 0.0f, 1.0f);
    return frac * mDuration;
}

void Timeline::scrubTo(int absoluteMouseX)
{
    float t = xToTime(absoluteMouseX);

    // Snap to a nearby keyframe (within a few screen pixels) in any track -
    // makes it easy to land exactly on one instead of fighting sub-pixel drag precision.
    const int snapPx = 6;
    int bestDist = snapPx + 1;
    float bestTime = t;
    for (const Track& track : mTracks)
    {
        for (float kt : track.getKeyTimes())
        {
            int dist = iabs(timeToX(kt) - absoluteMouseX);
            if (dist < bestDist)
            {
                bestDist = dist;
                bestTime = kt;
            }
        }
    }
    if (bestDist <= snapPx)
        t = bestTime;

    mTime = Clamp(t, 0.0f, mDuration);

    Event evt;
    evt.type = EventType::TimelineChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

std::string Timeline::getHintAt(int absoluteX, int absoluteY) const
{
    if (absoluteX < rectLeft(mAbsoluteRect) || absoluteX >= rectLeft(mAbsoluteRect) + kLabelWidth)
        return mHint;

    int localY = absoluteY - rectTop(mAbsoluteRect) - kRulerHeight;
    if (localY < 0)
        return mHint;

    size_t row = static_cast<size_t>(localY / kTrackHeight);
    if (row >= mTracks.size())
        return mHint;

    return mTracks[row].getName();
}

bool Timeline::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                mDragging = true;
                scrubTo(event.mouseX);
            }
            return true;

        case EventType::MouseMoved:
            if (mDragging)
                scrubTo(event.mouseX);
            return true;

        case EventType::MouseReleased:
        case EventType::ElementFocusLost:
            mDragging = false;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void Timeline::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    Font* font = skin->getFont();
    const int fontSize = 12;
    const int totalHeight = kRulerHeight + static_cast<int>(mTracks.size()) * kTrackHeight;
    const int laneX = rectLeft(mAbsoluteRect) + kLabelWidth;
    const int laneW = Max(0, mAbsoluteRect.width - kLabelWidth);
    const int usableX = laneX + kLanePadding;
    const int usableW = Max(0, laneW - 2 * kLanePadding);
    const int tracksBottom = rectTop(mAbsoluteRect) + totalHeight;

    // Left panel (track names - bones, sprites, whatever the caller's
    // tracks represent) spans the full height, visually separate from the
    // lane area to its right - a plain, neutral background on purpose, so
    // the (livelier) timeline itself reads as the distinct "colored" part.
    IntRect nameColumnRect(rectLeft(mAbsoluteRect), rectTop(mAbsoluteRect), kLabelWidth, totalHeight);
    skin->draw2DRectangle(skin->getColor(DefaultColor::Window), nameColumnRect, &mAbsoluteClippingRect);

    // Ruler strip, usable lane side only: a saturated accent header so it clearly
    // reads as "this belongs to the timeline", not floating text.
    IntRect rulerRect(usableX, rectTop(mAbsoluteRect), usableW, kRulerHeight);
    IntRect rulerRectFill(usableX-6, rectTop(mAbsoluteRect), usableW+30, kRulerHeight);
    Color rulerColor = skin->getColor(DefaultColor::ActiveCaption);
    skin->draw2DRectangle(rulerColor, rulerRectFill, &mAbsoluteClippingRect);

    const int kTickCount = 5;
    Color tickColor = skin->getColor(DefaultColor::ActiveCaptionText);
    batch->SetColor(tickColor.r, tickColor.g, tickColor.b, tickColor.a);
    for (int i = 0; i <= kTickCount; ++i)
    {
        float t = mDuration * (static_cast<float>(i) / static_cast<float>(kTickCount));
        int x = timeToX(t);
        batch->DrawLine(static_cast<float>(x), static_cast<float>(rectBottom(rulerRect) - 6),
                        static_cast<float>(x), static_cast<float>(rectBottom(rulerRect)));
        if (font)
        {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%.2f", t);
            int textX = x + 4;
            if (i == 0)
                textX = Max(textX, usableX + 4);
            else if (i == kTickCount)
            {
                int labelW = font->getTextWidth(batch, buf, fontSize);
                textX = Min(textX, rectRight(rulerRect) - labelW - 4);
            }
            font->drawText(batch, buf, textX, rulerRect.y + 3, fontSize, tickColor);
        }
    }


    // Alternating tinted lanes (per-track separation) plus a light, warm
    // keyframe color that pops against them regardless of skin theme -
    // Skin::Highlight is a dark selection-blue in every theme here, too
    // close in value to the lane tint itself to read clearly as a marker.
    Color laneColorA = skin->getColor(DefaultColor::Highlight);
    laneColorA.a = 50;
    Color laneColorB = skin->getColor(DefaultColor::Highlight);
    laneColorB.a = 22;
    Color diamondColor(255, 205, 70, 255);

    const int nameMaxWidth = kLabelWidth - 8;


       if (font)
    {
        char buf[24];
        std::snprintf(buf, sizeof(buf), "Time=%.2fs", mTime);
        
        int textW = font->getTextWidth(batch, buf, fontSize);
 

        font->drawText(batch, buf, rectLeft(mAbsoluteRect) + 8, rulerRect.y + 4, fontSize, tickColor);
    }

    int rowY = rectTop(mAbsoluteRect) + kRulerHeight;
    for (size_t i = 0; i < mTracks.size(); ++i)
    {
        const Track& track = mTracks[i];

        IntRect laneRowRect(usableX-10, rowY, usableW+30, kTrackHeight);
        skin->draw2DRectangle(skin->getColor(DefaultColor::Window), laneRowRect, &mAbsoluteClippingRect);
        skin->draw2DRectangle((i % 2 == 0) ? laneColorA : laneColorB, laneRowRect, &mAbsoluteClippingRect);

        if (font && !track.getName().empty())
        {
            int textY = rowY + (kTrackHeight - font->getLineHeight(fontSize)) / 2;
            std::string shown = truncateToWidth(font, batch, track.getName(), nameMaxWidth, fontSize);
            font->drawText(batch, shown, rectLeft(mAbsoluteRect) + 4, textY, fontSize,
                          skin->getColor(DefaultColor::ButtonText));
        }

        int centerY = rowY + kTrackHeight / 2;
        batch->SetColor(diamondColor.r, diamondColor.g, diamondColor.b, diamondColor.a);
        const int s = 4;
        for (float kt : track.getKeyTimes())
        {
            int x = timeToX(kt);
            batch->DrawTriangle(static_cast<float>(x - s), static_cast<float>(centerY),
                                static_cast<float>(x), static_cast<float>(centerY - s),
                                static_cast<float>(x + s), static_cast<float>(centerY));
            batch->DrawTriangle(static_cast<float>(x - s), static_cast<float>(centerY),
                                static_cast<float>(x), static_cast<float>(centerY + s),
                                static_cast<float>(x + s), static_cast<float>(centerY));
        }

        rowY += kTrackHeight;
    }

    // Highlighted vertical gutters on the left/right edges of the track area.
    // These mark the padding zone so keyframes at t=0 / t=duration don't clip in half.
    Color gutterColor = skin->getColor(DefaultColor::Highlight);
    gutterColor.a = 90;
    const int tracksTop = rectTop(mAbsoluteRect) + kRulerHeight;
    const int tracksH = tracksBottom - tracksTop;

    // Divider between the name panel and the timeline lanes, full height.
    Color dividerColor = skin->getColor(DefaultColor::DarkShadow);
    batch->SetColor(dividerColor.r, dividerColor.g, dividerColor.b, dividerColor.a);
    batch->DrawLine(static_cast<float>(laneX), static_cast<float>(rectTop(mAbsoluteRect)),
                    static_cast<float>(laneX), static_cast<float>(rowY));

    // Playhead line spans the full drawn height (ruler + every track row).
    int playX = timeToX(mTime);
    Color playColor = skin->getColor(DefaultColor::ActiveCaption);
    batch->SetColor(playColor.r, playColor.g, playColor.b, playColor.a);
    batch->DrawLine(static_cast<float>(playX), static_cast<float>(rectTop(mAbsoluteRect)),
                    static_cast<float>(playX), static_cast<float>(rowY));

    Element::draw();
}

} // namespace UI
} // namespace Aurora
