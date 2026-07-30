/** ****************************************************************************
  HardwareOcclusionQuery implementation.
**************************************************************************** */
#include "Aurora/HardwareOcclusionQuery.h"

namespace Aurora
{

HardwareOcclusionQuery::HardwareOcclusionQuery()
{
    glGenQueries(1, &mQuery);
}

HardwareOcclusionQuery::~HardwareOcclusionQuery()
{
    glDeleteQueries(1, &mQuery);
}

void HardwareOcclusionQuery::beginOcclusionQuery()
{
    glBeginQuery(GL_SAMPLES_PASSED, mQuery);
}

void HardwareOcclusionQuery::endOcclusionQuery()
{
    glEndQuery(GL_SAMPLES_PASSED);
}

bool HardwareOcclusionQuery::pullOcclusionQuery(unsigned int& pixelCount)
{
    GLint available = 0;
    while (!available)
        glGetQueryObjectiv(mQuery, GL_QUERY_RESULT_AVAILABLE, &available);

    GLuint result;
    glGetQueryObjectuiv(mQuery, GL_QUERY_RESULT, &result);
    pixelCount = result;
    return pixelCount > 0;
}

bool HardwareOcclusionQuery::isStillOutstanding()
{
    GLint available = 0;
    glGetQueryObjectiv(mQuery, GL_QUERY_RESULT_AVAILABLE, &available);
    return available == 0;
}

} // namespace Aurora
