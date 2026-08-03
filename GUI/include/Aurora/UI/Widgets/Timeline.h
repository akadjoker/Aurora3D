#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

// A horizontal scrubber + read-only keyframe-marker view. Aurora::UI has no
// dependency on Scene/Animation, so this widget only knows plain floats -
// setDuration()/setTime() come from whatever time source the caller has
// (e.g. Scene::AnimationLayer's seek()/time()/duration()), and user-driven
// scrubbing reports back via EventType::TimelineChanged + getTime(), the
// same value-holder convention as Slider/DragFloat.
//
// Track rows are just a name + a list of keyframe times to draw as tick
// marks - there's no keyframe editing here (add/move/delete a keyframe's
// actual value), since this widget doesn't know what type a track's values
// even are (Vec3? Quaternion? float?) - that's for whatever owns the real
// AnimationClip data to handle and feed back in as a fresh time list.
class Timeline : public Element
{
public:
    Timeline(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // Track names are truncated with "..." when they don't fit the name
    // column (see draw()) - hovering the row still reports the full,
    // untruncated name as its tooltip via Environment's generic hint
    // mechanism (see Element::getHintAt()).
    virtual std::string getHintAt(int absoluteX, int absoluteY) const override;

    void setDuration(float seconds);
    float getDuration() const { return mDuration; }

    // Programmatic seek (e.g. mirroring playback elsewhere) - does NOT fire
    // TimelineChanged; only user-driven scrubbing (onEvent()) does.
    void setTime(float seconds);
    float getTime() const { return mTime; }

    // Track name column. Each track owns a list of keyframe times to draw as
    // tick marks - the caller adds them directly on the returned Track object
    // instead of passing a separate array back in.
    class Track
    {
    public:
        Track(const std::string& name) : mName(name) {}

        const std::string& getName() const { return mName; }

        void addKeyframe(float time) { mKeyTimes.push_back(time); }
        void clearKeyframes() { mKeyTimes.clear(); }
        void setKeyframes(const std::vector<float>& times) { mKeyTimes = times; }

        size_t getKeyframeCount() const { return mKeyTimes.size(); }
        float getKeyframeTime(size_t index) const
        {
            return index < mKeyTimes.size() ? mKeyTimes[index] : 0.0f;
        }
        void setKeyframeTime(size_t index, float time)
        {
            if (index < mKeyTimes.size())
                mKeyTimes[index] = time;
        }
        void removeKeyframe(size_t index)
        {
            if (index < mKeyTimes.size())
                mKeyTimes.erase(mKeyTimes.begin() + index);
        }

        const std::vector<float>& getKeyTimes() const { return mKeyTimes; }

    private:
        friend class Timeline;

        std::string mName;
        std::vector<float> mKeyTimes;
    };

    // Returns the new track so the caller can add/clear keyframes on it.
    Track& addTrack(const std::string& name);
    size_t addTrackAndGetIndex(const std::string& name);
    size_t getTrackCount() const { return mTracks.size(); }
    void clearTracks();

    // Track access. References returned by addTrack() may be invalidated if
    // more tracks are added afterwards (the track list can reallocate). Use
    // getTrack(index) for stable access by index.
    Track& getTrack(size_t index) { return mTracks[index]; }
    const Track& getTrack(size_t index) const { return mTracks[index]; }

    void setTrackName(size_t index, const std::string& name);
    void setTrackKeyframes(size_t index, const std::vector<float>& times);
    void clearTrackKeyframes(size_t index);
    void removeTrack(size_t index);
    void setTrackKeyframe(size_t trackIndex, size_t keyIndex, float time);
    void removeTrackKeyframe(size_t trackIndex, size_t keyIndex);
    float getTrackKeyframeTime(size_t trackIndex, size_t keyIndex) const;
    size_t getTrackKeyframeCount(size_t trackIndex) const;
    size_t addTrackKeyframe(size_t trackIndex, float time);

private:
    int timeToX(float t) const;   // absolute screen x
    float xToTime(int absoluteX) const;
    void scrubTo(int absoluteMouseX);

    std::vector<Track> mTracks;
    float mDuration;
    float mTime;
    bool mDragging;

    static const int kRulerHeight = 24;
    static const int kTrackHeight = 22;
    static const int kLabelWidth = 90;
    static const int kLanePadding = 8; // highlight-border gutter so keyframes at t=0/duration don't clip
};

} // namespace UI
} // namespace Aurora
