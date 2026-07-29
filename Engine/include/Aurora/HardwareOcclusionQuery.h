/** ****************************************************************************
  Aurora-style HardwareOcclusionQuery.
**************************************************************************** */
#ifndef __HardwareOcclusionQuery_H__
#define __HardwareOcclusionQuery_H__

#include "Aurora/OpenGL.h"

namespace Aurora
{

class HardwareOcclusionQuery
{
public:
    HardwareOcclusionQuery();
    ~HardwareOcclusionQuery();

    void beginOcclusionQuery();
    void endOcclusionQuery();

    // Pulls the result (blocking if not available).
    // Returns true if samples passed > 0.
    bool pullOcclusionQuery(unsigned int& pixelCount);
    bool isStillOutstanding();

private:
    GLuint mQuery;
};

} // namespace Aurora

#endif
