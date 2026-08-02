/** ****************************************************************************
  Ports Ogre-Next's PSSMShadowCameraSetup::calculateSplitPoints "practical
  split scheme" (Zhang et al.): blends a logarithmic and a uniform
  distribution of split distances between the camera's near and far clip
  planes, so near cascades stay high-resolution while far ones still cover
  useful ground.
**************************************************************************** */
#ifndef __Aurora_PSSMSplitCalculator_H__
#define __Aurora_PSSMSplitCalculator_H__

#include <vector>

namespace Aurora
{

struct PSSMSplitCalculator
{
    // outSplits gets numSplits+1 entries: outSplits[0]=nearDist,
    // outSplits[numSplits]=farDist, with numSplits-1 interior splits.
    // lambda=0.95 (Ogre-Next's default) leans heavily logarithmic; lambda=0
    // is pure uniform.
    //   split_i = lambda*near*(far/near)^(i/N) + (1-lambda)*(near + i/N*(far-near))
    static void computeSplitPoints(int numSplits, float nearDist, float farDist,
                                    float lambda, std::vector<float>& outSplits);

    // Padded [near,far] range for cascade 'index' (0-based) into 'splits' -
    // used only to gather a slightly wider set of casters/frustum corners
    // when fitting the cascade's shadow camera, so an object right at a
    // split boundary doesn't pop in/out of the caster set from frame to
    // frame. The un-padded split points (computeSplitPoints' own output)
    // remain the depth-select boundary used by the receiver shader.
    static void getPaddedRange(const std::vector<float>& splits, int index,
                                float& outNear, float& outFar);
};

} // namespace Aurora

#endif
