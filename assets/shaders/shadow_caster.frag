// Depth-only: no colour output needed (the caster FBO is depth-only, see
// FrameBufferObject::setNoColourBuffer()). An empty main() still runs the
// fixed-function depth write from gl_Position/gl_FragDepth.
void main()
{
}
