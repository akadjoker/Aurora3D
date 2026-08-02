/** ****************************************************************************
  PSSMSplitCalculator implementation.
**************************************************************************** */
#include "Aurora/Shadow/PSSMSplitCalculator.h"
#include <algorithm>
#include <cmath>

namespace Aurora
{

void PSSMSplitCalculator::computeSplitPoints(int numSplits, float nearDist, float farDist,
                                              float lambda, std::vector<float>& outSplits)
{
    outSplits.assign(static_cast<size_t>(numSplits) + 1, 0.0f);
    outSplits[0] = nearDist;
    outSplits[static_cast<size_t>(numSplits)] = farDist;

    for (int i = 1; i < numSplits; ++i)
    {
        float fraction = static_cast<float>(i) / static_cast<float>(numSplits);
        float logSplit = nearDist * std::pow(farDist / nearDist, fraction);
        float uniformSplit = nearDist + fraction * (farDist - nearDist);
        outSplits[static_cast<size_t>(i)] = lambda * logSplit + (1.0f - lambda) * uniformSplit;
    }
}

void PSSMSplitCalculator::getPaddedRange(const std::vector<float>& splits, int index,
                                          float& outNear, float& outFar)
{
    int numSplits = static_cast<int>(splits.size()) - 1;
    float splitNear = splits[static_cast<size_t>(index)];
    float splitFar = splits[static_cast<size_t>(index) + 1];
    float padding = (splitFar - splitNear) * 0.5f;

    outNear = (index > 0) ? std::max(splits[0], splitNear - padding) : splitNear;
    outFar = (index < numSplits - 1) ? splitFar + padding : splitFar;
}

} // namespace Aurora
