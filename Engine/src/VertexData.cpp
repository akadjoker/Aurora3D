/** ****************************************************************************
  VertexData implementation.
**************************************************************************** */
#include "Aurora/VertexData.h"

namespace Aurora
{

void VertexBufferBinding::setBinding(unsigned short index, HardwareVertexBuffer* buffer)
{
    mBindings[index] = buffer;
}

HardwareVertexBuffer* VertexBufferBinding::getBuffer(unsigned short index) const
{
    auto it = mBindings.find(index);
    return (it != mBindings.end()) ? it->second : nullptr;
}

} // namespace Aurora
