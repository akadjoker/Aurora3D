/** ****************************************************************************
  VertexData implementation.
**************************************************************************** */
#include "Aurora/VertexData.h"
#include "Aurora/VertexDeclaration.h"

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

void VertexData::release()
{
        vertexBufferBinding->release();
        if (mVAO) { glDeleteVertexArrays(1, &mVAO); mVAO = 0; }


}

GLuint VertexData::getVAO() const
{
    if (mVAO || mVaoFailed) return mVAO;

    const auto& bindings = vertexBufferBinding->getBindings();
    if (bindings.empty()) { mVaoFailed = true; return 0; }

    glGenVertexArrays(1, &mVAO);
    glBindVertexArray(mVAO);

    // Record VBO + attribute setup into the VAO. This is identical to what
    // renderSubMeshWithPass used to do every draw call — now done once.
    for (const auto& binding : bindings)
    {
        HardwareVertexBuffer* vb = binding.second;
        if (!vb) continue;
        vb->bind();
        vertexDeclaration->bind(binding.first, vb->getVertexSize(), vb);
    }

    // Unbind the VAO so nobody accidentally modifies it before the next
    // renderSubMeshWithPass binds it to draw.
    glBindVertexArray(0);

    return mVAO;
}

} // namespace Aurora
