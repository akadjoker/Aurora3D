#ifndef __Aurora_ImageBasedLighting_H__
#define __Aurora_ImageBasedLighting_H__

namespace Aurora
{
class RenderSystem;
class Texture;

class ImageBasedLighting
{
public:
    ImageBasedLighting();
    ~ImageBasedLighting();

    bool create(RenderSystem& rs, Texture* equirectangular,
                int environmentSize = 256, int irradianceSize = 32,
                int prefilterSize = 128, int prefilterMipLevels = 5,
                int brdfLutSize = 256);
    void release();

    bool isReady() const;
    Texture* getEnvironmentMap() const { return mEnvironment; }
    Texture* getIrradianceMap() const { return mIrradiance; }
    Texture* getPrefilteredMap() const { return mPrefiltered; }
    Texture* getBRDFLUT() const { return mBRDFLUT; }
    float getMaxReflectionLod() const { return mMaxReflectionLod; }

private:
    Texture* mEnvironment;
    Texture* mIrradiance;
    Texture* mPrefiltered;
    Texture* mBRDFLUT;
    float mMaxReflectionLod;
};
} // namespace Aurora

#endif
